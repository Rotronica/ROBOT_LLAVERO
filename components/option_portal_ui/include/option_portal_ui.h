/**
 * @file option_portal_ui.h
 * @brief Interfaz pública de la pantalla del Portal Web con Código QR Wi-Fi en OLED (128x64).
 *
 * DISTRIBUCIÓN VISUAL:
 * - Franja amarilla (`y = 0..15`): Ícono Wi-Fi y título `"PORTAL WEB"`.
 * - Zona azul izquierda (`46x46 px`): Código QR estándar `WIFI:T:nopass;S:<SSID>;;`
 *   para conexión directa con la cámara del celular sin teclear nada.
 * - Zona azul derecha (`x = 52..126`): Nombre único de red (`IGNACIO-XXXX`), IP `192.168.4.1`
 *   y estado en vivo de conexión.
 */

#pragma once

#include <stdbool.h>

/** @brief Crea la pantalla LVGL del Portal Web y el objeto QR (llamar en `app_fsm_init`). */
void option_portal_ui_create(void);

/** @brief Carga la pantalla del Portal Web en el display OLED. */
void option_portal_ui_show(void);

/**
 * @brief Actualiza el SSID único del robot en pantalla y regenera el Código QR Wi-Fi.
 * @param ssid_text Nombre exacto de la red abierta (ej. `"IGNACIO-A4F2"`).
 */
void option_portal_ui_set_ssid(const char *ssid_text);

/**
 * @brief Actualiza el texto de estado en la esquina inferior derecha.
 * @param status_text Mensaje corto (ej. `"Escanea QR"`, `"Conectado!"`, `"Guardado!"`).
 */
void option_portal_ui_set_status(const char *status_text);
