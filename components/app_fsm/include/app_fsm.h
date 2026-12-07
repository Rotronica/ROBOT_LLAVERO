#pragma once

/**
 * @file app_fsm.h
 * @brief Máquina de estados de la aplicación.
 *
 * Es el ÚNICO módulo que decide qué pantalla se muestra y qué
 * acción se ejecuta al confirmar una opción del menú.
 *
 * Reglas de interacción:
 *   - Pulsación corta: navegar (solo tiene efecto dentro del menú).
 *   - Pulsación larga: entrar al menú desde los ojos, o confirmar
 *     la opción resaltada si ya estamos en el menú.
 */

typedef enum
{
    APP_STATE_EYES = 0, /* Pantalla de ojos del robot */
    APP_STATE_MENU,     /* Menú de opciones */
    APP_STATE_3D
} app_state_t;

/** Crea ambas pantallas y muestra la inicial (ojos). Llamar tras display_init(). */
void app_fsm_init(void);

/** Debe llamarse desde el callback de pulsación corta del botón. */
void app_fsm_on_short_press(void);

/** Debe llamarse desde el callback de pulsación larga del botón. */
void app_fsm_on_long_press(void);