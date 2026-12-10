#pragma once
#include <stdbool.h>

/**
 * @file display.h
 * @brief Capa de abstracción del hardware de pantalla (I2C + SSD1306 + LVGL).
 *
 * Este módulo NO conoce nada de "ojos" ni "menú". Solo inicializa el bus,
 * el panel y el puerto LVGL, y expone el lock/unlock para que los módulos
 * de UI puedan tocar objetos LVGL de forma segura.
 *
 * REGLA DE ORO: cualquier llamada a lv_* desde otro módulo debe ir
 * envuelta entre display_lock() y display_unlock().
 */

/** Inicializa I2C, panel SSD1306 y el puerto LVGL. Llamar UNA sola vez al arrancar. */
void display_init(void);

/**
 * Adquiere el mutex de LVGL.
 * @return true si se adquirió, false si se agotó el timeout.
 * @note Siempre emparejar con display_unlock().
 */
bool display_lock(void);

/** Libera el mutex de LVGL. */
void display_unlock(void);

/**
 * @brief Apaga la pantalla OLED para ahorrar energía (comando al SSD1306).
 * La pantalla deja de mostrar imagen pero el panel sigue alimentado.
 * Usar antes de entrar en Light Sleep.
 */
void display_sleep(void);

/**
 * @brief Enciende la pantalla OLED tras un display_sleep().
 * Usar justo después de despertar del Light Sleep.
 */
void display_wake(void);