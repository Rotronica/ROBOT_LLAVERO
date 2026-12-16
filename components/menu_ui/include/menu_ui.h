#pragma once
#include <stdbool.h>
#include "lvgl.h"

/**
 * @file menu_ui.h
 * @brief Pantalla de menú tipo carrusel con iconos y navegación.
 */

#define MENU_ITEM_COUNT 6

typedef enum
{
    MENU_ITEM_IGNACIO = 0, /* Modo Ojos (mascota) */
    MENU_ITEM_MUSIC,       /* Reproductor de música */
    MENU_ITEM_GAMES,       /* Juegos */
    MENU_ITEM_FOCUS,       /* Modo estudio / enfoque */
    MENU_ITEM_SETTINGS,    // <-- Nueva opción
    MENU_ITEM_INFO,        /* Información del sistema */
} menu_item_t;

void menu_ui_create(void);
void menu_ui_show(void);
void menu_ui_highlight(int index);
int menu_ui_get_selected(void);