/**
 * @file robot_life.h
 * @brief Interfaz pública de la máquina de comportamiento emocional, personalidad evolutiva
 *        y supervisión de enfoque del robot Ignacio.
 *
 * ARQUITECTURA DE MODOS:
 * - **Vida Autónoma Evolutiva (`robot_ai`):** Ignacio explora su entorno con curiosidad
 *   (`CURIOUS`), aprende las rutinas horarias de su dueño en 48 bytes de NVS, evoluciona
 *   del Nivel 1 al 4 expresándose en la franja amarilla con el nombre del dueño, reacciona
 *   a cosquillas rápidas (`DIZZY`) y se pone gruñón (`ANGRY`) si lo despiertan de noche.
 * - **Supervisión de Estudio / Escritorio PC (`SETTING_POMODORO`):** Acompaña al dueño en
 *   pantalla con mirada enfocada, muestra el contador de tiempo y recuerda descansar la vista
 *   cada 20 minutos.
 * - **Modo Encuentro / Banda (`ESP-NOW`):** Coordina expresiones de proximidad (`RADAR`,
 *   `ALERT`, `EXCITED`, `PARTY`) y música sincronizada en grupo, con auto-apagado tras
 *   10 minutos en solitario para ahorrar batería.
 */

#pragma once

#include <stdbool.h>
#include "eyes_ui.h"

/**
 * @brief Inicializa el cerebro evolutivo (`robot_ai`), crea los temporizadores de FreeRTOS
 *        y registra los callbacks de red ESP-NOW para proximidad y música en banda.
 *
 * @note Debe llamarse una sola vez durante `app_fsm_init()`, tras inicializar `eyes_ui`,
 *       `robot_audio` y `robot_settings_nvs`.
 */
void robot_life_init(void);

/**
 * @brief Procesa una pulsación o caricia detectada por el sensor táctil capacitivo.
 *
 * Comportamiento contextual:
 * - Si está en `Light Sleep` de hardware o en debounce: ignora la entrada.
 * - Si está en `Radar Standby` (OLED apagada) o cerrando los ojos (`is_asleep`):
 *   despierta al instante (poniéndose gruñón `ANGRY` si es horario nocturno).
 * - Si está tocando música en banda: ignora el toque para no interrumpir la melodía.
 * - En solitario: detecta cosquillas rápidas (`DIZZY`), caricias progresivas (`HAPPY` -> `LOVE`)
 *   y orden manual de dormir (`SLEEP` a los 7 toques).
 *
 * @return `true` si el toque fue procesado; `false` si fue ignorado.
 */
bool robot_life_process_caress(void);

/**
 * @brief Pausa los temporizadores emocionales, consolida memoria en NVS y detiene la música
 *        al ingresar al menú carrusel o a subpantallas.
 */
void robot_life_pause(void);

/**
 * @brief Reanuda la máquina de vida al salir del menú hacia la pantalla principal de ojos,
 *        sincronizando el modo Estudio/PC (`SETTING_POMODORO`) y la fase de proximidad ESP-NOW.
 */
void robot_life_resume(void);

/**
 * @brief Restaura el estado emocional despierto y reinicia contadores tras despertar.
 */
void robot_life_wakeup(void);
