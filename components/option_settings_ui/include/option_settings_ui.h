#pragma once
#include <stdbool.h>
#include <stdint.h>

/**
 * @file option_settings_ui.h
 * @brief Pantalla de configuración con opciones activables (checkboxes).
 *
 * Opciones disponibles (se pueden ampliar fácilmente):
 *  - Modo Banda (buscar compañeros ESP-NOW)
 *  - Modo Mascota (Tamagotchi activo)
 *  - Modo Pomodoro (temporizador de concentración)
 *  - Sonido (activar/desactivar buzzer)
 */

typedef enum
{
    SETTING_ENCOUNTER_MODE = 0, // Buscar otros robots
    SETTING_PET_MODE,           // Modo mascota activo
    SETTING_POMODORO,           // Modo pomodoro
    SETTING_SOUND,              // Sonido activado
    SETTING_BACK,
    SETTING_COUNT
} setting_item_t;

/** Crea la pantalla de configuración. Llamar una vez tras display_init(). */
void settings_ui_create(void);

/** Muestra la pantalla de configuración. */
void settings_ui_show(void);

/** Mueve el cursor al siguiente elemento (navegación). */
void settings_ui_next(void);

/** Alterna el valor de la opción seleccionada. */
void settings_ui_toggle(void);

/** Devuelve el índice seleccionado actualmente. */
int settings_ui_get_selected(void);

/** Devuelve true si una opción está activada. */
bool settings_ui_get_value(setting_item_t item);

/** Fuerza el valor de una opción (útil al cargar de NVS). */
void settings_ui_set_value(setting_item_t item, bool value);