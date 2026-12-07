#pragma once
#include <stdbool.h>
#include "lvgl.h"

/**
 * @file menu_ui.h
 * @brief Pantalla de menú navegable con un solo pulsador.
 *
 * RESPONSABILIDAD:
 *   - Crear la pantalla y sus botones.
 *   - Mantener el índice resaltado y repintarlo.
 *   - Exponer el índice actual al módulo de FSM.
 *
 * NO ejecuta acciones de negocio (eso es trabajo de app_fsm).
 */

#define MENU_ITEM_COUNT 4

typedef enum
{
    MENU_ITEM_EYES = 0, /* Volver a la pantalla de ojos */
    MENU_ITEM_ANIM3D,
    MENU_ITEM_BRIGHTNESS,
    MENU_ITEM_INFO,
} menu_item_t;

/** Crea la pantalla de menú. Llamar UNA vez tras display_init(). */
void menu_ui_create(void);

/** Carga la pantalla de menú como pantalla activa. */
void menu_ui_show(void);

/**
 * Mueve el resaltado al índice indicado.
 * @param index 0..MENU_ITEM_COUNT-1. Fuera de rango se ignora.
 */
void menu_ui_highlight(int index);

/** @return Índice actualmente resaltado. */
int menu_ui_get_selected(void);