#pragma once
#include <stdbool.h>

/**
 * @file robot_settings_nvs.h
 * @brief Persistencia de configuraciones en NVS (Non-Volatile Storage).
 *
 * Guarda y carga las opciones de la pantalla de configuración:
 *  - Modo Banda
 *  - Mascota
 *  - Pomodoro
 *  - Sonido
 */

typedef enum
{
    SETTINGS_KEY_ENCOUNTER = 0,
    SETTINGS_KEY_PET,
    SETTINGS_KEY_POMODORO,
    SETTINGS_KEY_SOUND,
    SETTINGS_KEY_COUNT
} settings_key_t;

/** Inicializa NVS y carga los valores guardados (o defaults). */
void robot_settings_nvs_init(void);

/** Devuelve el valor de una opción (true = ON, false = OFF). */
bool robot_settings_nvs_get(settings_key_t key);

/** Guarda el valor de una opción en NVS. */
void robot_settings_nvs_set(settings_key_t key, bool value);