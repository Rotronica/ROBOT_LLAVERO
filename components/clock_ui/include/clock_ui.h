/**
 * @file clock_ui.h
 * @brief Interfaz pública de la pantalla de Reloj Digital de Ignacio (128x64 bicolor).
 *
 * DISTRIBUCIÓN VISUAL:
 * - Franja amarilla (`y = 0..15`): Fecha (`DD/MM/YYYY`) e indicador `NTP` / `SIN SYNC`.
 * - Zona azul (`y = 16..63`): Hora local `HH:MM:SS` con refresco automático cada segundo.
 */

#pragma once

/** @brief Crea la pantalla LVGL del reloj digital (llamar una sola vez en `app_fsm_init`). */
void clock_ui_create(void);

/** @brief Muestra el reloj digital y activa su temporizador de refresco cada 1 segundo. */
void clock_ui_show(void);

/** @brief Pausa el temporizador de refresco al salir de la pantalla del reloj. */
void clock_ui_hide(void);
