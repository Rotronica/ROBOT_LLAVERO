/**
 * @file robot_life.h
 * @brief Interfaz pública de la máquina de comportamiento emocional y social del robot.
 *
 * Coordina dos modos de operación principales:
 * - **Modo Mascota (Tamagotchi):** Gestiona las reacciones a caricias táctiles,
 *   transiciones por inactividad (Neutral -> Triste -> Dormido) y el ciclo de Deep Sleep.
 * - **Modo Encuentro / Banda:** Escucha los eventos de proximidad y sincronización ESP-NOW
 *   para actualizar las expresiones faciales y controlar la reproducción musical en grupo.
 */

#pragma once

#include <stdbool.h>
#include "eyes_ui.h"

/**
 * @brief Inicializa la máquina de vida, crea los temporizadores de FreeRTOS
 *        y registra los callbacks de red para proximidad y música sincronizada.
 *
 * @note Debe llamarse una sola vez durante el arranque del sistema, después de
 *       inicializar `eyes_ui`, `robot_audio` y `robot_network`.
 */
void robot_life_init(void);

/**
 * @brief Procesa una pulsación o caricia detectada por el sensor táctil capacitivo.
 *
 * Comportamiento según el contexto actual:
 * - Si está dormido, pausado o en debounce: ignora la entrada.
 * - Si está tocando en banda: ignora la entrada para no interrumpir la melodía.
 * - Si está en rango de encuentro (sin tocar aún): muestra ojos de amor temporalmente.
 * - Si está en modo solitario: incrementa el contador de caricias (1-3 feliz, 4 amor, 5 dormir).
 *
 * @return true si el toque fue procesado como una interacción válida; false si fue ignorado.
 */
bool robot_life_process_caress(void);

/**
 * @brief Pausa los temporizadores emocionales, resetea el contador de caricias
 *        y detiene la música si estaba reproduciéndose.
 *
 * @note Llamar al entrar al menú de configuración para evitar que el robot se duerma
 *       o cambie de estado mientras el usuario navega por las opciones.
 */
void robot_life_pause(void);

/**
 * @brief Reanuda la lógica emocional al salir del menú hacia la pantalla principal de ojos.
 *
 * @note Si no hay compañeros en rango de encuentro, reinicia el temporizador de inactividad
 *       del modo Tamagotchi.
 */
void robot_life_resume(void);

/**
 * @brief Restaura el estado emocional activo tras despertar de un reinicio o sueño profundo.
 *
 * Reinicia todas las banderas de encuentro, limpia el contador de caricias,
 * devuelve los ojos a `EYES_STATE_NEUTRAL` y arranca el ciclo de vida.
 */
void robot_life_wakeup(void);
