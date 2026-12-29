#pragma once
#include "lvgl.h"

/** Crea la pantalla de bienvenida. */
void splash_ui_create(void);

/** Muestra la pantalla de bienvenida. */
void splash_ui_show(void);

/** @brief Actualiza el nombre ASCII mostrado en la franja superior del splash. */
void splash_ui_set_robot_name(const char *name);