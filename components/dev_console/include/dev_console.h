/**
 * @file dev_console.h
 * @brief Interfaz pública de la Consola de Desarrollador estilo Source/Valve para Ignacio.
 *
 * Mantiene el intérprete de comandos desacoplado del servidor HTTP (`web_portal.c`).
 * Cualquier comando nuevo se registra exclusivamente en `dev_console.c` sin necesidad
 * de modificar `web_portal.c` ni `web/index.html`.
 */

#pragma once

#include <stddef.h>

/**
 * @brief Interpreta y ejecuta un comando textual enviado desde la consola web.
 * @param raw_cmd Cadena de entrada (ej. `"help"`, `"status"`, `"eyes_party"`, `"band_rssi_-57"`).
 * @param out Buffer donde se escribe la respuesta legible que se mostrará en la terminal.
 * @param out_size Tamaño máximo del buffer `out`.
 */
void dev_console_exec(const char *raw_cmd, char *out, size_t out_size);
