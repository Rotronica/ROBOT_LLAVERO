#pragma once
#include <stdbool.h>
#include "lvgl.h"

/**
 * @file eyes_ui.h
 * @brief Módulo de la pantalla de ojos del robot.
 *
 * Incluye los estados emocionales del modo mascota (Tamagotchi) y los
 * estados visuales del Modo Encuentro / Banda de Carnaval (definidos en eyes_encounter_anims.h).
 */

typedef enum
{
    EYES_STATE_NEUTRAL = 0, // Ojos normales. Animación: parpadeo y mirada.
    EYES_STATE_HAPPY,       // Ojos felices. Animación: saltitos de alegría.
    EYES_STATE_SAD,         // Ojos tristes. Animación: mirada al suelo.
    EYES_STATE_ANGRY,       // Ojos enfadados. Animación: temblor.
    EYES_STATE_LOVE,        // Ojos de corazón (exclusivo modo Tamagotchi).
    EYES_STATE_DIZZY,       // Ojos mareados. Animación: rotación.
    EYES_STATE_SLEEP,       // Ojos cerrados. Animación: respiración.
    EYES_STATE_CURIOUS,     // Ojos curiosos.
    EYES_STATE_RADAR,       // Encuentro FAR: visor escaneando señal.
    EYES_STATE_ALERT,       // Encuentro MEDIUM: ojos grandes de sorpresa.
    EYES_STATE_EXCITED,     // Encuentro NEAR: sonrisa vibrante de emoción.
    EYES_STATE_PARTY,       // Encuentro FOUND / Banda: estrellas bailando al compás 6/8.
    EYES_STATE_COUNT        // Centinela. No usar como estado real.
} eyes_state_t;

void eyes_ui_create(void);
void eyes_ui_show(void);
void eyes_ui_set_state(eyes_state_t state);
eyes_state_t eyes_ui_get_state(void);
