/**
 * @file sound_engine.h
 * @brief Motor de reproducción de melodías para buzzer pasivo mediante PWM (LEDC) y FreeRTOS.
 *
 * Ejecuta secuencias de notas `{frecuencia_Hz, duracion_ms}` en una tarea independiente
 * sin bloquear el bucle principal ni las comunicaciones ESP-NOW.
 */

#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/**
 * @brief Estructura que representa una nota musical o silencio.
 */
typedef struct
{
    uint32_t freq;     /**< Frecuencia en Hertz (0 = silencio / pausa) */
    uint32_t duration; /**< Duración de la nota en milisegundos */
} sound_note_t;

/**
 * @brief Configura el temporizador y canal PWM (LEDC) asociado al pin del buzzer.
 * @note Llamar una sola vez al iniciar el sistema.
 */
void sound_engine_init(void);

/**
 * @brief Inicia la reproducción asíncrona de un arreglo de notas desde el inicio.
 * @param notes Puntero al arreglo constante de notas.
 * @param count Cantidad total de elementos en el arreglo `notes`.
 * @note Si ya hay una melodía sonando, la detiene antes de iniciar la nueva.
 */
void sound_engine_play(const sound_note_t *notes, size_t count);

/** @brief Reproduce una copia y opcionalmente notifica al coordinador de banda al terminar. */
void sound_engine_play_managed(const sound_note_t *notes, size_t count, bool notify_network);

/**
 * @brief Detiene inmediatamente cualquier reproducción en curso y silencia el buzzer.
 */
void sound_engine_stop(void);

/**
 * @brief Consulta si el motor de sonido está reproduciendo una secuencia actualmente.
 * @return true si hay una tarea de sonido activa; false en caso contrario.
 */
bool sound_engine_is_playing(void);
