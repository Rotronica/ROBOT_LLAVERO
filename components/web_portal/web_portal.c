/**
 * @file web_portal.c
 * @brief Implementación del Punto de Acceso Wi-Fi, DNS Cautivo, Portal de Ajustes
 *        y Consola de Desarrollador (`POST /api/cmd`) estilo Valve para Ignacio.
 *
 * NOTAS DE DISEÑO Y MANTENIMIENTO:
 * - El archivo `web/index.html` se incrusta directamente en la partición de programa
 *   mediante `EMBED_TXTFILES` en `CMakeLists.txt`, evitando reservas grandes en DRAM.
 * - Todas las configuraciones persisten en el namespace NVS `"portal_cfg"`, separado del
 *   namespace `"ignacio_ai"` para que el botón de reinicio de vínculo emocional no borre
 *   las credenciales Wi-Fi ni los horarios del usuario.
 * - Para agregar un nuevo comando a la Consola Dev, basta con añadir un bloque `else if`
 *   dentro de `execute_dev_command()` y documentarlo en el texto de `"help"`.
 */

#include "web_portal.h"
#include "option_portal_ui.h"
#include "robot_network.h"
#include "robot_settings_nvs.h"
#include "dev_console.h"
#include "robot_ai.h"

#include "esp_wifi.h"
#include "esp_event.h"
#include "esp_netif.h"
#include "esp_http_server.h"
#include "esp_system.h"
#include "esp_log.h"
#include "nvs.h"
#include "lwip/sockets.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_mac.h"

#include <string.h>
#include <stdlib.h>
#include <stdio.h>
#include <sys/time.h>
#include <time.h>

static const char *TAG = "WEB_PORTAL";

/* ============================================================================
 * CONSTANTES NVS Y SÍMBOLOS EMBEBIDOS EN FLASH
 * ============================================================================ */
#define NVS_PORTAL_NS      "portal_cfg" /**< Namespace NVS exclusivo para ajustes del portal */
#define NVS_KEY_NICK       "nickname"   /**< Segundo nombre / apodo opcional (string) */
#define NVS_KEY_SSID       "wifi_ssid"  /**< SSID del router Wi-Fi para NTP (string) */
#define NVS_KEY_PASS       "wifi_pass"  /**< Contraseña del router Wi-Fi (string) */
#define NVS_KEY_FOCUS_MIN  "focus_min"  /**< Minutos de concentración Pomodoro (u16) */
#define NVS_KEY_BREAK_MIN  "break_min"  /**< Minutos de descanso Pomodoro (u16) */
#define NVS_KEY_EYE_BREAK  "eye_brk20"  /**< Recordatorio visual/postural cada 20 min (u16: 0/1) */
#define NVS_KEY_FOCUS_MODE "focus_mode" /**< Perfil de enfoque: 0=estudio, 1=trabajo */
#define NVS_KEY_SLEEP_MIN  "sleep_min"  /**< Hora de dormir en minutos desde 00:00 (u16) */
#define NVS_KEY_WAKE_MIN   "wake_min"   /**< Hora de despertar en minutos desde 00:00 (u16) */
#define NVS_KEY_BAND_RSSI  "band_rssi"  /**< Umbral RSSI de entrada a banda en dBm (i8) */
#define NVS_KEY_BRIGHT     "oled_bri"   /**< Porcentaje de brillo/contraste OLED 10..100 (u16) */

#define NVS_KEY_OWNER      "owner_name" /**< Nombre del dueño para diálogos en Nivel 3-4 (string) */


/* Punteros binarios generados por CMake para `web/index.html` */
extern const uint8_t index_html_start[] asm("_binary_index_html_start");
extern const uint8_t index_html_end[]   asm("_binary_index_html_end");

/* Estado interno del servidor y tareas de red */
static httpd_handle_t http_server = NULL;
static TaskHandle_t dns_task_handle = NULL;
static volatile int dns_sock = -1;
static volatile bool portal_running = false;
static bool encounter_was_enabled = false;

/* ============================================================================
 * HELPERS DE PERSISTENCIA NVS
 * ============================================================================ */

/** @brief Guarda una cadena UTF-8 en NVS bajo `NVS_PORTAL_NS`. */
static void save_str_nvs(const char *key, const char *val)
{
    nvs_handle_t h;
    if (nvs_open(NVS_PORTAL_NS, NVS_READWRITE, &h) == ESP_OK)
    {
        nvs_set_str(h, key, val);
        nvs_commit(h);
        nvs_close(h);
    }
}

/** @brief Carga una cadena desde NVS. Devuelve `true` si existe y no está vacía. */
static bool load_str_nvs(const char *key, char *out, size_t max_len)
{
    if (!out || max_len == 0)
        return false;
    out[0] = '\0';

    nvs_handle_t h;
    if (nvs_open(NVS_PORTAL_NS, NVS_READONLY, &h) != ESP_OK)
        return false;

    size_t len = max_len;
    esp_err_t err = nvs_get_str(h, key, out, &len);
    nvs_close(h);
    return (err == ESP_OK && out[0] != '\0');
}

/** @brief Guarda un entero sin signo de 16 bits en NVS. */
static void save_u16_nvs(const char *key, uint16_t val)
{
    nvs_handle_t h;
    if (nvs_open(NVS_PORTAL_NS, NVS_READWRITE, &h) == ESP_OK)
    {
        nvs_set_u16(h, key, val);
        nvs_commit(h);
        nvs_close(h);
    }
}

/** @brief Lee un entero sin signo de 16 bits desde NVS (o retorna `def_val` si no existe). */
static uint16_t load_u16_nvs(const char *key, uint16_t def_val)
{
    nvs_handle_t h;
    uint16_t val = def_val;
    if (nvs_open(NVS_PORTAL_NS, NVS_READONLY, &h) == ESP_OK)
    {
        nvs_get_u16(h, key, &val);
        nvs_close(h);
    }
    return val;
}

/** @brief Recibe todo el cuerpo HTTP con validación de tamaño y terminación nula. */
static esp_err_t receive_request_body(httpd_req_t *req, char *body, size_t capacity)
{
    if (!req || !body || capacity == 0 || req->content_len == 0 ||
        (size_t)req->content_len >= capacity)
        return ESP_ERR_INVALID_SIZE;

    size_t received = 0;
    size_t expected = (size_t)req->content_len;
    while (received < expected)
    {
        int chunk = httpd_req_recv(req, body + received, expected - received);
        if (chunk <= 0)
            return ESP_FAIL;
        received += (size_t)chunk;
    }
    body[received] = '\0';
    return ESP_OK;
}


/** @brief Lee un entero con signo de 8 bits desde NVS (o retorna `def_val`). */
static int8_t load_i8_nvs(const char *key, int8_t def_val)
{
    nvs_handle_t h;
    int8_t val = def_val;
    if (nvs_open(NVS_PORTAL_NS, NVS_READONLY, &h) == ESP_OK)
    {
        nvs_get_i8(h, key, &val);
        nvs_close(h);
    }
    return val;
}

/* ============================================================================
 * HELPERS DE PARSEO URL Y SERIALIZACIÓN JSON
 * ============================================================================ */

/** @brief Decodifica caracteres `+` y secuencias `%XX` de un cuerpo `x-www-form-urlencoded`. */
static void url_decode(char *dst, const char *src, size_t dst_size)
{
    size_t di = 0;
    for (size_t si = 0; src[si] != '\0' && di + 1 < dst_size; si++)
    {
        if (src[si] == '+')
            dst[di++] = ' ';
        else if (src[si] == '%' && src[si + 1] && src[si + 2])
        {
            char hex[3] = {src[si + 1], src[si + 2], '\0'};
            dst[di++] = (char)strtol(hex, NULL, 16);
            si += 2;
        }
        else
            dst[di++] = src[si];
    }
    dst[di] = '\0';
}

/** @brief Extrae y decodifica el valor de un campo `field_name=valor` desde `body`. */
static void extract_form_field(const char *body, const char *field_name, char *out, size_t out_size)
{
    out[0] = '\0';
    size_t key_len = strlen(field_name);
    const char *p = body;

    while (p && *p)
    {
        if (strncmp(p, field_name, key_len) == 0 && p[key_len] == '=')
        {
            p += key_len + 1;
            const char *end = strchr(p, '&');
            size_t raw_len = end ? (size_t)(end - p) : strlen(p);
            char raw_buf[128];
            if (raw_len >= sizeof(raw_buf))
                raw_len = sizeof(raw_buf) - 1;
            memcpy(raw_buf, p, raw_len);
            raw_buf[raw_len] = '\0';
            url_decode(out, raw_buf, out_size);
            return;
        }
        p = strchr(p, '&');
        if (p)
            p++;
    }
}

/** @brief Convierte una hora `"HH:MM"` en minutos desde medianoche (`0..1439`). */
static uint16_t parse_hhmm_to_minutes(const char *hhmm, uint16_t fallback)
{
    int hh = 0, mm = 0;
    if (sscanf(hhmm, "%d:%d", &hh, &mm) == 2 && hh >= 0 && hh < 24 && mm >= 0 && mm < 60)
        return (uint16_t)(hh * 60 + mm);
    return fallback;
}

/** @brief Escapa comillas, barras invertidas y saltos de línea para respuestas JSON válidas. */
static void json_escape(char *dst, const char *src, size_t dst_size)
{
    size_t di = 0;
    for (size_t si = 0; src[si] != '\0' && di + 2 < dst_size; si++)
    {
        if (src[si] == '"' || src[si] == '\\')
            dst[di++] = '\\';
        else if (src[si] == '\n')
        {
            dst[di++] = '\\';
            dst[di++] = 'n';
            continue;
        }
        dst[di++] = src[si];
    }
    dst[di] = '\0';
}


/* ============================================================================
 * TAREA DNS CAUTIVO (UDP 53 -> 192.168.4.1)
 * ============================================================================ */

/**
 * @brief Responde a cualquier consulta DNS del cliente apuntando a `192.168.4.1`
 *        para activar la apertura automática del Portal Cautivo en Android e iOS.
 */
static void captive_dns_task(void *arg)
{
    (void)arg;
    uint8_t rx_buf[256];
    struct sockaddr_in server_addr = {
        .sin_family = AF_INET,
        .sin_addr.s_addr = htonl(INADDR_ANY),
        .sin_port = htons(53)
    };

    int sock = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    dns_sock = sock;
    if (sock < 0)
    {
        vTaskDelete(NULL);
        return;
    }

    int opt = 1;
    setsockopt(dns_sock, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));
    if (bind(sock, (struct sockaddr *)&server_addr, sizeof(server_addr)) < 0)
    {
        if (dns_sock == sock)
            dns_sock = -1;
        close(sock);
        vTaskDelete(NULL);
        return;
    }

    while (portal_running)
    {
        struct sockaddr_in client_addr;
        socklen_t socklen = sizeof(client_addr);
        int len = recvfrom(sock, rx_buf, sizeof(rx_buf) - 16, 0,
                           (struct sockaddr *)&client_addr, &socklen);
        if (len < 12)
            continue;

        rx_buf[2] |= 0x80;
        rx_buf[3] |= 0x80;
        rx_buf[6] = 0x00;
        rx_buf[7] = 0x01;

        uint8_t answer[16] = {
            0xC0, 0x0C,
            0x00, 0x01,
            0x00, 0x01,
            0x00, 0x00, 0x00, 0x3C,
            0x00, 0x04,
            192, 168, 4, 1
        };
        memcpy(&rx_buf[len], answer, sizeof(answer));
        sendto(sock, rx_buf, len + sizeof(answer), 0,
               (struct sockaddr *)&client_addr, socklen);
    }

    if (dns_sock == sock)
    {
        dns_sock = -1;
        close(sock);
    }
    dns_task_handle = NULL;
    vTaskDelete(NULL);
}

/* ============================================================================
 * ENDPOINTS HTTP (HTML EMBEBIDO + API JSON + CONSOLA DEV)
 * ============================================================================ */

/** @brief Sirve `web/index.html` directamente desde la memoria Flash. */
static esp_err_t handle_root_get(httpd_req_t *req)
{
    option_portal_ui_set_status("Celular conectado!");
    httpd_resp_set_type(req, "text/html");
    httpd_resp_set_hdr(req, "Cache-Control", "no-store");

    size_t html_len = (size_t)(index_html_end - index_html_start);
    httpd_resp_send(req, (const char *)index_html_start, html_len);
    return ESP_OK;
}

/** @brief Devuelve un objeto JSON con la configuración almacenada actualmente en NVS. */
static esp_err_t handle_config_get(httpd_req_t *req)
{
    char nick[49] = "";
    char owner[57] = "";
    char ssid[33] = "";
    char esc_nick[100] = "";
    char esc_owner[120] = "";
    char esc_ssid[70] = "";
    char robot_name[64] = "";
    char esc_robot_name[128] = "";
    char esc_company[48] = "";

    load_str_nvs(NVS_KEY_NICK, nick, sizeof(nick));
    load_str_nvs(NVS_KEY_OWNER, owner, sizeof(owner));
    load_str_nvs(NVS_KEY_SSID, ssid, sizeof(ssid));
    json_escape(esc_nick, nick, sizeof(esc_nick));
    json_escape(esc_owner, owner, sizeof(esc_owner));
    json_escape(esc_ssid, ssid, sizeof(esc_ssid));
    web_portal_get_robot_name(robot_name, sizeof(robot_name));
    json_escape(esc_robot_name, robot_name, sizeof(esc_robot_name));
    json_escape(esc_company, DEVELOPER_COMPANY_NAME, sizeof(esc_company));

    uint16_t focus_min = load_u16_nvs(NVS_KEY_FOCUS_MIN, 25);
    uint16_t break_min = load_u16_nvs(NVS_KEY_BREAK_MIN, 5);
    uint16_t eye_brk   = load_u16_nvs(NVS_KEY_EYE_BREAK, 1);
    uint16_t sleep_min = load_u16_nvs(NVS_KEY_SLEEP_MIN, 22 * 60 + 30);
    uint16_t wake_min  = load_u16_nvs(NVS_KEY_WAKE_MIN, 7 * 60);

    uint16_t bond = 40;
    uint32_t awake_mins = 0;
    uint8_t level = 1;
    robot_ai_get_stats(&bond, &awake_mins, &level);

    char json[640];
    snprintf(json, sizeof(json),
             "{\"nick\":\"%s\",\"robot\":\"%s\",\"company\":\"%s\",\"work\":%u,\"owner\":\"%s\",\"ssid\":\"%s\",\"focus\":%u,\"brk\":%u,\"eye20\":%u,"
             "\"sleep\":\"%02u:%02u\",\"wake\":\"%02u:%02u\","
             "\"level\":%u,\"bond\":%u,\"age\":%lu}",
             esc_nick, esc_robot_name, esc_company,
             (unsigned)load_u16_nvs(NVS_KEY_FOCUS_MODE, 0), esc_owner, esc_ssid,
             (unsigned)focus_min, (unsigned)break_min, (unsigned)eye_brk,
             (unsigned)(sleep_min / 60), (unsigned)(sleep_min % 60),
             (unsigned)(wake_min / 60), (unsigned)(wake_min % 60),
             (unsigned)level, (unsigned)bond, (unsigned long)awake_mins);

    httpd_resp_set_type(req, "application/json");
    httpd_resp_send(req, json, HTTPD_RESP_USE_STRLEN);
    return ESP_OK;
}


/** @brief Guarda los parámetros enviados desde el formulario web y sincroniza el reloj (`BOT4`). */
static esp_err_t handle_save_post(httpd_req_t *req)
{
    char body[640] = {0};
    if (receive_request_body(req, body, sizeof(body)) != ESP_OK)
        return ESP_FAIL;

    char nick[49] = {0};
    char owner[57] = {0};
    char ssid[33] = {0};
    char pass[65] = {0};
    char focus_str[8] = {0};
    char brk_str[8] = {0};
    char eye20_str[8] = {0};
    char mode_str[8] = {0};
    char sleep_str[8] = {0};
    char wake_str[8] = {0};
    char epoch_str[20] = {0};

    extract_form_field(body, "nick", nick, sizeof(nick));
    extract_form_field(body, "owner", owner, sizeof(owner));
    extract_form_field(body, "ssid", ssid, sizeof(ssid));
    extract_form_field(body, "pass", pass, sizeof(pass));
    extract_form_field(body, "focus", focus_str, sizeof(focus_str));
    extract_form_field(body, "brk", brk_str, sizeof(brk_str));
    extract_form_field(body, "eye20", eye20_str, sizeof(eye20_str));
    extract_form_field(body, "mode", mode_str, sizeof(mode_str));
    extract_form_field(body, "sleep", sleep_str, sizeof(sleep_str));
    extract_form_field(body, "wake", wake_str, sizeof(wake_str));
    extract_form_field(body, "epoch", epoch_str, sizeof(epoch_str));

    save_str_nvs(NVS_KEY_NICK, nick);
    save_str_nvs(NVS_KEY_OWNER, owner);
    save_str_nvs(NVS_KEY_SSID, ssid);
    if (pass[0] != '\0' || ssid[0] == '\0')
        save_str_nvs(NVS_KEY_PASS, pass);

    if (focus_str[0] != '\0')
    {
        int f = atoi(focus_str);
        if (f >= 5 && f <= 120)
            save_u16_nvs(NVS_KEY_FOCUS_MIN, (uint16_t)f);
    }
    if (brk_str[0] != '\0')
    {
        int b = atoi(brk_str);
        if (b >= 1 && b <= 45)
            save_u16_nvs(NVS_KEY_BREAK_MIN, (uint16_t)b);
    }
    save_u16_nvs(NVS_KEY_EYE_BREAK, (strcmp(eye20_str, "1") == 0) ? 1 : 0);
    if (mode_str[0] != '\0')
        save_u16_nvs(NVS_KEY_FOCUS_MODE, (strcmp(mode_str, "1") == 0) ? 1 : 0);

    if (sleep_str[0] != '\0')
        save_u16_nvs(NVS_KEY_SLEEP_MIN, parse_hhmm_to_minutes(sleep_str, 22 * 60 + 30));
    if (wake_str[0] != '\0')
        save_u16_nvs(NVS_KEY_WAKE_MIN, parse_hhmm_to_minutes(wake_str, 7 * 60));

    if (epoch_str[0] != '\0')
    {
        time_t phone_epoch = (time_t)atoll(epoch_str);
        if (phone_epoch > 1700000000)
        {
            struct timeval tv = {.tv_sec = phone_epoch, .tv_usec = 0};
            settimeofday(&tv, NULL);
            setenv("TZ", "BOT4", 1); /* Zona horaria Bolivia (UTC-4) */
            tzset();
            /* Guardar respaldo en NVS ("last_epoch") usando nvs_set_u32 */
            nvs_handle_t h;
            if (nvs_open(NVS_PORTAL_NS, NVS_READWRITE, &h) == ESP_OK)
            {
                nvs_set_u32(h, "last_epoch", (uint32_t)phone_epoch);
                nvs_commit(h);
                nvs_close(h);
            }
        }
    }
    option_portal_ui_set_status("Datos guardados!");
    httpd_resp_set_type(req, "application/json");
    httpd_resp_send(req, "{\"ok\":true}", HTTPD_RESP_USE_STRLEN);
    return ESP_OK;
}

/** @brief Recibe un comando desde la pestaña `Consola Dev (~)` y devuelve su salida en JSON. */
static esp_err_t handle_cmd_post(httpd_req_t *req)
{
    char body[160] = {0};
    if (receive_request_body(req, body, sizeof(body)) != ESP_OK)
        return ESP_FAIL;

    char raw_cmd[96] = {0};
    extract_form_field(body, "cmd", raw_cmd, sizeof(raw_cmd));

    char reply[380] = {0};
    char esc_reply[460] = {0};
    dev_console_exec(raw_cmd, reply, sizeof(reply));// llama desde dev_console.h
    json_escape(esc_reply, reply, sizeof(esc_reply));

    char json[512];
    snprintf(json, sizeof(json), "{\"out\":\"%s\"}", esc_reply);
    httpd_resp_set_type(req, "application/json");
    httpd_resp_send(req, json, HTTPD_RESP_USE_STRLEN);
    return ESP_OK;
}

/** @brief Borra el historial emocional de Ignacio (`ignacio_ai`) sin afectar los ajustes Wi-Fi. */
static esp_err_t handle_reset_bond_post(httpd_req_t *req)
{
    robot_ai_reset_memory();
    option_portal_ui_set_status("Vinculo reiniciado");
    httpd_resp_set_type(req, "application/json");
    httpd_resp_send(req, "{\"ok\":true}", HTTPD_RESP_USE_STRLEN);
    return ESP_OK;
}

/** @brief Redirige peticiones de detección de Portal Cautivo hacia `http://192.168.4`. */
static esp_err_t handle_captive_redirect(httpd_req_t *req, httpd_err_code_t err)
{
    (void)err;
    httpd_resp_set_status(req, "302 Temporary Redirect");
    httpd_resp_set_hdr(req, "Location", "http://192.168.4");
    httpd_resp_send(req, NULL, 0);
    return ESP_OK;
}

/* ============================================================================
 * API PÚBLICA
 * ============================================================================ */

void web_portal_start(void)
{
    if (portal_running)
        return;

    portal_running = true;

    encounter_was_enabled = robot_network_is_enabled();
    if (encounter_was_enabled)
        robot_network_set_enabled(false);

    static esp_netif_t *ap_netif = NULL;
    if (!ap_netif)
        ap_netif = esp_netif_create_default_wifi_ap();

    /* Generar SSID único con apodo ASCII y los últimos 2 bytes de la MAC. */
    uint8_t mac[6] = {0};
    esp_read_mac(mac, ESP_MAC_WIFI_SOFTAP);

    char robot_name[24] = "Ignacio";
    char robot_name_ascii[24] = {0};
    char unique_ssid[33];
    web_portal_get_robot_name(robot_name, sizeof(robot_name));
    size_t name_pos = 0;
    for (size_t i = 0; robot_name[i] != '\0' && name_pos + 1 < sizeof(robot_name_ascii); ++i)
    {
        unsigned char ch = (unsigned char)robot_name[i];
        if (ch >= 0x20 && ch <= 0x7E)
            robot_name_ascii[name_pos++] = (char)ch;
    }
    if (name_pos == 0)
        snprintf(robot_name_ascii, sizeof(robot_name_ascii), "Ignacio");
    snprintf(unique_ssid, sizeof(unique_ssid), "%.24s-%02X%02X", robot_name_ascii, mac[4], mac[5]);

    wifi_config_t ap_cfg = {
        .ap = {
            .channel = 1,
            .password = "",
            .max_connection = 2,
            .authmode = WIFI_AUTH_OPEN
        }
    };
    strncpy((char *)ap_cfg.ap.ssid, unique_ssid, sizeof(ap_cfg.ap.ssid) - 1);
    ap_cfg.ap.ssid_len = (uint8_t)strlen(unique_ssid);

    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_AP));
    ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_AP, &ap_cfg));

    /* Actualizar el nombre de red único en la pantalla OLED del robot */
    char oled_ssid_line[32];
    snprintf(oled_ssid_line, sizeof(oled_ssid_line), "Red: %.26s", unique_ssid);
    option_portal_ui_set_ssid(oled_ssid_line);

    xTaskCreate(captive_dns_task, "captive_dns", 3072, NULL, 4, &dns_task_handle);

    httpd_config_t config = HTTPD_DEFAULT_CONFIG();
    config.lru_purge_enable = true;
    if (httpd_start(&http_server, &config) == ESP_OK)
    {
        httpd_uri_t uri_root  = {.uri = "/", .method = HTTP_GET, .handler = handle_root_get};
        httpd_uri_t uri_cfg   = {.uri = "/api/config", .method = HTTP_GET, .handler = handle_config_get};
        httpd_uri_t uri_save  = {.uri = "/api/save", .method = HTTP_POST, .handler = handle_save_post};
        httpd_uri_t uri_cmd   = {.uri = "/api/cmd", .method = HTTP_POST, .handler = handle_cmd_post};
        httpd_uri_t uri_reset = {.uri = "/api/reset_bond", .method = HTTP_POST, .handler = handle_reset_bond_post};
        httpd_register_uri_handler(http_server, &uri_root);
        httpd_register_uri_handler(http_server, &uri_cfg);
        httpd_register_uri_handler(http_server, &uri_save);
        httpd_register_uri_handler(http_server, &uri_cmd);
        httpd_register_uri_handler(http_server, &uri_reset);
        httpd_register_err_handler(http_server, HTTPD_404_NOT_FOUND, handle_captive_redirect);
    }

    option_portal_ui_set_status("Escanea QR");
    ESP_LOGI(TAG, "Portal Web + Consola Dev activos en '%s' (192.168.4.1)", unique_ssid);
}


void web_portal_stop(void)
{
    if (!portal_running)
        return;

    portal_running = false;

    if (http_server)
    {
        httpd_stop(http_server);
        http_server = NULL;
    }

    int sock = dns_sock;
    dns_sock = -1;
    if (sock >= 0)
    {
        shutdown(sock, SHUT_RDWR);
        close(sock);
    }

    for (unsigned attempt = 0; dns_task_handle && attempt < 10; ++attempt)
        vTaskDelay(pdMS_TO_TICKS(10));

    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_STA));
    ESP_ERROR_CHECK(esp_wifi_set_channel(1, WIFI_SECOND_CHAN_NONE));

    if (encounter_was_enabled || robot_settings_nvs_get(SETTINGS_KEY_ENCOUNTER))
        robot_network_set_enabled(true);

    ESP_LOGI(TAG, "Portal Web detenido y modo STA/ESP-NOW restaurado");
}

bool web_portal_is_running(void) { return portal_running; }

bool web_portal_get_saved_wifi(char *out_ssid, size_t ssid_len, char *out_pass, size_t pass_len)
{
    bool ok = load_str_nvs(NVS_KEY_SSID, out_ssid, ssid_len);
    load_str_nvs(NVS_KEY_PASS, out_pass, pass_len);
    return ok;
}

void web_portal_get_nickname(char *out_nick, size_t nick_len)
{
    load_str_nvs(NVS_KEY_NICK, out_nick, nick_len);
}

/** @brief Obtiene el apodo activo y elimina bytes no ASCII antes de exponerlo a UI/voz. */
void web_portal_get_robot_name(char *out_name, size_t name_len)
{
    if (!out_name || name_len == 0)
        return;
    if (!load_str_nvs(NVS_KEY_NICK, out_name, name_len))
        snprintf(out_name, name_len, "Ignacio");
}

void web_portal_get_focus_config(focus_config_t *out_cfg)
{
    if (!out_cfg)
        return;
    out_cfg->focus_min = (uint8_t)load_u16_nvs(NVS_KEY_FOCUS_MIN, 25);
    out_cfg->break_min = (uint8_t)load_u16_nvs(NVS_KEY_BREAK_MIN, 5);
    out_cfg->eye_break_20min = (load_u16_nvs(NVS_KEY_EYE_BREAK, 1) != 0);
    out_cfg->work_mode = (load_u16_nvs(NVS_KEY_FOCUS_MODE, 0) != 0);
}

void web_portal_get_sleep_schedule(uint16_t *out_sleep_min, uint16_t *out_wake_min)
{
    if (out_sleep_min)
        *out_sleep_min = load_u16_nvs(NVS_KEY_SLEEP_MIN, 22 * 60 + 30);
    if (out_wake_min)
        *out_wake_min = load_u16_nvs(NVS_KEY_WAKE_MIN, 7 * 60);
}

int8_t web_portal_get_band_rssi_threshold(void)
{
    return load_i8_nvs(NVS_KEY_BAND_RSSI, -57);
}

uint8_t web_portal_get_oled_brightness(void)
{
    return (uint8_t)load_u16_nvs(NVS_KEY_BRIGHT, 80);
}
/**
 * @brief Obtiene el nombre del dueño guardado en NVS (`owner_name`).
 * @param out_owner Buffer de salida (mínimo 15 bytes). Queda en `""` si aún no se configuró.
 * @param owner_len Tamaño del buffer `out_owner`.
 */
void web_portal_get_owner_name(char *out_owner, size_t owner_len)
{
    if (!out_owner || owner_len == 0)
        return;
    char owner[64] = {0};
    load_str_nvs(NVS_KEY_OWNER, owner, sizeof(owner));
    size_t dst = 0;
    for (size_t src = 0; owner[src] != '\0' && dst + 1 < owner_len; ++src)
    {
        unsigned char ch = (unsigned char)owner[src];
        if (ch >= 0x20 && ch <= 0x7E)
            out_owner[dst++] = (char)ch;
    }
    out_owner[dst] = '\0';
}
