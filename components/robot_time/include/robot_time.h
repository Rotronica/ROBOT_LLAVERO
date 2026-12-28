/**
 * @file robot_time.h
 * @brief Gestión de reloj interno, zona horaria de Bolivia (`BOT4`, `UTC-4`)
 *        y sincronización SNTP bajo demanda ("Dispara y Apaga") sin afectar ESP-NOW.
 *
 * ARQUITECTURA DE AHORRO DE BATERÍA:
 * - Al arrancar (`robot_time_init_and_sync()`), verifica si existen credenciales Wi-Fi
 *   guardadas desde el Portal Web (`portal_cfg`).
 * - Si hay red configurada, conecta en modo STA durante máximo 6 segundos, obtiene la hora
 *   exacta desde `pool.ntp.org`, desconecta el Wi-Fi y restaura el Canal 1 para ESP-NOW.
 * - Si no hay router Wi-Fi cerca, el reloj también acepta sincronización directa desde
 *   el teléfono celular al guardar cambios en el Portal Web.
 */

#pragma once

#include <stdbool.h>
#include <time.h>

/**
 * @brief Establece la zona horaria `BOT4` (UTC-4) y lanza una tarea temporal en segundo plano
 *        para sincronizar el reloj mediante SNTP si hay credenciales Wi-Fi guardadas.
 */
void robot_time_init_and_sync(void);

/**
 * @brief Indica si el reloj del sistema ya posee una hora válida (año >= 2024).
 * @return `true` si fue sincronizado vía SNTP o celular; `false` en caso contrario.
 */
bool robot_time_is_synced(void);

/**
 * @brief Obtiene la fecha y hora local actual desglosadas en zona `BOT4`.
 * @param out_tm Puntero a la estructura `struct tm` destino.
 * @return `true` si la hora es válida/sincronizada; `false` si aún no se sincroniza.
 */
bool robot_time_get_local(struct tm *out_tm);
