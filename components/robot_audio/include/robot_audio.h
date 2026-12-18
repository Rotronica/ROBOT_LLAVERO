#pragma once
#include <stdbool.h>
#include <stdint.h>

/**
 * @file robot_audio.h
 * @brief Catálogo de sonidos del robot (efectos y canciones).
 *
 * Este es el ÚNICO módulo que el resto del sistema debe llamar para
 * hacer sonar el buzzer. Internamente utiliza sound_engine para
 * reproducir las notas.
 */

typedef enum
{
    EFFECT_STARTUP, // Sonido de inicio
    EFFECT_CLICK,   // Navegación por menú
    EFFECT_OK,      // Confirmación
    EFFECT_CRY,     // Lloriqueo (triste)
    EFFECT_SLEEP,   // Ronquido / Zzz
    EFFECT_HAPPY_1, // <-- Nueva caricia 1 (suave)
    EFFECT_HAPPY_2, // <-- Nueva caricia 2 (más alegre)
    EFFECT_HAPPY_3, // <-- Nueva caricia 3 (muy feliz)
    EFFECT_LOVE,    // Amor (muchas caricias)
    EFFECT_NEUTRAL, // Neutral (al volver a la normalidad)
    EFFECT_DIZZY,   // Mareado
    EFFECT_WAKEUP,  // Al despertar
} audio_effect_t;

/** Inicializa el motor de sonido y prepara el catálogo. */
void robot_audio_init(void);

/** Reproduce un efecto corto (no bloqueante). */
void robot_audio_play_effect(audio_effect_t effect);

/** Reproduce una canción de la Diablada (no bloqueante). */
void robot_audio_play_diablada(int index);

/** Detiene cualquier sonido en curso. */
void robot_audio_stop(void);

/** Activa o desactiva el audio globalmente. */
void robot_audio_set_enabled(bool enabled);

/** Devuelve true si el audio está activado. */
bool robot_audio_is_enabled(void);

void robot_audio_play_band(int song_index, uint8_t role);