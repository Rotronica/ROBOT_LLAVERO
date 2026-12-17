#pragma once
#include <stdbool.h>
#include "lvgl.h"

/**
 * @file eyes_ui.h
 * @brief Módulo de la pantalla de ojos del robot.
 *
 * Este módulo dibuja dos "ojos" usando Canvas de LVGL. A diferencia de usar
 * simples rectángulos, el Canvas nos permite dibujar formas complejas (arcos,
 * líneas inclinadas, corazones) para representar distintos estados de ánimo.
 *
 * MANTENIMIENTO:
 * Si deseas añadir un nuevo estado de ánimo:
 *   1. Añade el valor al enum antes de EYES_STATE_COUNT.
 *   2. Ve a eyes_ui.c y añade el case correspondiente en redraw_eyes().
 *   3. Añade su animación en start_state_anims().
 */

typedef enum
{
    EYES_STATE_NEUTRAL = 0, // Ojos normales. Animación: parpadeo y mirada.
    EYES_STATE_HAPPY,       // Ojos felices. Animación: saltitos de alegría.
    EYES_STATE_SAD,         // Ojos tristes. Animación: mirada al suelo.
    EYES_STATE_ANGRY,       // Ojos enfadados. Animación: temblor.
    EYES_STATE_LOVE,        // Ojos de corazón. Animación: latido.
    EYES_STATE_DIZZY,       // Ojos mareados. Animación: rotación.
    EYES_STATE_SLEEP,       // Ojos cerrados. Animación: respiración.
    EYES_STATE_CURIOUS,
    EYES_STATE_COUNT // Centinela. No usar como estado real.
} eyes_state_t;

/**
 * Crea la pantalla de los ojos.
 * NOTA: Llamar UNA sola vez después de display_init().
 */
void eyes_ui_create(void);

/** Carga la pantalla de los ojos en el display. */
void eyes_ui_show(void);

/**
 * Cambia el estado de ánimo de los ojos.
 * @param state Estado destino. Valores inválidos o el mismo estado actual se ignoran.
 */
void eyes_ui_set_state(eyes_state_t state);

/** @return El estado actual de los ojos. */
eyes_state_t eyes_ui_get_state(void);