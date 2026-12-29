/**
 * @file web_portal.h
 * @brief Interfaz pública del Portal Web local, Punto de Acceso Wi-Fi (AP), Portal Cautivo
 *        y Consola de Desarrollador estilo Valve para el robot Ignacio.
 *
 * ARQUITECTURA Y CICLO DE VIDA:
 * 1. Al ingresar a la opción `Portal Web` en el menú principal (`app_fsm.c`), se invoca
 *    `web_portal_start()`, el cual pausa temporalmente ESP-NOW (`robot_network`), cambia el
 *    controlador Wi-Fi a `WIFI_MODE_AP` con la red abierta `IGNACIO-SETUP` y levanta un
 *    servidor DNS cautivo (UDP 53 -> `192.168.4.1`) junto con el servidor HTTP (`esp_http_server`).
 * 2. La interfaz web (`web/index.html`, embebida en Flash vía `EMBED_TXTFILES`) permite:
 *    - Configurar el apodo/segundo nombre opcional del robot (conservando siempre "Ignacio").
 *    - Ajustar el Modo Enfoque (Estudio clásico `25/5 min`, Trabajo en PC/Blender `50/10 min`
 *      y recordatorio visual/postural cada 20 minutos).
 *    - Definir el horario biológico de sueño (`sleep_min` / `wake_min`) y sincronizar el
 *      reloj interno del ESP32 con la hora del celular (`epoch`, zona `BOT4` Bolivia).
 *    - Guardar credenciales del router Wi-Fi (`SSID` y `clave`) para sincronización NTP futura.
 *    - Ejecutar comandos de diagnóstico y prueba en vivo desde la pestaña `Consola Dev (~)`.
 * 3. Al salir de la pantalla (`web_portal_stop()`), se liberan los sockets HTTP/DNS, se restaura
 *    `WIFI_MODE_STA` en el Canal 1 y se reactiva ESP-NOW si estaba habilitado.
 */

#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/** @brief Cambia esta constante para personalizar la empresa mostrada en créditos. */
#define DEVELOPER_COMPANY_NAME "Tu Empresa SRL"

/** @brief Nombre de la red Wi-Fi abierta generada por el robot al entrar al Portal Web. */
#define PORTAL_AP_SSID "IGNACIO-SETUP"

/**
 * @brief Parámetros configurables del Modo Enfoque (Estudio y Trabajo en Escritorio/PC).
 */
typedef struct
{
    uint8_t focus_min;    /**< Duración del bloque de concentración en minutos (`5..120`, def. `25`) */
    uint8_t break_min;    /**< Duración del bloque de descanso en minutos (`1..45`, def. `5`) */
    bool eye_break_20min; /**< `true` si se activa el aviso suave cada 20 min para descansar vista/postura */
    bool work_mode;       /**< `true` para mostrar Trabajo; `false` para Estudio */
} focus_config_t;

/**
 * @brief Inicia el Punto de Acceso Wi-Fi (`IGNACIO-SETUP`), el servidor DNS cautivo
 *        y el servidor HTTP con los endpoints de configuración y consola de desarrollador.
 * @note No hace nada si el portal ya está activo (`portal_running == true`).
 */
void web_portal_start(void);

/**
 * @brief Detiene el servidor HTTP, el DNS cautivo y el Punto de Acceso Wi-Fi.
 * @note Restaura `WIFI_MODE_STA` en Canal 1 y reactiva `robot_network` si correspondía.
 */
void web_portal_stop(void);

/**
 * @brief Consulta si el portal web y el Punto de Acceso se encuentran activos.
 * @return `true` si está corriendo; `false` en caso contrario.
 */
bool web_portal_is_running(void);

/**
 * @brief Lee desde NVS las credenciales del router Wi-Fi guardadas para sincronización NTP.
 * @param out_ssid Buffer destino para el SSID (mínimo 33 bytes).
 * @param ssid_len Tamaño del buffer `out_ssid`.
 * @param out_pass Buffer destino para la contraseña (mínimo 65 bytes).
 * @param pass_len Tamaño del buffer `out_pass`.
 * @return `true` si existe un SSID configurado en NVS; `false` si aún no se ha guardado ninguno.
 */
bool web_portal_get_saved_wifi(char *out_ssid, size_t ssid_len, char *out_pass, size_t pass_len);

/**
 * @brief Obtiene el apodo / segundo nombre opcional guardado en NVS.
 * @param out_nick Buffer destino (mínimo 13 bytes). Queda en `""` si no tiene apodo asignado.
 * @param nick_len Tamaño del buffer `out_nick`.
 */
void web_portal_get_nickname(char *out_nick, size_t nick_len);

/** @brief Devuelve el nombre activo del robot en ASCII: apodo guardado o "Ignacio".
 *  @param out_name Buffer de salida.
 *  @param name_len Tamaño del buffer, incluyendo el terminador nulo.
 */
void web_portal_get_robot_name(char *out_name, size_t name_len);

/**
 * @brief Obtiene la configuración personalizada de Estudio / Trabajo (Pomodoro y pausa 20 min).
 * @param out_cfg Puntero a la estructura `focus_config_t` donde se cargan los valores.
 */
void web_portal_get_focus_config(focus_config_t *out_cfg);

/**
 * @brief Obtiene el horario biológico de sueño configurado en NVS (en minutos desde 00:00).
 * @param out_sleep_min Minuto del día en que Ignacio se duerme (por defecto `1350` = `22:30`).
 * @param out_wake_min Minuto del día en que Ignacio despierta (por defecto `420` = `07:00`).
 */
void web_portal_get_sleep_schedule(uint16_t *out_sleep_min, uint16_t *out_wake_min);

/**
 * @brief Obtiene el umbral RSSI calibrado para iniciar la Banda de Carnaval (`-75` a `-40` dBm).
 * @return Umbral RSSI en dBm (por defecto `-57` dBm para ~30 cm a la redonda).
 */
int8_t web_portal_get_band_rssi_threshold(void);

/**
 * @brief Obtiene el porcentaje de brillo/contraste de la pantalla OLED configurado (`10..100`%).
 * @return Porcentaje de brillo (por defecto `80`).
 */
uint8_t web_portal_get_oled_brightness(void);

void web_portal_get_owner_name(char *out_owner, size_t owner_len);