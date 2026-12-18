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
#define BEACON_INTERVAL_MS 400    // Envío de presencia cada 400 ms para respuesta fluida
#define PEER_TIMEOUT_MS 4000      // Tiempo máximo sin recibir paquetes antes de dar por perdido a un compañero
#define MAX_BAND_MEMBERS 4        // Capacidad máxima de la banda (1 líder + 3 compañeros)
#define REQUIRED_ROBOTS_TO_PLAY 2 // Cantidad mínima de robots en zona FOUND para iniciar (cambiar a 4 en producción)

/* ============================================================================
 * UMBRALES DE PROXIMIDAD CON HISTÉRESIS (Evita oscilaciones entre estados)
 * ============================================================================ */
#define RSSI_ENTER_FOUND -55 // Entra a modo banda si el RSSI filtrado sube a >= -55 dBm
#define RSSI_EXIT_FOUND -68  // Solo sale de modo banda si cae por debajo de -68 dBm (margen de 13 dBm)
#define RSSI_NEAR_TH -66
#define RSSI_MEDIUM_TH -76
#define RSSI_FAR_TH -86

/* ============================================================================
 * ESTRUCTURAS DE DATOS
 * ============================================================================ */

/**
 * @brief Estructura empaquetada (__attribute__((packed))) para transmisión ESP-NOW.
 * Evita bytes de relleno (padding) ocultos en la arquitectura RISC-V del ESP32-C3.
 */
typedef struct __attribute__((packed))
{
    uint8_t type;       // 0 = beacon de presencia, 1 = orden de inicio de música, 2 = latido de sincronización
    uint8_t sender_id;  // Identificador único aleatorio del robot emisor (1..254)
    uint8_t role;       // Rol actual del emisor (0=Trompeta, 1=Barítono, 2=Bombardino, 3=Percusión)
    uint32_t timing_ms; // En type=1: tiempo restante (ms) para arrancar; en type=2: ms transcurridos de canción
    uint8_t song_index; // Índice de la canción seleccionada
} band_packet_t;

/**
 * @brief Registro de cada compañero detectado en las cercanías.
 */
typedef struct
{
    bool active;          // Indica si la ranura está ocupada por un robot activo
    uint8_t id;           // ID único del compañero
    uint8_t role;         // Último rol reportado por el compañero
    int8_t filtered_rssi; // RSSI suavizado mediante filtro EMA (Media Móvil Exponencial)
    bool in_found_zone;   // True si el compañero está dentro del umbral de encuentro con histéresis
    TickType_t last_seen; // Marca de tiempo FreeRTOS del último paquete recibido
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

/* Prototipos internos */
void robot_network_send_beacon(void);
void robot_network_send_start_music(uint8_t song_index, uint32_t delay_ms);

/* ============================================================================
 * FUNCIONES AUXILIARES DE CÁLCULO Y LÓGICA DE BANDA
 * ============================================================================ */

/**
 * @brief Convierte el RSSI filtrado en una fase de proximidad aplicando histéresis.
 *
 * @param rssi RSSI suavizado del compañero más cercano.
 * @param current Fase de proximidad actual del robot.
 * @return proximity_phase_t Nueva fase estabilizada.
 */
static proximity_phase_t compute_hysteresis_phase(int8_t rssi, proximity_phase_t current)
{
    if (rssi <= -95)
        return PROXIMITY_PHASE_SOLO;

    // Si ya estaba en FOUND, aplica histéresis de salida (-68 dBm) para evitar cortes por ruido del buzzer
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

/**
 * @brief Asigna un instrumento único a este robot ordenando los IDs presentes de menor a mayor.
 * Garantiza que nunca dos robots repitan instrumento al tocar juntos.
 *
 * - Con 2 robots: asigna Rol 0 (Trompeta) y Rol 2 (Bombardino/Bajo).
 * - Con 3 o 4 robots: asigna Rol 0 (Trompeta), Rol 1 (Barítono), Rol 2 (Bombardino) y Rol 3 (Percusión).
 *
 * @return uint8_t Rol asignado dinámicamente (0..3).
 */
static uint8_t compute_dynamic_band_role(void)
{
    uint8_t my_rank = 0;      // Cuántos compañeros activos tienen ID menor que el mío
    uint8_t total_active = 1; // Me cuento a mí mismo

    for (int i = 0; i < (MAX_BAND_MEMBERS - 1); i++)
    {
        if (peers[i].active) // <-- Sin exigir in_found_zone para evitar asimetría de 2 dBm
        {
            total_active++;
            if (peers[i].id < my_id)
            {
                my_rank++;
            }
        }
    }

    // Dúo de prueba (2 robots): garantiza Trompeta brillante (0) + Bombardino grave (2)
    if (total_active == 2)
    {
        return (my_rank == 0) ? 0 : 2;
    }

    // Banda de 3 o 4 robots: reparte 0, 1, 2, 3 sin repetir
    return my_rank % 4;
}

/**
 * @brief Callback del temporizador de cuenta regresiva sincronizada.
 * Se dispara simultáneamente en todos los robots al vencer delay_ms.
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
 * @brief Programa el arranque de la canción tras un retardo exacto de sincronización.
 *
 * @param song_index Índice de la canción a reproducir.
 * @param delay_ms Milisegundos de espera antes de iniciar el audio.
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
 * @brief Actualiza la tabla de compañeros activos, filtra su RSSI y cuenta cuántos están en rango FOUND.
 *
 * @param sender_id ID del paquete entrante (ignorado si is_new_packet es false).
 * @param role Rol reportado por el emisor.
 * @param raw_rssi RSSI crudo medido por el hardware Wi-Fi.
 * @param is_new_packet True si se llama desde recepción; False si es mantenimiento periódico.
 * @return uint8_t Total de robots (incluyendo este) dentro de la zona FOUND.
 */
static uint8_t update_peers_and_count_found(uint8_t sender_id, uint8_t role, int8_t raw_rssi, bool is_new_packet)
{
    TickType_t now = xTaskGetTickCount();
    int empty_slot = -1;
    int existing_slot = -1;

    // 1. Limpiar compañeros expirados por timeout y localizar ranura del emisor actual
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

    // 2. Actualizar métricas del compañero o registrarlo si es nuevo
    if (is_new_packet)
    {
        if (existing_slot != -1)
        {
            // Filtro EMA (75% historial + 25% nueva muestra) -> Elimina saltos bruscos de RSSI
            peers[existing_slot].filtered_rssi =
                (int8_t)(((int)peers[existing_slot].filtered_rssi * 3 + (int)raw_rssi) / 4);
            peers[existing_slot].role = role;
            peers[existing_slot].last_seen = now;

            // Aplicar histéresis individual al compañero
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

    // 3. Contar cuántos integrantes están en zona FOUND y obtener el mejor RSSI filtrado
    uint8_t found_count = 1; // Me cuento a mí mismo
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
 * @brief Determina si este robot es el director/líder de la banda (el de ID más bajo activo).
 *
 * @return true Si ningún compañero activo tiene un ID menor.
 * @return false Si existe al menos un compañero activo con ID menor.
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
 * CALLBACKS DE ESP-NOW Y TEMPORIZADOR DE PRESENCIA
 * ============================================================================ */

/**
 * @brief Callback de recepción de paquetes ESP-NOW (ejecutado en contexto de tarea Wi-Fi).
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

    proximity_phase_t phase = compute_hysteresis_phase(best_rssi, last_phase);
    if (phase != last_phase)
    {
        last_phase = phase;
        if (proximity_callback)
            proximity_callback(phase);
    }

    // Caso 1: Orden inicial de inicio sincronizado enviada por el líder
    if (pkt->type == 1 && !song_playing)
    {
        schedule_synced_music(pkt->song_index, pkt->timing_ms);
        return;
    }

    // Caso 2: Re-enganche automático si el líder ya está tocando y este nodo aún no
    if (pkt->type == 2 && !song_playing && total_found >= REQUIRED_ROBOTS_TO_PLAY)
    {
        ESP_LOGI(TAG, "Re-enganche automatico con la banda en curso!");
        schedule_synced_music(pkt->song_index, 50);
        return;
    }

    // Caso 3: Si este nodo es el líder y se alcanzó el quórum en zona FOUND, dispara la orden
    if (total_found >= REQUIRED_ROBOTS_TO_PLAY && !song_playing && am_i_band_leader())
    {
        uint32_t sync_delay = 350; // 350 ms para que todos reciban la orden y arranquen juntos
        robot_network_send_start_music(0, sync_delay);
        schedule_synced_music(0, sync_delay);
    }
}

/**
 * @brief Callback de confirmación de envío ESP-NOW.
 */
static void on_sent(const esp_now_send_info_t *tx_info, esp_now_send_status_t status)
{
    (void)tx_info;
    (void)status;
}

/**
 * @brief Temporizador periódico de mantenimiento de red y emisión de beacons.
 */
static void beacon_timer_cb(TimerHandle_t xTimer)
{
    (void)xTimer;
    if (!is_enabled)
        return;

    uint8_t found_now = update_peers_and_count_found(0, 0, -100, false);

    // Detener la banda solo si los integrantes salen realmente de la zona de histéresis (< -68 dBm)
    if (song_playing && found_now < REQUIRED_ROBOTS_TO_PLAY)
    {
        song_playing = false;
        xTimerStop(music_sync_timer, 0);
        ESP_LOGI(TAG, "Integrantes salieron de rango -> Banda detenida");
        if (music_stop_callback)
            music_stop_callback();
    }

    proximity_phase_t phase = compute_hysteresis_phase(best_rssi, last_phase);
    if (phase != last_phase)
    {
        last_phase = phase;
        if (proximity_callback)
            proximity_callback(phase);
    }

    ESP_LOGI(TAG, "Banda:%d/%d | RSSI_filtrado:%d | Fase:%d | Rol:%d | Tocando:%s",
             found_now, REQUIRED_ROBOTS_TO_PLAY, best_rssi, last_phase, my_role,
             song_playing ? "SI" : "NO");

    robot_network_send_beacon();
}

/* ============================================================================
 * API PÚBLICA DEL MÓDULO
 * ============================================================================ */

/**
 * @brief Inicializa NVS, Wi-Fi en modo estación (sin ahorro de energía y potencia ajustada) y ESP-NOW.
 */
void robot_network_init(void)
{
    // 1. Inicializar NVS de forma segura
    esp_err_t ret = nvs_flash_init();
    if (ret == ESP_ERR_NVS_NO_FREE_PAGES || ret == ESP_ERR_NVS_NEW_VERSION_FOUND)
    {
        ESP_ERROR_CHECK(nvs_flash_erase());
        ret = nvs_flash_init();
    }
    ESP_ERROR_CHECK(ret);

    // 2. Inicializar pila de red y bucle de eventos
    ESP_ERROR_CHECK(esp_netif_init());
    esp_err_t evt_err = esp_event_loop_create_default();
    if (evt_err != ESP_OK && evt_err != ESP_ERR_INVALID_STATE)
    {
        ESP_ERROR_CHECK(evt_err);
    }

    // 3. Configurar Wi-Fi para ESP32-C3 Super Mini
    wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_wifi_init(&cfg));
    ESP_ERROR_CHECK(esp_wifi_set_storage(WIFI_STORAGE_RAM));
    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_STA));
    ESP_ERROR_CHECK(esp_wifi_start());

    // Desactivar Modem-sleep para no perder broadcasts y limitar potencia a 11 dBm (44) para evitar saturación en antena cerámica
    ESP_ERROR_CHECK(esp_wifi_set_ps(WIFI_PS_NONE));
    ESP_ERROR_CHECK(esp_wifi_set_max_tx_power(44));
    ESP_ERROR_CHECK(esp_wifi_set_channel(WIFI_CHANNEL, WIFI_SECOND_CHAN_NONE));

    // Generar ID único aleatorio (1..254)
    my_id = (uint8_t)((esp_random() % 254) + 1);
    my_role = my_id % 4;

    // 4. Inicializar ESP-NOW y registrar callbacks
    ESP_ERROR_CHECK(esp_now_init());
    ESP_ERROR_CHECK(esp_now_register_recv_cb(on_recv));
    ESP_ERROR_CHECK(esp_now_register_send_cb(on_sent));

    // 5. Registrar peer de broadcast en el mismo canal fijo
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

/**
 * @brief Envía un paquete broadcast de presencia (type=0) o de latido sincronizado (type=2).
 */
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
        .timing_ms = elapsed,
        .song_index = current_song};
    esp_now_send(broadcast_mac, (uint8_t *)&pkt, sizeof(pkt));
}

/**
 * @brief Activa o desactiva el modo encuentro / búsqueda de banda.
 */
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
        song_playing = false;
        xTimerStop(beacon_timer, 0);
        xTimerStop(music_sync_timer, 0);
    }
}

bool robot_network_is_enabled(void) { return is_enabled; }
int8_t robot_network_get_best_rssi(void) { return best_rssi; }
void robot_network_set_proximity_cb(void (*cb)(proximity_phase_t)) { proximity_callback = cb; }
void robot_network_set_music_start_cb(void (*cb)(uint8_t song_index, uint8_t assigned_role)) { music_start_callback = cb; }
void robot_network_set_music_stop_cb(void (*cb)(void)) { music_stop_callback = cb; }

/**
 * @brief Notifica a la red que la canción terminó de reproducirse naturalmente,
 * permitiendo que la banda pueda volver a iniciar si siguen reunidos.
 */
void robot_network_notify_song_finished(void)
{
    song_playing = false;
}

/**
 * @brief Envía la orden broadcast para que todos los robots arranquen la canción tras delay_ms.
 */
void robot_network_send_start_music(uint8_t song_index, uint32_t delay_ms)
{
    band_packet_t pkt = {
        .type = 1,
        .sender_id = my_id,
        .role = my_role,
        .timing_ms = delay_ms,
        .song_index = song_index};
    esp_now_send(broadcast_mac, (uint8_t *)&pkt, sizeof(pkt));
}
