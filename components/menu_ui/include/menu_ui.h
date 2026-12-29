/**
 * @file menu_ui.h
 * @brief Interfaz pública de la pantalla de menú principal tipo carrusel.
 *
 * Muestra los 6 módulos principales del robot en la pantalla OLED bicolor:
 * - Franja amarilla superior (`y = 0..15`): Nombre de la opción seleccionada.
 * - Área azul inferior (`y = 16..63`): Carrusel horizontal de íconos LVGL.
 */

#pragma once

#include <stdbool.h>
#include "lvgl.h"

/** @brief Cantidad total de opciones disponibles en el menú carrusel. */
#define MENU_ITEM_COUNT 6

/**
 * @brief Índices ordenados de las opciones del menú principal.
 * @note El orden de este enum debe coincidir exactamente con `items_text[]` e `items_icon[]`.
 */
typedef enum
{
    MENU_ITEM_IGNACIO = 0, /**< Pantalla principal: ojos expresivos y modo compañero */
    MENU_ITEM_MUSIC,       /**< Reproductor individual de melodías del Carnaval */
    MENU_ITEM_GAMES,       /**< Minijuegos interactivos (pendiente de implementación) */
    MENU_ITEM_PORTAL,      /**< Portal Web / Punto de Acceso Wi-Fi para ajustes avanzados */
    MENU_ITEM_SETTINGS,    /**< Ajustes rápidos mediante interruptores (Modo Encuentro, Sonido, etc.) */
    MENU_ITEM_INFO         /**< Ficha de información del sistema y créditos */
} menu_item_t;

/** @brief Construye la pantalla LVGL del menú carrusel y sus contenedores de íconos. */
void menu_ui_create(void);

/** @brief Carga el menú carrusel en la pantalla OLED activa. */
void menu_ui_show(void);

/** @brief Establece el nombre ASCII del robot mostrado en la opción principal. */
void menu_ui_set_robot_name(const char *name);

/** @brief Muestra la ficha de desarrollador/créditos en una pantalla LVGL ASCII. */
void menu_ui_show_info(void);

/**
 * @brief Resalta y centra el ícono correspondiente al índice indicado.
 * @param index Índice de la opción (`0` a `MENU_ITEM_COUNT - 1`).
 */
void menu_ui_highlight(int index);

/**
 * @brief Obtiene el índice de la opción actualmente seleccionada en el carrusel.
 * @return Índice activo (`0` a `MENU_ITEM_COUNT - 1`).
 */
int menu_ui_get_selected(void);
