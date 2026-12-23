/**
 * @file robot_network.h
 * @brief Interfaz pública de comunicación inalámbrica ESP-NOW para el Modo Encuentro
 *        y Banda Sincronizada de Carnaval.
 *
 * RESPONSABILIDADES DEL MÓDULO:
 * - Descubrimiento automático de hasta 4 robots mediante tramas broadcast cada 350 ms.
 * - Cálculo de distancia relativa (RSSI) con histéresis para evitar cambios bruscos.
 * - Elección dinámica de Líder (menor ID activo) y reparto automático de instrumentos.
 * - Sincronización de arranque, repetición continua, parada por alejamiento y espera
 *   de vuelta para compañeros que regresan del menú a mitad de canción.
 */

#pragma once

#include <stdbool.h>
#include <stdint.h>

/**
 * @brief Fases de proximidad según la intensidad de señal (RSSI) del compañero más cercano.
 */
typedef enum
{
    PROXIMITY_PHASE_SOLO = 0, /**< Sin compañeros en rango (< -86 dBm) */
    PROXIMITY_PHASE_FAR,      /**< Compañero detectado lejos (-86 a -76 dBm) */
    PROXIMITY_PHASE_MEDIUM,   /**< Compañero a distancia media (-76 a -66 dBm) */
    PROXIMITY_PHASE_NEAR,     /**< Compañero muy cerca (-66 a -55 dBm) */
    PROXIMITY_PHASE_FOUND     /**< ¡En posición de banda! (>= -55 dBm) */
} proximity_phase_t;

/**
 * @brief Inicializa el stack Wi-Fi en modo STA, el protocolo ESP-NOW, el ID aleatorio
 *        del robot y los temporizadores de beacons y sincronización musical.
 * @note Llamar una sola vez durante el arranque del sistema.
 */
void robot_network_init(void);

/**
 * @brief Activa o desactiva la emisión de beacons y la participación en encuentros.
 * @param enabled `true` para iniciar búsqueda/encuentro; `false` para detener red y música.
 */
void robot_network_set_enabled(bool enabled);

/**
 * @brief Consulta si el módulo de red ESP-NOW está activo.
 * @return `true` si el Modo Encuentro está habilitado; `false` en caso contrario.
 */
bool robot_network_is_enabled(void);

/**
 * @brief Obtiene la intensidad de señal suavizada (RSSI) del compañero más cercano.
 * @return Valor en dBm (ej. `-45` muy cerca, `-100` si no hay ningún robot activo).
 */
int8_t robot_network_get_best_rssi(void);

/**
 * @brief Registra el callback que notifica cambios en la fase de proximidad.
 * @param cb Función receptora que recibe la nueva `proximity_phase_t`.
 */
void robot_network_set_proximity_cb(void (*cb)(proximity_phase_t phase));

/**
 * @brief Registra el callback que dispara la reproducción musical sincronizada.
 * @param cb Función receptora con el índice de canción (`song_index`) y el rol
 *           dinámico asignado (`0=Trompeta`, `1=Barítono`, `2=Trombón`, `3=Saxo`).
 */
void robot_network_set_music_start_cb(void (*cb)(uint8_t song_index, uint8_t assigned_role));

/**
 * @brief Registra el callback que detiene la reproducción musical al separarse o pausarse.
 * @param cb Función receptora sin parámetros.
 */
void robot_network_set_music_stop_cb(void (*cb)(void));

/**
 * @brief Envía por broadcast la orden de inicio sincronizado de canción con retardo.
 * @param song_index Índice de la melodía a reproducir.
 * @param delay_ms Tiempo de espera en milisegundos antes de iniciar todos al unísono.
 */
void robot_network_send_start_music(uint8_t song_index, uint32_t delay_ms);

/**
 * @brief Notifica a la red que la pista actual concluyó naturalmente en `sound_engine`
 *        (o se detuvo localmente al abrir el menú) para habilitar la siguiente vuelta.
 */
void robot_network_notify_song_finished(void);
