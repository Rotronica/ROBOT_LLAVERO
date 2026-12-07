#pragma once
#include <stdbool.h>
#include "lvgl.h"

/**
 * @file option_3d.h
 * @brief Pantalla de animación 3D (Wireframe del Diablillo de Oruro).
 *
 * Muestra un modelo 3D simplificado (cuerpo, máscara y cuernos) girando
 * continuamente sobre sus ejes X e Y. El modelo se dibuja con líneas.
 */

/** Crea la pantalla y sus objetos gráficos. Llamar una vez tras display_init(). */
void option_3d_create(void);

/** Carga la pantalla 3D como pantalla activa. */
void option_3d_show(void);

/**
 * (Opcional) Pausa o reanuda la animación para ahorrar CPU
 * cuando no se está viendo esta pantalla.
 */
void option_3d_set_active(bool active);