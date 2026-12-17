#pragma once
#include <stdbool.h>
#include <stdint.h>

/**
 * @file robot_network.h
 * @brief Comunicación ESP-NOW para el Modo Encuentro.
 *
 * Emite beacons periódicos y mide el RSSI de otros robots cercanos.
 * Notifica al sistema mediante un callback cuando cambia la fase de proximidad.
 */

typedef enum
{
    PROXIMITY_PHASE_SOLO = 0, // Nadie cerca (RSSI < -85 dBm)
    PROXIMITY_PHASE_FAR,      // Alguien lejos (-85 a -75)
    PROXIMITY_PHASE_MEDIUM,   // Alguien a media distancia (-75 a -65)
    PROXIMITY_PHASE_NEAR,     // Alguien cerca (-65 a -55)
    PROXIMITY_PHASE_FOUND     // ¡Encontrado! (> -55)
} proximity_phase_t;

/** Inicializa Wi-Fi y ESP-NOW. */
void robot_network_init(void);

/** Activa o desactiva el envío de beacons y la escucha. */
void robot_network_set_enabled(bool enabled);

/** Devuelve true si está activo. */
bool robot_network_is_enabled(void);

/** Devuelve el último RSSI detectado (-100 si no hay nadie). */
int8_t robot_network_get_best_rssi(void);

/** Registra un callback que se ejecuta cuando cambia la fase de proximidad. */
void robot_network_set_proximity_cb(void (*cb)(proximity_phase_t phase));

/** Envía una orden de inicio de música sincronizada (para fases futuras). */
void robot_network_send_start_music(uint8_t song_index, uint32_t delay_ms);