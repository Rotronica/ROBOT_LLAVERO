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

/* ============================================================================
 * CONFIGURACIÓN DE RED Y PARÁMETROS DE BANDA (ESP-NOW)
 * ============================================================================ */
#define WIFI_CHANNEL 1
#define BEACON_INTERVAL_MS 350    // Beacons cada 350 ms para respuesta rápida
#define PEER_TIMEOUT_MS 3500      // 3.5 s de tolerancia antes de marcar desconectado
#define MAX_BAND_MEMBERS 4        // Capacidad máxima de la banda (1 líder + 3 compañeros)
#define REQUIRED_ROBOTS_TO_PLAY 2 // Cantidad mínima de robots en zona FOUND para iniciar

/* ============================================================================
 * UMBRALES DE PROXIMIDAD CON HISTÉRESIS
 * ============================================================================ */
#define RSSI_ENTER_FOUND -55 // Entra a tocar si >= -55 dBm
#define RSSI_EXIT_FOUND -66  // Corta la música al instante si se alejan a < -66 dBm
#define RSSI_NEAR_TH -66
#define RSSI_MEDIUM_TH -76
#define RSSI_FAR_TH -86

/* ============================================================================
 * ESTRUCTURAS DE DATOS
 * ============================================================================ */
typedef struct __attribute__((packed))
{
    uint8_t type;         // 0 = beacon, 1 = start_music, 2 = sync_keepalive
    uint8_t sender_id;    // ID único del emisor (1..254)
    uint8_t role;         // Rol actual (0..3)
    uint8_t leader_phase; // Fase visual del emisor para sincronizar expresiones de ojos
    uint32_t timing_ms;   // Delay de arranque o tiempo transcurrido
    uint8_t song_index;   // Índice de la canción
} band_packet_t;

typedef struct
{
    bool active;
    uint8_t id;
    uint8_t role;
    int8_t filtered_rssi;
    bool in_found_zone;
    TickType_t last_seen;
} peer_member_t;

/* ============================================================================
 * VARIABLES INTERNAS DE ESTADO
 * ============================================================================ */
static uint8_t my_id = 0;
static uint8_t my_role = 0;
static volatile bool is_enabled = false;
static volatile int8_t best_rssi = -100;
static volatile proximity_phase_t last_phase = PROXIMITY_PHASE_SOLO;

static peer_member_t peers[MAX_BAND_MEMBERS - 1] = {0};
static volatile bool song_playing = false;
static uint8_t current_song = 0;
static TickType_t song_start_tick = 0;

static TimerHandle_t beacon_timer = NULL;
static TimerHandle_t music_sync_timer = NULL;

static void (*proximity_callback)(proximity_phase_t) = NULL;
static void (*music_start_callback)(uint8_t song_index, uint8_t assigned_role) = NULL;
static void (*music_stop_callback)(void) = NULL;

static const uint8_t broadcast_mac[6] = {0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF};

void robot_network_send_beacon(void);
void robot_network_send_start_music(uint8_t song_index, uint32_t delay_ms);

/* ============================================================================
 * FUNCIONES AUXILIARES
 * ============================================================================ */
static proximity_phase_t compute_hysteresis_phase(int8_t rssi, proximity_phase_t current)
{
    if (rssi <= -95)
        return PROXIMITY_PHASE_SOLO;

    if (current == PROXIMITY_PHASE_FOUND)
    {
        if (rssi >= RSSI_EXIT_FOUND)
            return PROXIMITY_PHASE_FOUND;
    }
    else
    {
        if (rssi >= RSSI_ENTER_FOUND)
            return PROXIMITY_PHASE_FOUND;
    }

    if (rssi >= RSSI_NEAR_TH)
        return PROXIMITY_PHASE_NEAR;
    if (rssi >= RSSI_MEDIUM_TH)
        return PROXIMITY_PHASE_MEDIUM;
    if (rssi >= RSSI_FAR_TH)
        return PROXIMITY_PHASE_FAR;

    return PROXIMITY_PHASE_SOLO;
}

static uint8_t compute_dynamic_band_role(void)
{
    uint8_t my_rank = 0;
    uint8_t total_active = 1;

    for (int i = 0; i < (MAX_BAND_MEMBERS - 1); i++)
    {
        if (peers[i].active)
        {
            total_active++;
            if (peers[i].id < my_id)
            {
                my_rank++;
            }
        }
    }

    if (total_active == 2)
    {
        return (my_rank == 0) ? 0 : 2;
    }

    return my_rank % 4;
}

static void stop_band_immediately(const char *reason)
{
    if (!song_playing)
        return;

    song_playing = false;
    xTimerStop(music_sync_timer, 0);
    ESP_LOGI(TAG, ">>> BANDA DETENIDA (%s) <<<", reason);

    if (music_stop_callback)
    {
        music_stop_callback();
    }
}

static void music_sync_timer_cb(TimerHandle_t xTimer)
{
    (void)xTimer;
    song_start_tick = xTaskGetTickCount();
    my_role = compute_dynamic_band_role();

    ESP_LOGI(TAG, ">>> BANDA INICIADA | Cancion=%d | Rol Dinamico=%d <<<",
             current_song, my_role);

    if (music_start_callback)
    {
        music_start_callback(current_song, my_role);
    }
}

static void schedule_synced_music(uint8_t song_index, uint32_t delay_ms)
{
    if (song_playing)
        return;

    song_playing = true;
    current_song = song_index;

    if (delay_ms < 10)
        delay_ms = 10;

    xTimerChangePeriod(music_sync_timer, pdMS_TO_TICKS(delay_ms), 0);
    xTimerStart(music_sync_timer, 0);
}

static uint8_t update_peers_and_count_found(uint8_t sender_id, uint8_t role, int8_t raw_rssi, bool is_new_packet)
{
    TickType_t now = xTaskGetTickCount();
    int empty_slot = -1;
    int existing_slot = -1;

    for (int i = 0; i < (MAX_BAND_MEMBERS - 1); i++)
    {
        if (peers[i].active)
        {
            if ((now - peers[i].last_seen) * portTICK_PERIOD_MS > PEER_TIMEOUT_MS)
            {
                peers[i].active = false;
                peers[i].in_found_zone = false;
            }
            else if (is_new_packet && peers[i].id == sender_id)
            {
                existing_slot = i;
            }
        }
        if (!peers[i].active && empty_slot == -1)
        {
            empty_slot = i;
        }
    }

    if (is_new_packet)
    {
        if (existing_slot != -1)
        {
            // Filtro EMA (50% historial + 50% nueva muestra) -> Responde rápido al alejarse sin perder estabilidad
            peers[existing_slot].filtered_rssi =
                (int8_t)(((int)peers[existing_slot].filtered_rssi + (int)raw_rssi) / 2);
            peers[existing_slot].role = role;
            peers[existing_slot].last_seen = now;

            if (peers[existing_slot].in_found_zone)
            {
                if (peers[existing_slot].filtered_rssi < RSSI_EXIT_FOUND)
                    peers[existing_slot].in_found_zone = false;
            }
            else
            {
                if (peers[existing_slot].filtered_rssi >= RSSI_ENTER_FOUND)
                    peers[existing_slot].in_found_zone = true;
            }
        }
        else if (empty_slot != -1)
        {
            peers[empty_slot].active = true;
            peers[empty_slot].id = sender_id;
            peers[empty_slot].role = role;
            peers[empty_slot].filtered_rssi = raw_rssi;
            peers[empty_slot].in_found_zone = (raw_rssi >= RSSI_ENTER_FOUND);
            peers[empty_slot].last_seen = now;
        }
    }

    uint8_t found_count = 1;
    int8_t max_filtered_rssi = -100;

    for (int i = 0; i < (MAX_BAND_MEMBERS - 1); i++)
    {
        if (peers[i].active)
        {
            if (peers[i].filtered_rssi > max_filtered_rssi)
                max_filtered_rssi = peers[i].filtered_rssi;

            if (peers[i].in_found_zone)
                found_count++;
        }
    }

    best_rssi = max_filtered_rssi;
    return found_count;
}

static bool am_i_band_leader(void)
{
    for (int i = 0; i < (MAX_BAND_MEMBERS - 1); i++)
    {
        if (peers[i].active && peers[i].id < my_id)
            return false;
    }
    return true;
}

/* ============================================================================
 * CALLBACKS DE ESP-NOW Y TIMER
 * ============================================================================ */
static void on_recv(const esp_now_recv_info_t *info, const uint8_t *data, int len)
{
    if (!is_enabled || !info || !data || len != sizeof(band_packet_t))
        return;

    const band_packet_t *pkt = (const band_packet_t *)data;
    if (pkt->sender_id == my_id)
        return;

    int8_t raw_rssi = info->rx_ctrl ? info->rx_ctrl->rssi : -100;
    uint8_t total_found = update_peers_and_count_found(pkt->sender_id, pkt->role, raw_rssi, true);

    // 1. Corte inmediato de música si se alejaron por debajo del umbral de salida
    if (song_playing && total_found < REQUIRED_ROBOTS_TO_PLAY)
    {
        stop_band_immediately("RSSI cayo al alejarse");
    }

    // 2. Calcular fase local y sincronizar con la fase visual del Líder si es un seguidor
    proximity_phase_t phase = compute_hysteresis_phase(best_rssi, last_phase);
    if (!am_i_band_leader() && pkt->sender_id < my_id && phase != PROXIMITY_PHASE_SOLO)
    {
        proximity_phase_t leader_p = (proximity_phase_t)pkt->leader_phase;
        if (leader_p > PROXIMITY_PHASE_SOLO && leader_p <= PROXIMITY_PHASE_FOUND)
        {
            phase = leader_p;
        }
    }

    if (phase != last_phase)
    {
        last_phase = phase;
        if (proximity_callback)
            proximity_callback(phase);
    }

    // 3. Orden inicial de música del líder
    if (pkt->type == 1 && !song_playing && total_found >= REQUIRED_ROBOTS_TO_PLAY)
    {
        schedule_synced_music(pkt->song_index, pkt->timing_ms);
        return;
    }

    // 4. Re-enganche automático si el líder sigue tocando y estamos en rango FOUND
    if (pkt->type == 2 && !song_playing && total_found >= REQUIRED_ROBOTS_TO_PLAY)
    {
        ESP_LOGI(TAG, "Re-enganche automatico con la banda!");
        schedule_synced_music(pkt->song_index, 50);
        return;
    }

    // 5. Si soy el líder y alcanzamos el quórum en zona FOUND
    if (total_found >= REQUIRED_ROBOTS_TO_PLAY && !song_playing && am_i_band_leader())
    {
        uint32_t sync_delay = 350;
        robot_network_send_start_music(0, sync_delay);
        schedule_synced_music(0, sync_delay);
    }
}

static void on_sent(const esp_now_send_info_t *tx_info, esp_now_send_status_t status)
{
    (void)tx_info;
    (void)status;
}

static void beacon_timer_cb(TimerHandle_t xTimer)
{
    (void)xTimer;
    if (!is_enabled)
        return;

    uint8_t found_now = update_peers_and_count_found(0, 0, -100, false);

    if (song_playing && found_now < REQUIRED_ROBOTS_TO_PLAY)
    {
        stop_band_immediately("Timer detecto salida de rango");
    }

    proximity_phase_t phase = compute_hysteresis_phase(best_rssi, last_phase);
    if (phase != last_phase)
    {
        last_phase = phase;
        if (proximity_callback)
            proximity_callback(phase);
    }

    ESP_LOGI(TAG, "Banda:%d/%d | RSSI:%d | Fase:%d | Rol:%d | Tocando:%s",
             found_now, REQUIRED_ROBOTS_TO_PLAY, best_rssi, last_phase, my_role,
             song_playing ? "SI" : "NO");

    robot_network_send_beacon();
}

/* ============================================================================
 * API PÚBLICA
 * ============================================================================ */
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

    ESP_ERROR_CHECK(esp_wifi_set_ps(WIFI_PS_NONE));
    ESP_ERROR_CHECK(esp_wifi_set_max_tx_power(44));
    ESP_ERROR_CHECK(esp_wifi_set_channel(WIFI_CHANNEL, WIFI_SECOND_CHAN_NONE));

    my_id = (uint8_t)((esp_random() % 254) + 1);
    my_role = my_id % 4;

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
    music_sync_timer = xTimerCreate("music_sync", pdMS_TO_TICKS(350), pdFALSE, NULL, music_sync_timer_cb);

    ESP_LOGI(TAG, "ESP-NOW Banda Estabilizado. ID=%d, Rol inicial=%d", my_id, my_role);
}

void robot_network_send_beacon(void)
{
    if (!is_enabled)
        return;

    uint8_t pkt_type = (song_playing && am_i_band_leader()) ? 2 : 0;
    uint32_t elapsed = song_playing ? (uint32_t)((xTaskGetTickCount() - song_start_tick) * portTICK_PERIOD_MS) : 0;

    band_packet_t pkt = {
        .type = pkt_type,
        .sender_id = my_id,
        .role = my_role,
        .leader_phase = (uint8_t)last_phase,
        .timing_ms = elapsed,
        .song_index = current_song};
    esp_now_send(broadcast_mac, (uint8_t *)&pkt, sizeof(pkt));
}

void robot_network_set_enabled(bool enabled)
{
    is_enabled = enabled;
    if (enabled)
    {
        memset(peers, 0, sizeof(peers));
        song_playing = false;
        last_phase = PROXIMITY_PHASE_SOLO;
        best_rssi = -100;
        xTimerStart(beacon_timer, 0);
        robot_network_send_beacon();
    }
    else
    {
        stop_band_immediately("Modo encuentro desactivado");
        xTimerStop(beacon_timer, 0);
        xTimerStop(music_sync_timer, 0);
    }
}

bool robot_network_is_enabled(void) { return is_enabled; }
int8_t robot_network_get_best_rssi(void) { return best_rssi; }
void robot_network_set_proximity_cb(void (*cb)(proximity_phase_t)) { proximity_callback = cb; }
void robot_network_set_music_start_cb(void (*cb)(uint8_t song_index, uint8_t assigned_role)) { music_start_callback = cb; }
void robot_network_set_music_stop_cb(void (*cb)(void)) { music_stop_callback = cb; }

void robot_network_notify_song_finished(void)
{
    song_playing = false;
}

void robot_network_send_start_music(uint8_t song_index, uint32_t delay_ms)
{
    band_packet_t pkt = {
        .type = 1,
        .sender_id = my_id,
        .role = my_role,
        .leader_phase = (uint8_t)last_phase,
        .timing_ms = delay_ms,
        .song_index = song_index};
    esp_now_send(broadcast_mac, (uint8_t *)&pkt, sizeof(pkt));
}
