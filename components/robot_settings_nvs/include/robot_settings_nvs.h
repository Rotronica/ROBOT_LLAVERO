/**
 * @file robot_settings_nvs.h
 * @brief Persistencia de configuraciones rápidas en NVS (Non-Volatile Storage).
 *
 * Almacena el estado ON/OFF de los interruptores del menú Configuración:
 * - Modo Encuentro (ESP-NOW)
 * - Modo Reloj (vista rápida de hora mediante doble toque)
 * - Modo Pomodoro (temporizador de enfoque)
 * - Sonido (habilitación global del buzzer)
 */

#pragma once

#include <stdbool.h>

/** @brief Claves ordenadas de las opciones persistentes en NVS. */
typedef enum
{
    SETTINGS_KEY_ENCOUNTER = 0, /**< Búsqueda y sincronización de banda ESP-NOW */
    SETTINGS_KEY_TIME,          /**< Acceso rápido al reloj digital con doble toque */
    SETTINGS_KEY_POMODORO,      /**< Temporizador de estudio/trabajo */
    SETTINGS_KEY_SOUND,         /**< Audio del buzzer activo/silenciado */
    SETTINGS_KEY_COUNT
} settings_key_t;

/** @brief Inicializa NVS y carga los valores guardados (o valores por defecto). */
void robot_settings_nvs_init(void);

/**
 * @brief Consulta el estado booleano guardado de una opción.
 * @param key Clave de configuración (`settings_key_t`).
 * @return `true` si está activada; `false` en caso contrario.
 */
bool robot_settings_nvs_get(settings_key_t key);

/**
 * @brief Guarda en NVS el nuevo estado de una opción.
 * @param key Clave de configuración (`settings_key_t`).
 * @param value Nuevo valor (`true` = ON, `false` = OFF).
 */
void robot_settings_nvs_set(settings_key_t key, bool value);
