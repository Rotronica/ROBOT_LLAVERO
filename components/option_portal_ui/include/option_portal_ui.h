/**
 * @file option_portal_ui.h
 * @brief Interfaz pública de la pantalla del Portal Web / Punto de Acceso Wi-Fi.
 *
 * Muestra los datos de conexión del robot (`SSID`, `IP: 192.168.4.1` y estado del servidor)
 * en la pantalla OLED bicolor, dejando espacio reservado para el código QR.
 */

#pragma once

#include <stdbool.h>

/** @brief Crea la pantalla LVGL del Portal Web (llamar una sola vez en `app_fsm_init`). */
void option_portal_ui_create(void);

/** @brief Carga la pantalla del Portal Web en el display OLED. */
void option_portal_ui_show(void);

/**
 * @brief Actualiza la línea de estado inferior (ej. "Esperando conexion..." o "Cliente conectado").
 * @param status_text Texto corto de estado (máx. ~20 caracteres).
 */
void option_portal_ui_set_status(const char *status_text);
