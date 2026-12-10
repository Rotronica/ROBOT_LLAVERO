#pragma once
#include <stdbool.h>

/**
 * @file app_fsm.h
 * @brief Máquina de estados de la aplicación.
 *
 * Es el ÚNICO módulo que decide qué pantalla se muestra y qué
 * acción se ejecuta al confirmar una opción del menú.
 *
 * NOTA: La lógica de vida (Tamagotchi) y el sueño (Light Sleep)
 * están delegadas en los módulos robot_life y robot_sleep.
 */

typedef enum
{
    APP_STATE_EYES = 0, /* Pantalla de ojos del robot */
    APP_STATE_MENU,     /* Menú de opciones */
    APP_STATE_3D        /* Animación 3D */
} app_state_t;

void app_fsm_init(void);
void app_fsm_on_short_press(void);
void app_fsm_on_long_press(void);
void app_fsm_force_eyes_state(void);
