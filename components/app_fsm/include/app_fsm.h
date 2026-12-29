/**
 * @file app_fsm.h
 * @brief Máquina de estados finitos (FSM) de la aplicación.
 *
 * Coordina la navegación entre las pantallas del robot (Ojos, Menú, Música,
 * Portal Web y Configuración) y enruta los eventos de pulsación corta/larga.
 */

#pragma once

#include <stdbool.h>

/** @brief Estados principales de navegación de la interfaz. */
typedef enum
{
    APP_STATE_IGNACIO = 0, /**< Pantalla principal: ojos expresivos del robot */
    APP_STATE_MENU,        /**< Menú carrusel de opciones */
    APP_STATE_MUSIC,       /**< Reproductor individual de música del Carnaval */
    APP_STATE_PORTAL,      /**< Portal Web / Punto de Acceso Wi-Fi para ajustes avanzados */
    APP_STATE_SETTINGS,    /**< Pantalla de configuración rápida (interruptores ON/OFF) */
    APP_STATE_INFO         /**< Créditos e información del dispositivo */
} app_state_t;

/** @brief Inicializa la FSM, crea todas las pantallas LVGL y muestra el splash inicial. */
void app_fsm_init(void);

/** @brief Procesa una pulsación corta del sensor capacitivo según el estado activo. */
void app_fsm_on_short_press(void);

/** @brief Procesa una pulsación larga del sensor capacitivo (entrar/confirmar/salir). */
void app_fsm_on_long_press(void);

/** @brief Procesa un doble toque rápido del sensor capacitivo (vista rápida del reloj). */
void app_fsm_on_double_press(void);

/** @brief Fuerza el retorno inmediato a la pantalla de ojos (usado al despertar de Light Sleep). */
void app_fsm_force_eyes_state(void);
