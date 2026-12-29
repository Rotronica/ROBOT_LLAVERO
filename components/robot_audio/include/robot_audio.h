/**
 * @file robot_audio.h
 * @brief Interfaz pública del subsistema de audio, voz expresiva estilo R2-D2 / M-O
 *        y repertorio musical del robot Ignacio.
 *
 * ARQUITECTURA MODULAR:
 * - `robot_audio.h / .c`: API pública, control de volumen/habilitación y sintetizador vocal.
 * - `audio_effects.h`: Partituras (`sound_note_t[]`) de todos los efectos emocionales y alarmas.
 * - `melody_diablada.h` & `banda_carnaval.h`: Partituras musicales folklóricas (intactas).
 */

#pragma once

#include <stdbool.h>
#include <stdint.h>

/**
 * @brief Catálogo completo de efectos sonoros disponibles para expresiones y eventos.
 */
typedef enum
{
    EFFECT_STARTUP = 0,  /**< Melodía andina épica al encender el robot */
    EFFECT_CLICK,        /**< Clic seco breve para navegación en menú */
    EFFECT_OK,           /**< Doble tono ascendente de confirmación */
    EFFECT_CRY,          /**< Sollozo descendente con vibrato triste */
    EFFECT_SLEEP,        /**< Inhalación suave + ronquido grave vibrante */
    EFFECT_HAPPY_1,      /**< Caricia 1: pregunta tierna + saltito juguetón */
    EFFECT_HAPPY_2,      /**< Caricia 2: ronroneo cálido + gemido relajado */
    EFFECT_HAPPY_3,      /**< Caricia 3: parloteo agudo de cosquillas */
    EFFECT_LOVE,         /**< Éxtasis afectivo: ronroneo + suspiro con latido */
    EFFECT_NEUTRAL,      /**< Gorjeo sutil en estado de reposo */
    EFFECT_DIZZY,        /**< Espiral ascendente/descendente de mareo */
    EFFECT_WAKEUP,       /**< Bostezo ascendente + doble pitido de activación */
    EFFECT_ANGRY,        /**< Gruñido grave áspero ("¡Grrr-hmph!") para protestas nocturnas */
    EFFECT_CURIOUS,      /**< Doble tono interrogativo estilo M-O ("¿Bip-weee?") */
    EFFECT_WHISTLE,      /**< Silbido melódico alegre con vibrato en reposo */
    EFFECT_STUDY_ALARM,  /**< Fanfarria brillante al completar un bloque Pomodoro */
    EFFECT_EYE20_CHIME   /**< Campanilla cristalina suave para pausa visual cada 20 min */
} audio_effect_t;

/**
 * @brief Inicializa el motor PWM de audio y aplica el estado ON/OFF guardado en NVS.
 */
void robot_audio_init(void);

/**
 * @brief Reproduce un efecto predefinido del catálogo `audio_effect_t` (no bloqueante).
 * @param effect Identificador del efecto a reproducir.
 */
void robot_audio_play_effect(audio_effect_t effect);

/**
 * @brief Sintetiza prosodia vocal dinámica estilo R2-D2 / M-O (WALL-E) modulada
 *        por el texto y el nivel evolutivo (`1..4`), evitando patrones repetitivos.
 * @param text Texto que acompaña la voz (o `NULL` en Nivel 1 para balbuceo puro).
 * @param level Nivel de vínculo actual (`1..4`).
 */
void robot_audio_speak_r2d2(const char *text, uint8_t level);

/**
 * @brief Reproduce una canción folklórica en solitario (no bloqueante).
 * @param index Índice de canción (`0` = Diablada, `1` = Viva mi San José).
 */
void robot_audio_play_diablada(int index);

/**
 * @brief Reproduce una parte instrumental sincronizada en Modo Banda ESP-NOW.
 * @param song_index Índice de canción compartida.
 * @param role Rol instrumental asignado (`0`..`3`).
 */
void robot_audio_play_band(int song_index, uint8_t role);

/**
 * @brief Detiene inmediatamente cualquier reproducción en curso.
 */
void robot_audio_stop(void);

/**
 * @brief Activa o silencia globalmente el audio del robot.
 * @param enabled `true` para habilitar sonido; `false` para silenciar.
 */
void robot_audio_set_enabled(bool enabled);

/**
 * @brief Consulta si el audio global está habilitado.
 * @return `true` si está activo; `false` si está silenciado.
 */
bool robot_audio_is_enabled(void);
