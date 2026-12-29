/**
 * @file robot_time.c
 * @brief Reloj de Ignacio con respaldo inmediato en NVS ("last_epoch") y sincronización
 *        SNTP rápida para Bolivia (`BOT4`, UTC-4).
 *
 * - Al arrancar (`robot_time_init_and_sync`), restaura al instante la última hora guardada
 *   en NVS para que el reloj nunca muestre `--:--:--`, incluso sin Internet.
 * - En paralelo, conecta brevemente al Wi-Fi guardado, ajusta al segundo exacto vía SNTP,
 *   actualiza `"last_epoch"` en NVS y libera el radio en Canal 1 para ESP-NOW.
 */

#include "robot_time.h"
#include "web_portal.h"
#include "robot_network.h"
#include "robot_settings_nvs.h"

#include "esp_wifi.h"
#include "esp_netif.h"
#include "esp_event.h"
#include "esp_sntp.h"
#include "esp_log.h"
#include "nvs.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/event_groups.h"

#include <string.h>
#include <stdlib.h>
#include <sys/time.h>

static const char *TAG = "ROBOT_TIME";

#define NVS_TIME_NS      "portal_cfg"
#define NVS_KEY_EPOCH    "last_epoch"
#define BIT_GOT_IP       BIT0
#define BIT_NTP_SYNCED   BIT1

static EventGroupHandle_t time_events = NULL;
static volatile bool ntp_synced_flag = false;

static void save_epoch_nvs(time_t ep)
{
    if (ep <= 1700000000)
        return;
    nvs_handle_t h;
    if (nvs_open(NVS_TIME_NS, NVS_READWRITE, &h) == ESP_OK)
    {
        nvs_set_u32(h, NVS_KEY_EPOCH, (uint32_t)ep);
        nvs_commit(h);
        nvs_close(h);
    }
}

static void restore_epoch_from_nvs(void)
{
    nvs_handle_t h;
    if (nvs_open(NVS_TIME_NS, NVS_READONLY, &h) == ESP_OK)
    {
        uint32_t saved_ep = 0;
        if (nvs_get_u32(h, NVS_KEY_EPOCH, &saved_ep) == ESP_OK && saved_ep > 1700000000)
        {
            struct timeval tv = {.tv_sec = (time_t)saved_ep, .tv_usec = 0};
            settimeofday(&tv, NULL);
            ESP_LOGI(TAG, "Hora base restaurada al instante desde NVS.");
        }
        nvs_close(h);
    }
}

static void sntp_sync_notification_cb(struct timeval *tv)
{
    ntp_synced_flag = true;
    if (tv)
        save_epoch_nvs(tv->tv_sec);
    if (time_events)
        xEventGroupSetBits(time_events, BIT_NTP_SYNCED);
    ESP_LOGI(TAG, "Hora atómica NTP recibida y guardada en NVS.");
}

static void wifi_ip_event_handler(void *arg, esp_event_base_t event_base,
                                  int32_t event_id, void *event_data)
{
    (void)arg;
    (void)event_data;
    if (event_base == IP_EVENT && event_id == IP_EVENT_STA_GOT_IP)
    {
        if (time_events)
            xEventGroupSetBits(time_events, BIT_GOT_IP);
    }
    else if (event_base == WIFI_EVENT && event_id == WIFI_EVENT_STA_DISCONNECTED)
    {
        if (!ntp_synced_flag && time_events)
            esp_wifi_connect();
    }
}

static void ntp_oneshot_task(void *arg)
{
    (void)arg;
    char ssid[33] = {0};
    char pass[65] = {0};

    if (!web_portal_get_saved_wifi(ssid, sizeof(ssid), pass, sizeof(pass)))
    {
        vTaskDelete(NULL);
        return;
    }

    if (web_portal_is_running())
    {
        vTaskDelete(NULL);
        return;
    }

    time_events = xEventGroupCreate();

    esp_event_handler_instance_t inst_ip;
    esp_event_handler_instance_t inst_wifi;
    esp_event_handler_instance_register(IP_EVENT, IP_EVENT_STA_GOT_IP,
                                        &wifi_ip_event_handler, NULL, &inst_ip);
    esp_event_handler_instance_register(WIFI_EVENT, WIFI_EVENT_STA_DISCONNECTED,
                                        &wifi_ip_event_handler, NULL, &inst_wifi);

    bool encounter_was_on = robot_network_is_enabled();
    if (encounter_was_on)
        robot_network_set_enabled(false);

    wifi_config_t sta_cfg = {0};
    strncpy((char *)sta_cfg.sta.ssid, ssid, sizeof(sta_cfg.sta.ssid) - 1);
    strncpy((char *)sta_cfg.sta.password, pass, sizeof(sta_cfg.sta.password) - 1);
    sta_cfg.sta.threshold.authmode = (pass[0] != '\0') ? WIFI_AUTH_WPA_WPA2_PSK : WIFI_AUTH_OPEN;

    ESP_LOGI(TAG, "Sincronizando SNTP con '%s'...", ssid);
    esp_err_t wifi_err = esp_wifi_set_mode(WIFI_MODE_STA);
    if (wifi_err == ESP_OK)
        wifi_err = esp_wifi_set_config(WIFI_IF_STA, &sta_cfg);
    if (wifi_err == ESP_OK)
        wifi_err = esp_wifi_connect();
    if (wifi_err != ESP_OK)
        ESP_LOGE(TAG, "No se pudo iniciar conexion Wi-Fi para NTP: %s", esp_err_to_name(wifi_err));

    EventBits_t bits = (wifi_err == ESP_OK)
                           ? xEventGroupWaitBits(time_events, BIT_GOT_IP, pdFALSE, pdTRUE,
                                                 pdMS_TO_TICKS(15000))
                           : 0;

    if ((bits & BIT_GOT_IP) && !web_portal_is_running())
    {
        esp_sntp_setoperatingmode(ESP_SNTP_OPMODE_POLL);
        /* CONFIG_LWIP_SNTP_MAX_SERVERS=1: indices 1 y 2 no existen en esta compilacion. */
        esp_sntp_setservername(0, "pool.ntp.org");
        esp_sntp_set_sync_mode(SNTP_SYNC_MODE_IMMED);
        sntp_set_time_sync_notification_cb(sntp_sync_notification_cb);
        esp_sntp_init();

        xEventGroupWaitBits(time_events, BIT_NTP_SYNCED, pdFALSE, pdTRUE,
                            pdMS_TO_TICKS(15000));
        if (!ntp_synced_flag)
            ESP_LOGW(TAG, "Wi-Fi conectado, pero SNTP no respondio; se conserva la hora previa.");
        esp_sntp_stop();
    }
    else if (!(bits & BIT_GOT_IP))
    {
        ESP_LOGW(TAG, "No se obtuvo IP Wi-Fi; se conserva la hora respaldada en NVS.");
    }

    esp_event_handler_instance_unregister(IP_EVENT, IP_EVENT_STA_GOT_IP, inst_ip);
    esp_event_handler_instance_unregister(WIFI_EVENT, WIFI_EVENT_STA_DISCONNECTED, inst_wifi);
    vEventGroupDelete(time_events);
    time_events = NULL;

    if (!web_portal_is_running())
    {
        esp_wifi_disconnect();
        vTaskDelay(pdMS_TO_TICKS(100));
        esp_wifi_set_channel(1, WIFI_SECOND_CHAN_NONE);

        if (encounter_was_on || robot_settings_nvs_get(SETTINGS_KEY_ENCOUNTER))
            robot_network_set_enabled(true);
    }

    if (robot_time_is_synced())
    {
        struct tm ti;
        robot_time_get_local(&ti);
        ESP_LOGI(TAG, "Reloj listo (Bolivia UTC-4): %02d:%02d:%02d",
                 ti.tm_hour, ti.tm_min, ti.tm_sec);
    }

    vTaskDelete(NULL);
}

/* ============================================================================
 * API PÚBLICA
 * ============================================================================ */

void robot_time_init_and_sync(void)
{
    setenv("TZ", "BOT4", 1);
    tzset();

    /* 1. Restaurar última hora conocida de NVS al instante (cero espera en pantalla) */
    restore_epoch_from_nvs();

    /* 2. Ajustar al segundo exacto en segundo plano vía SNTP */
    xTaskCreate(ntp_oneshot_task, "ntp_sync", 4096, NULL, 3, NULL);
}

bool robot_time_is_synced(void)
{
    time_t now = time(NULL);
    return (ntp_synced_flag || now > 1700000000);
}

bool robot_time_get_local(struct tm *out_tm)
{
    if (!out_tm)
        return false;

    time_t now = time(NULL);
    localtime_r(&now, out_tm);
    return robot_time_is_synced();
}
