/**
 * @file robot_time.c
 * @brief Implementación de sincronización horaria SNTP ("Dispara y Apaga") para Ignacio.
 *
 * Espera a recibir IP real del router (`IP_EVENT_STA_GOT_IP`) antes de iniciar SNTP,
 * sincroniza la hora atómica en zona `BOT4` (Oruro, Bolivia, UTC-4), desconecta el Wi-Fi
 * para ahorrar batería y devuelve el radio al Canal 1 para ESP-NOW.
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
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/event_groups.h"

#include <string.h>
#include <stdlib.h>
#include <sys/time.h>

static const char *TAG = "ROBOT_TIME";

#define NTP_SYNC_TIMEOUT_MS 12000 /**< Máximo 12 s para obtener IP DHCP + respuesta NTP */
#define BIT_GOT_IP          BIT0
#define BIT_NTP_SYNCED      BIT1

static EventGroupHandle_t time_events = NULL;
static volatile bool ntp_synced_flag = false;

static void sntp_sync_notification_cb(struct timeval *tv)
{
    (void)tv;
    ntp_synced_flag = true;
    if (time_events)
        xEventGroupSetBits(time_events, BIT_NTP_SYNCED);
    ESP_LOGI(TAG, "Hora atómica NTP recibida correctamente.");
}

static void wifi_ip_event_handler(void *arg, esp_event_base_t event_base,
                                  int32_t event_id, void *event_data)
{
    (void)arg;
    (void)event_data;
    if (event_base == IP_EVENT && event_id == IP_EVENT_STA_GOT_IP)
    {
        ESP_LOGI(TAG, "IP obtenida del router, solicitando hora NTP...");
        if (time_events)
            xEventGroupSetBits(time_events, BIT_GOT_IP);
    }
    else if (event_base == WIFI_EVENT && event_id == WIFI_EVENT_STA_DISCONNECTED)
    {
        if (!ntp_synced_flag && time_events)
        {
            esp_wifi_connect(); /* Reintentar asociación si el router rechazó el primer intento */
        }
    }
}

static void ntp_oneshot_task(void *arg)
{
    (void)arg;
    vTaskDelay(pdMS_TO_TICKS(1000));

    char ssid[33] = {0};
    char pass[65] = {0};

    if (!web_portal_get_saved_wifi(ssid, sizeof(ssid), pass, sizeof(pass)))
    {
        ESP_LOGI(TAG, "Sin credenciales Wi-Fi en NVS; omitiendo SNTP.");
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

    ESP_LOGI(TAG, "Conectando a router '%s' para sincronizar hora NTP...", ssid);
    esp_wifi_set_mode(WIFI_MODE_STA);
    esp_wifi_set_config(WIFI_IF_STA, &sta_cfg);
    esp_wifi_connect();

    EventBits_t bits = xEventGroupWaitBits(time_events, BIT_GOT_IP, pdFALSE, pdTRUE,
                                           pdMS_TO_TICKS(8000));

    if ((bits & BIT_GOT_IP) && !web_portal_is_running())
    {
        esp_sntp_setoperatingmode(ESP_SNTP_OPMODE_POLL);
        esp_sntp_setservername(0, "pool.ntp.org");
        esp_sntp_setservername(1, "google.com");
        sntp_set_time_sync_notification_cb(sntp_sync_notification_cb);
        esp_sntp_init();

        xEventGroupWaitBits(time_events, BIT_NTP_SYNCED, pdFALSE, pdTRUE,
                            pdMS_TO_TICKS(4000));
        esp_sntp_stop();
    }
    else
    {
        ESP_LOGW(TAG, "No se obtuvo IP del router '%s'.", ssid);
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
        ESP_LOGI(TAG, "Reloj sincronizado (Bolivia UTC-4): %02d:%02d:%02d",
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
