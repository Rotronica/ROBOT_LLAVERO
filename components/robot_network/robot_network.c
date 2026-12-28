/**
 * @file robot_network.c
 * @brief Implementación de la red distribuida ESP-NOW para sincronización de banda.
 *
 * ARQUITECTURA DE SINCRONIZACIÓN:
 * 1. DESCUBRIMIENTO: Cada robot transmite un `band_packet_t` cada 350 ms (`BEACON_INTERVAL_MS`).
 * 2. ELECCIÓN DE LÍDER: El robot activo con menor `my_id` actúa como Líder automáticamente.
 * 3. ARRANQUE Y REPETICIÓN CONTINUA: Cuando al menos `REQUIRED_ROBOTS_TO_PLAY` robots están en
 *    zona `FOUND`, `song_playing == false` y ningún compañero está tocando a mitad de vuelta,
 *    el Líder emite `type = 1` (`start_music`) para que todos inicien al unísono.
 * 4. ESPERA DE VUELTA AL SALIR DEL MENÚ: Si un robot sale del menú mientras el grupo ya está
 *    tocando (`peer_currently_playing == true`), espera en silencio hasta que termine la pista
 *    en curso y arranca sincronizado en la siguiente vuelta.
 */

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
#define WIFI_CHANNEL 1             /**< Canal Wi-Fi fijo para todos los robots */
#define BEACON_INTERVAL_MS 350     /**< Periodo de emisión de beacons (350 ms) */
#define PEER_TIMEOUT_MS 3500       /**< Tiempo sin recibir paquetes para dar de baja a un peer */
#define MAX_BAND_MEMBERS 4         /**< Capacidad máxima de la banda (1 líder + 3 compañeros) */
#define REQUIRED_ROBOTS_TO_PLAY 2  /**< Mínimo de robots en zona FOUND para iniciar música */
#define LOOP_RESTART_DELAY_MS 1200 /**< Pausa sincronizada entre vueltas al repetir la canción */

/* ============================================================================
 * UMBRALES DE PROXIMIDAD CON HISTÉRESIS EN TODAS LAS ZONAS (dBm)
 * ============================================================================ */

/* ============================================================================
 * GUÍA DE CALIBRACIÓN DE UMBRALES DE PROXIMIDAD E HISTÉRESIS (dBm)
 *
 * 1. FÓRMULA APROXIMADA (ESP32-C3 con potencia TX = 44 / 11 dBm):
 *    RSSI(d) ≈ -68 - 22 * log10(d_metros)
 *    (Cada vez que duplicas la distancia, la señal cae ~6.5 dBm).
 *
 * 2. TABLA DE EQUIVALENCIA DISTANCIA <-> RSSI (para elegir tus umbrales):
 *    - ~10 cm  (0.10 m)  ->  -48 dBm   |   - ~1.0 m  (100 cm) ->  -68 dBm
 *    - ~20 cm  (0.20 m)  ->  -53 dBm   |   - ~2.0 m  (200 cm) ->  -75 dBm
 *    - ~30 cm  (0.30 m)  ->  -57 dBm   |   - ~4.0 m  (400 cm) ->  -81 dBm
 *    - ~50 cm  (0.50 m)  ->  -62 dBm   |   - ~8.0 m  (800 cm) ->  -88 dBm
 *
 * 3. REGLAS DE ORO AL AJUSTAR A TU GUSTO:
 *    a) Orden estricto (de más cerca a más lejos):
 *       FOUND > NEAR > MEDIUM > FAR > SOLO
 *    b) Histéresis (banda muerta contra rebotes de señal):
 *       Mantén siempre `EXIT = ENTER - 4` (o `-5` dBm). Ejemplo: si subes
 *       `RSSI_ENTER_FOUND` a `-52`, pon `RSSI_EXIT_FOUND` en `-56` o `-57`.
 *    c) Separación entre zonas:
 *       Deja al menos `4 a 5 dBm` entre el `EXIT` de una zona y el `ENTER`
 *       de la siguiente para que no salten dos estados a la vez.
 * ============================================================================ */

/* Zona 4: BANDA / PARTY (~30 cm a la redonda del Guía) */
#define RSSI_ENTER_FOUND -57  /**< Entra a tocar en banda (~30 cm) */
#define RSSI_EXIT_FOUND -61   /**< Se calla al alejarse (~40 cm, histéresis 4 dB) */

/* Zona 3: NEAR / EXCITED (~45 cm a ~85 cm) */
#define RSSI_ENTER_NEAR -66   /**< Sube de MEDIUM a NEAR (~80 cm) */
#define RSSI_EXIT_NEAR -71    /**< Baja de NEAR a MEDIUM (~1.2 m, histéresis 5 dB) */

/* Zona 2: MEDIUM / ALERT (~1.2 m a ~2.5 m) */
#define RSSI_ENTER_MEDIUM -76 /**< Sube de FAR a MEDIUM (~2.2 m) */
#define RSSI_EXIT_MEDIUM -81  /**< Baja de MEDIUM a FAR (~3.8 m, histéresis 5 dB) */

/* Zona 1: FAR / RADAR (~3.8 m a ~7.5 m; por debajo de -91 dBm vuelve a SOLO) */
#define RSSI_ENTER_FAR -86    /**< Sube de SOLO a FAR (~6.5 m) */
#define RSSI_EXIT_FAR -91     /**< Baja de FAR a SOLO (~10 m, histéresis 5 dB) */


/* ============================================================================
 * ESTRUCTURAS DE DATOS
 * ============================================================================ */

/** @brief Trama compacta transmitida por broadcast ESP-NOW. */
typedef struct __attribute__((packed))
{
    uint8_t type;         /**< 0 = beacon normal, 1 = orden inicio música, 2 = keepalive tocando */
    uint8_t sender_id;    /**< Identificador aleatorio único del robot (1..254) */
    uint8_t role;         /**< Instrumento asignado actualmente (0..3) */
    uint8_t leader_phase; /**< Fase visual actual para sincronizar expresiones en seguidores */
    uint32_t timing_ms;   /**< Retardo de inicio (type 1) o tiempo transcurrido (type 2) */
    uint8_t song_index;   /**< Índice de la canción seleccionada */
} band_packet_t;

/** @brief Registro de estado de cada robot compañero detectado. */
typedef struct
{
    bool active;          /**< true si el slot contiene un compañero activo */
    uint8_t id;           /**< ID del compañero */
    uint8_t role;         /**< Rol del compañero */
    int8_t filtered_rssi; /**< RSSI suavizado mediante filtro EMA */
    bool in_found_zone;   /**< true si el compañero está dentro del umbral FOUND */
    TickType_t last_seen; /**< Marca de tiempo del último paquete recibido */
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
static TickType_t last_peer_playing_tick = 0; /**< Marca temporal del último compañero tocando */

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

/**
 * @brief Calcula la fase de proximidad aplicando histéresis de 5 a 10 dB en TODAS las fronteras
 *        para evitar oscilaciones de pitidos y ojos cuando pasa una mano por delante.
 * @param rssi Intensidad de señal filtrada del compañero más cercano (dBm).
 * @param current Fase de proximidad actualmente activa.
 * @return Nueva fase estabilizada (`proximity_phase_t`).
 */
static proximity_phase_t compute_hysteresis_phase(int8_t rssi, proximity_phase_t current)
{
    if (rssi <= -95)
        return PROXIMITY_PHASE_SOLO;

    /* 1. Zona FOUND (Banda tocando) */
    if (current == PROXIMITY_PHASE_FOUND)
    {
        if (rssi >= RSSI_EXIT_FOUND)
            return PROXIMITY_PHASE_FOUND;
    }
    else if (rssi >= RSSI_ENTER_FOUND)
    {
        return PROXIMITY_PHASE_FOUND;
    }

    /* 2. Zona NEAR (Muy cerca) */
    if (current == PROXIMITY_PHASE_NEAR)
    {
        if (rssi >= RSSI_EXIT_NEAR)
            return PROXIMITY_PHASE_NEAR;
    }
    else if (rssi >= RSSI_ENTER_NEAR)
    {
        return PROXIMITY_PHASE_NEAR;
    }

    /* 3. Zona MEDIUM (Distancia media) */
    if (current == PROXIMITY_PHASE_MEDIUM)
    {
        if (rssi >= RSSI_EXIT_MEDIUM)
            return PROXIMITY_PHASE_MEDIUM;
    }
    else if (rssi >= RSSI_ENTER_MEDIUM)
    {
        return PROXIMITY_PHASE_MEDIUM;
    }

    /* 4. Zona FAR (Lejos) */
    if (current == PROXIMITY_PHASE_FAR)
    {
        if (rssi >= RSSI_EXIT_FAR)
            return PROXIMITY_PHASE_FAR;
    }
    else if (rssi >= RSSI_ENTER_FAR)
    {
        return PROXIMITY_PHASE_FAR;
    }

    return PROXIMITY_PHASE_SOLO;
}


/**
 * @brief Asigna el instrumento según el ranking de IDs activos (menor ID = Trompeta).
 * @note En dúo (2 robots), asigna Rol 0 (Trompeta) y Rol 2 (Trombón).
 */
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

/**
 * @brief Detiene la sesión musical activa y notifica a `robot_life` para silenciar el audio.
 */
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
    /* Forzar salida inmediata de EYES_STATE_PARTY para evitar ojos congelados al separarse */
    if (last_phase == PROXIMITY_PHASE_FOUND)
    {
        last_phase = PROXIMITY_PHASE_NEAR;
        if (proximity_callback)
        {
            proximity_callback(PROXIMITY_PHASE_NEAR);
        }
    }
}

/**
 * @brief Callback ejecutado al vencer el retardo de sincronización para iniciar la música.
 */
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

/**
 * @brief Programa el arranque de la canción tras `delay_ms` milisegundos.
 */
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

/**
 * @brief Actualiza la tabla de peers, aplica filtro EMA al RSSI y cuenta cuántos están en FOUND.
 */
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
            /* Filtro EMA 75% historial + 25% nueva muestra (absorbe obstrucciones momentáneas) */
            peers[existing_slot].filtered_rssi =
            (int8_t)(((int)peers[existing_slot].filtered_rssi * 3 + (int)raw_rssi) / 4);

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

/**
 * @brief Determina si este robot tiene el ID más bajo entre todos los compañeros activos.
 */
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

/**
 * @brief Callback ejecutado por el stack Wi-Fi al recibir un paquete ESP-NOW.
 */
static void on_recv(const esp_now_recv_info_t *info, const uint8_t *data, int len)
{
    if (!is_enabled || !info || !data || len != sizeof(band_packet_t))
        return;

    const band_packet_t *pkt = (const band_packet_t *)data;
    if (pkt->sender_id == my_id)
        return;

    int8_t raw_rssi = info->rx_ctrl ? info->rx_ctrl->rssi : -100;
    uint8_t total_found = update_peers_and_count_found(pkt->sender_id, pkt->role, raw_rssi, true);

    /* Registrar si algún compañero sigue reproduciendo su vuelta en curso */
    if (pkt->type == 2)
    {
        last_peer_playing_tick = xTaskGetTickCount();
    }

    /* 1. Corte inmediato si salieron de rango */
    if (song_playing && total_found < REQUIRED_ROBOTS_TO_PLAY)
    {
        stop_band_immediately("RSSI cayo al alejarse");
    }

    /* 2. Sincronizar fase visual con el Líder */
    proximity_phase_t phase = compute_hysteresis_phase(best_rssi, last_phase);
    /* Si la banda se detuvo (`!song_playing`), jamás permitir que la cara siga en PARTY */
    if (!song_playing && phase == PROXIMITY_PHASE_FOUND)
    {
        phase = PROXIMITY_PHASE_NEAR;
    }

    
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

    /* 3. SOLO arrancar cuando llega orden limpia de inicio de vuelta (pkt->type == 1) */
    if (pkt->type == 1 && !song_playing && total_found >= REQUIRED_ROBOTS_TO_PLAY)
    {
        schedule_synced_music(pkt->song_index, pkt->timing_ms);
        return;
    }

    /* 4. Arranque inicial si soy el Líder, alcanzamos quórum y NADIE está tocando a medias */
    bool peer_currently_playing = (last_peer_playing_tick != 0) &&
                                  ((xTaskGetTickCount() - last_peer_playing_tick) < pdMS_TO_TICKS(1500));
    if (total_found >= REQUIRED_ROBOTS_TO_PLAY && !song_playing && !peer_currently_playing && am_i_band_leader())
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

/**
 * @brief Temporizador periódico (cada 350 ms): purga peers inactivos, gestiona el bucle
 *        continuo de la canción y emite el beacon de presencia.
 */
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

    /* BUCLE CONTINUO: Solo inicia la siguiente vuelta si NINGÚN compañero sigue tocando a medias */
    bool peer_currently_playing = (last_peer_playing_tick != 0) &&
                                  ((xTaskGetTickCount() - last_peer_playing_tick) < pdMS_TO_TICKS(1500));
    if (!song_playing && !peer_currently_playing && found_now >= REQUIRED_ROBOTS_TO_PLAY && am_i_band_leader())
    {
        ESP_LOGI(TAG, ">>> REPETICIÓN CONTINUA DE BANDA (siguiente vuelta) <<<");
        robot_network_send_start_music(0, LOOP_RESTART_DELAY_MS);
        schedule_synced_music(0, LOOP_RESTART_DELAY_MS);
    }

    proximity_phase_t phase = compute_hysteresis_phase(best_rssi, last_phase);
    /* Si la banda se detuvo (`!song_playing`), jamás permitir que la cara siga en PARTY */
    if (!song_playing && phase == PROXIMITY_PHASE_FOUND)
    {
        phase = PROXIMITY_PHASE_NEAR;
    }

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

    esp_netif_create_default_wifi_sta();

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

    /* Cualquier robot que esté tocando emite type=2 para avisar que la vuelta sigue activa */
    uint8_t pkt_type = song_playing ? 2 : 0;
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
        /* Restaurar parámetros de radio óptimos para ESP-NOW tras uso de Wi-Fi STA/AP */
        esp_wifi_set_mode(WIFI_MODE_STA);
        esp_wifi_set_ps(WIFI_PS_NONE);
        esp_wifi_set_max_tx_power(44);
        esp_wifi_set_channel(WIFI_CHANNEL, WIFI_SECOND_CHAN_NONE);

        memset(peers, 0, sizeof(peers));
        song_playing = false;
        last_peer_playing_tick = 0;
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
