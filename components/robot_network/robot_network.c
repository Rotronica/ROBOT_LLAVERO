#include "robot_network.h"
#include "esp_wifi.h"
#include "esp_event.h"
#include "esp_netif.h"
#include "esp_now.h"
#include "esp_log.h"
#include "esp_random.h"
#include "nvs_flash.h"
#include "freertos/FreeRTOS.h"
#include "freertos/timers.h"
#include <string.h>

static const char *TAG = "ROBOT_NET";

#define WIFI_CHANNEL 1
#define BEACON_INTERVAL_MS 1000
#define PEER_TIMEOUT_MS 3500

typedef struct __attribute__((packed))
{
    uint8_t type; // 0=beacon, 1=start_music
    uint8_t sender_id;
    uint8_t role;
    uint32_t start_ms;
    uint8_t song_index;
} band_packet_t;

static uint8_t my_id = 0;
static uint8_t my_role = 0;
static volatile bool is_enabled = false;
static volatile int8_t best_rssi = -100;
static volatile proximity_phase_t last_phase = PROXIMITY_PHASE_SOLO;
static volatile TickType_t last_seen_tick = 0;

static volatile uint32_t tx_ok_count = 0;
static volatile uint32_t tx_fail_count = 0;
static volatile uint32_t rx_packets_count = 0;
static volatile int last_rx_len = 0;

static TimerHandle_t beacon_timer = NULL;
static void (*proximity_callback)(proximity_phase_t) = NULL;

static const uint8_t broadcast_mac[6] = {0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF};

void robot_network_send_beacon(void);

static proximity_phase_t rssi_to_phase(int8_t rssi)
{
    if (rssi >= -55)
        return PROXIMITY_PHASE_FOUND;
    if (rssi >= -65)
        return PROXIMITY_PHASE_NEAR;
    if (rssi >= -75)
        return PROXIMITY_PHASE_MEDIUM;
    if (rssi >= -85)
        return PROXIMITY_PHASE_FAR;
    return PROXIMITY_PHASE_SOLO;
}

static void on_recv(const esp_now_recv_info_t *info, const uint8_t *data, int len)
{
    if (!is_enabled || !info || !data)
        return;

    last_rx_len = len;
    rx_packets_count++;

    // Aceptamos tanto 8 bytes (packed) como 12 bytes (por si el otro nodo aún no se actualizó)
    if (len != sizeof(band_packet_t) && len != 12)
        return;

    const band_packet_t *pkt = (const band_packet_t *)data;
    if (pkt->sender_id == my_id)
        return;

    last_seen_tick = xTaskGetTickCount();

    if (info->rx_ctrl)
    {
        int8_t rssi = info->rx_ctrl->rssi;
        best_rssi = rssi;

        proximity_phase_t phase = rssi_to_phase(rssi);
        if (phase != last_phase)
        {
            last_phase = phase;
            if (proximity_callback)
            {
                proximity_callback(phase);
            }
        }
    }
}

static void on_sent(const esp_now_send_info_t *tx_info, esp_now_send_status_t status)
{
    (void)tx_info;
    if (status == ESP_NOW_SEND_SUCCESS)
        tx_ok_count++;
    else
        tx_fail_count++;
}

void robot_network_send_beacon(void)
{
    if (!is_enabled)
        return;

    band_packet_t pkt = {
        .type = 0,
        .sender_id = my_id,
        .role = my_role,
        .start_ms = 0,
        .song_index = 0};

    esp_err_t err = esp_now_send(broadcast_mac, (uint8_t *)&pkt, sizeof(pkt));
    if (err != ESP_OK)
    {
        ESP_LOGE(TAG, "Error enviando beacon: %s", esp_err_to_name(err));
    }
}

static void beacon_timer_cb(TimerHandle_t xTimer)
{
    (void)xTimer;
    if (!is_enabled)
        return;

    if (last_phase != PROXIMITY_PHASE_SOLO)
    {
        TickType_t elapsed_ms = (xTaskGetTickCount() - last_seen_tick) * portTICK_PERIOD_MS;
        if (elapsed_ms > PEER_TIMEOUT_MS)
        {
            last_phase = PROXIMITY_PHASE_SOLO;
            best_rssi = -100;
            ESP_LOGI(TAG, "Companero perdido -> Fase SOLO");
            if (proximity_callback)
            {
                proximity_callback(PROXIMITY_PHASE_SOLO);
            }
        }
    }

    ESP_LOGI(TAG, "TX_OK:%lu TX_FAIL:%lu | RX:%lu (len=%d) | RSSI:%d | Fase:%d",
             (unsigned long)tx_ok_count,
             (unsigned long)tx_fail_count,
             (unsigned long)rx_packets_count,
             last_rx_len,
             best_rssi,
             last_phase);

    robot_network_send_beacon();
}

void robot_network_init(void)
{
    esp_err_t ret = nvs_flash_init();
    if (ret == ESP_ERR_NVS_NO_FREE_PAGES || ret == ESP_ERR_NVS_NEW_VERSION_FOUND)
    {
        ESP_ERROR_CHECK(nvs_flash_erase());
        ret = nvs_flash_init();
    }
    ESP_ERROR_CHECK(ret);

    ESP_ERROR_CHECK(esp_netif_init());
    esp_err_t evt_err = esp_event_loop_create_default();
    if (evt_err != ESP_OK && evt_err != ESP_ERR_INVALID_STATE)
    {
        ESP_ERROR_CHECK(evt_err);
    }

    wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_wifi_init(&cfg));
    ESP_ERROR_CHECK(esp_wifi_set_storage(WIFI_STORAGE_RAM));
    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_STA));
    ESP_ERROR_CHECK(esp_wifi_start());

    // Desactivar ahorro de energía y ajustar potencia para antena cerámica ESP32-C3 Super Mini
    ESP_ERROR_CHECK(esp_wifi_set_ps(WIFI_PS_NONE));
    ESP_ERROR_CHECK(esp_wifi_set_max_tx_power(44)); // 11 dBm evita saturación de cristal en Super Mini
    ESP_ERROR_CHECK(esp_wifi_set_channel(WIFI_CHANNEL, WIFI_SECOND_CHAN_NONE));

    my_id = (uint8_t)((esp_random() % 254) + 1);

    ESP_ERROR_CHECK(esp_now_init());
    ESP_ERROR_CHECK(esp_now_register_recv_cb(on_recv));
    ESP_ERROR_CHECK(esp_now_register_send_cb(on_sent));

    esp_now_peer_info_t peer = {0};
    memcpy(peer.peer_addr, broadcast_mac, 6);
    peer.channel = WIFI_CHANNEL;
    peer.ifidx = WIFI_IF_STA;
    peer.encrypt = false;
    ESP_ERROR_CHECK(esp_now_add_peer(&peer));

    beacon_timer = xTimerCreate("beacon", pdMS_TO_TICKS(BEACON_INTERVAL_MS), pdTRUE, NULL, beacon_timer_cb);
    ESP_LOGI(TAG, "ESP-NOW listo. ID=%d, Canal=%d", my_id, WIFI_CHANNEL);
}

void robot_network_set_enabled(bool enabled)
{
    is_enabled = enabled;
    if (enabled)
    {
        last_phase = PROXIMITY_PHASE_SOLO;
        best_rssi = -100;
        rx_packets_count = 0;
        tx_ok_count = 0;
        tx_fail_count = 0;
        xTimerStart(beacon_timer, 0);
        robot_network_send_beacon();
    }
    else
    {
        xTimerStop(beacon_timer, 0);
    }
    ESP_LOGI(TAG, "Modo Encuentro %s", enabled ? "ACTIVADO" : "DESACTIVADO");
}

bool robot_network_is_enabled(void) { return is_enabled; }
int8_t robot_network_get_best_rssi(void) { return best_rssi; }
void robot_network_set_proximity_cb(void (*cb)(proximity_phase_t)) { proximity_callback = cb; }

void robot_network_send_start_music(uint8_t song_index, uint32_t delay_ms)
{
    uint32_t start_ms = (uint32_t)(xTaskGetTickCount() * portTICK_PERIOD_MS) + delay_ms;
    band_packet_t pkt = {
        .type = 1,
        .sender_id = my_id,
        .role = my_role,
        .start_ms = start_ms,
        .song_index = song_index};

    esp_err_t err = esp_now_send(broadcast_mac, (uint8_t *)&pkt, sizeof(pkt));
    if (err != ESP_OK)
    {
        ESP_LOGE(TAG, "Error enviando start_music: %s", esp_err_to_name(err));
    }
}
