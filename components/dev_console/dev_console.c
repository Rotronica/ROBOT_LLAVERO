/**
 * @file dev_console.c
 * @brief Implementación extensible de la Consola de Desarrollador estilo Valve (Source Engine).
 *
 * SINTAXIS ESTÁNDAR DE COMANDOS:
 * - Sin argumentos:            `status`, `help`, `portal_ui`, `nvs_dump`, `sys_reboot`
 * - Argumento numérico:        `band_rssi -57`, `sfx 2`, `oled_bright 80`, `ai_bond 700`
 * - Argumento de texto:        `eyes "happy"`, `title_song "Viva mi San Jose"`
 *
 * ARQUITECTURA DESACOPLADA:
 * - Este módulo NO incluye `web_portal.h` para evitar dependencias circulares entre componentes;
 *   accede directamente al espacio NVS `"portal_cfg"` mediante `dev_read_portal_nvs()`.
 * - Puede invocarse desde el endpoint HTTP `POST /api/cmd` o desde cualquier terminal UART.
 *
 * ============================================================================
 * GUÍA CON EJEMPLOS PARA AGREGAR NUEVOS COMANDOS (SIN TOCAR HTML NI HTTP)
 * ============================================================================
 *
 * PASO 0: Si el comando llama a funciones de otro componente (ej. `robot_ai.h`),
 *         añade ese componente a `REQUIRES` en `components/dev_console/CMakeLists.txt`
 *         e incluye su cabecera `#include "robot_ai.h"` en este archivo.
 *         (Nota: nunca incluyas `web_portal.h` para evitar dependencia circular).
 *
 * PASO 1: Escribe la función manejadora con la firma estándar:
 *         `static void cmd_<nombre>(const char *arg, char *out, size_t out_size)`
 *
 *   --- Ejemplo A: Comando SIN argumentos (ej. `ai_stats`) ---
 *   static void cmd_ai_stats(const char *arg, char *out, size_t out_size)
 *   {
 *       (void)arg; // Siempre castear a (void) si no usa argumentos
 *       snprintf(out, out_size, "Nivel actual: %u", robot_ai_get_level());
 *   }
 *
 *   --- Ejemplo B: Comando con argumento NUMÉRICO (ej. `ai_bond 700`) ---
 *   static void cmd_ai_bond(const char *arg, char *out, size_t out_size)
 *   {
 *       int val = atoi(arg); // El despachador ya validó que `arg` no esté vacío
 *       if (val >= 0 && val <= 1000) {
 *           robot_ai_set_bond_for_test((uint16_t)val);
 *           snprintf(out, out_size, "Vinculo fijado en %d", val);
 *       } else {
 *           snprintf(out, out_size, "Rango invalido (0..1000)");
 *       }
 *   }
 *
 *   --- Ejemplo C: Comando con argumento de TEXTO entre comillas (ej. `say "Hola"`) ---
 *   static void cmd_say(const char *arg, char *out, size_t out_size)
 *   {
 *       // El despachador ya exigió comillas dobles y entregó `arg` limpio sin ellas
 *       eyes_ui_say(arg, 3000);
 *       snprintf(out, out_size, "Mostrando en OLED: \"%s\"", arg);
 *   }
 *
 * PASO 2: Registra cada comando como una fila en la tabla `dev_commands[]`:
 *         Formato: { "nombre", has_arg, is_string_arg, show_in_help, "Descripcion", funcion }
 *         Formato: { "nombre", requiere_arg, arg_es_texto, visible_en_help, "Descripcion", funcion }
 *         - nombre          : Palabra clave en snake_case (ej. "ai_bond").
 *         - requiere_arg    : true si lleva parámetro tras un espacio | false si va solo.
 *         - arg_es_texto    : true si el parámetro va entre "comillas" | false si es número.
 *         - visible_en_help : true si aparece en `help` | false si es comando avanzado de GitHub.
 *         - Descripcion     : Texto corto de ayuda mostrado al usuario.
 *         - funcion         : Nombre de la función estática creada en el Paso 1.
 *   {"ai_stats", false, false, false, "Muestra nivel de IA",         cmd_ai_stats},
 *   {"ai_bond",  true,  false, false, "Fija vinculo (0..1000)",      cmd_ai_bond},
 *   {"say",      true,  true,  false, "Escribe texto en franja OLED", cmd_say},
 *
 *   Nota sobre `show_in_help`:
 *   - `true`  -> Aparece en la lista al escribir `help` en el celular.
 *   - `false` -> Comando avanzado/oculto (documentar solo en el README de GitHub).
 */

#include "dev_console.h"
#include "option_portal_ui.h"
#include "eyes_ui.h"
#include "robot_audio.h"
#include "robot_ai.h"

#include "esp_system.h"
#include "nvs.h"

#include <string.h>
#include <stdlib.h>
#include <stdio.h>
#include <ctype.h>
#include <time.h>

/** @brief Namespace NVS compartido con el Portal Web para lectura/calibración directa. */
#define DEV_NVS_PORTAL_NS "portal_cfg"

/** @brief Firma estándar de cualquier función manejadora de comando de consola. */
typedef void (*dev_cmd_fn_t)(const char *arg, char *out, size_t out_size);

/** @brief Descriptor de un comando registrado en la tabla de despacho `dev_commands[]`. */
typedef struct
{
    const char *name;     /**< Nombre en snake_case (ej. `"band_rssi"`, `"eyes"`, `"status"`) */
    bool has_arg;         /**< `true` si requiere un argumento separado por un espacio */
    bool is_string_arg;   /**< `true` si el argumento debe ir entre comillas dobles (`"..."`) */
    bool show_in_help;    /**< `true` para mostrarlo en `help`; `false` para comandos avanzados */
    const char *help_txt; /**< Descripción breve mostrada en la salida de `help` */
    dev_cmd_fn_t handler; /**< Puntero a la función que ejecuta la acción */
} dev_cmd_entry_t;

/* Declaración anticipada para que `cmd_help` pueda recorrer la tabla maestra */
static const dev_cmd_entry_t dev_commands[];
static const size_t dev_commands_count;

/* ============================================================================
 * HELPERS INTERNOS DE LECTURA NVS
 * ============================================================================ */

/**
 * @brief Lee de forma segura los parámetros guardados en `portal_cfg` desde NVS,
 *        aplicando valores por defecto si alguna clave aún no ha sido creada.
 */
static void dev_read_portal_nvs(char *nick, size_t nick_len, char *ssid, size_t ssid_len,
                                uint16_t *focus, uint16_t *brk, uint16_t *eye20,
                                uint16_t *sleep_m, uint16_t *wake_m, int8_t *rssi, uint16_t *bright)
{
    if (nick && nick_len > 0) nick[0] = '\0';
    if (ssid && ssid_len > 0) ssid[0] = '\0';
    if (focus)   *focus   = 25;
    if (brk)     *brk     = 5;
    if (eye20)   *eye20   = 1;
    if (sleep_m) *sleep_m = 22 * 60 + 30;
    if (wake_m)  *wake_m  = 7 * 60;
    if (rssi)    *rssi    = -57;
    if (bright)  *bright  = 80;

    nvs_handle_t h;
    if (nvs_open(DEV_NVS_PORTAL_NS, NVS_READONLY, &h) != ESP_OK)
        return;

    if (nick)    nvs_get_str(h, "nickname", nick, &nick_len);
    if (ssid)    nvs_get_str(h, "wifi_ssid", ssid, &ssid_len);
    if (focus)   nvs_get_u16(h, "focus_min", focus);
    if (brk)     nvs_get_u16(h, "break_min", brk);
    if (eye20)   nvs_get_u16(h, "eye_brk20", eye20);
    if (sleep_m) nvs_get_u16(h, "sleep_min", sleep_m);
    if (wake_m)  nvs_get_u16(h, "wake_min", wake_m);
    if (rssi)    nvs_get_i8(h, "band_rssi", rssi);
    if (bright)  nvs_get_u16(h, "oled_bri", bright);

    nvs_close(h);
}

/* ============================================================================
 * MANEJADORES DE COMANDOS REGISTRADOS
 * ============================================================================ */

/** @brief Comando `help`: lista los comandos básicos marcados con `show_in_help = true`. */
static void cmd_help(const char *arg, char *out, size_t out_size)
{
    (void)arg;
    if (!out || out_size == 0)
        return;
    char nick[13] = {0};
    dev_read_portal_nvs(nick, sizeof(nick), NULL, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL);
    size_t pos = (size_t)snprintf(out, out_size, "Comandos de %s:\n", nick[0] ? nick : "Ignacio");

    for (size_t i = 0; i < dev_commands_count && pos + 1 < out_size; i++)
    {
        if (!dev_commands[i].show_in_help)
            continue;
        int wrote = snprintf(out + pos, out_size - pos, "  %-11s -> %s\n",
                             dev_commands[i].name, dev_commands[i].help_txt);
        if (wrote < 0 || (size_t)wrote >= out_size - pos)
        {
            pos = out_size - 1;
            break;
        }
        pos += (size_t)wrote;
    }

    if (pos < out_size)
        snprintf(out + pos, out_size - pos,
                 "Comandos avanzados (sfx, band_rssi, oled_bright, nvs_dump, sys_reboot)\n"
                 "disponibles en el portal de desarrollador.");
}

/** @brief Comando `status`: muestra RAM libre, hora del sistema, umbral RSSI y brillo OLED. */
static void cmd_status(const char *arg, char *out, size_t out_size)
{
    (void)arg;
    time_t now = time(NULL);
    struct tm ti;
    localtime_r(&now, &ti);

    int8_t rssi = -57;
    uint16_t bright = 80;
    dev_read_portal_nvs(NULL, 0, NULL, 0, NULL, NULL, NULL, NULL, NULL, &rssi, &bright);

    snprintf(out, out_size,
             "RAM libre: %lu B | Minima: %lu B\n"
             "Hora sistema: %02d:%02d:%02d | RSSI banda: %d dBm | Brillo: %u%%",
             (unsigned long)esp_get_free_heap_size(),
             (unsigned long)esp_get_minimum_free_heap_size(),
             ti.tm_hour, ti.tm_min, ti.tm_sec,
             (int)rssi, (unsigned)bright);
}

/** @brief Comando `eyes "<nombre>"`: fuerza una expresión en la OLED al instante. */
static void cmd_eyes(const char *arg, char *out, size_t out_size)
{
    int st = -1;
    if (isdigit((unsigned char)arg[0]))
        st = atoi(arg);
    else if (strcmp(arg, "neutral") == 0) st = EYES_STATE_NEUTRAL;
    else if (strcmp(arg, "happy") == 0)   st = EYES_STATE_HAPPY;
    else if (strcmp(arg, "sad") == 0)     st = EYES_STATE_SAD;
    else if (strcmp(arg, "angry") == 0)   st = EYES_STATE_ANGRY;
    else if (strcmp(arg, "love") == 0)    st = EYES_STATE_LOVE;
    else if (strcmp(arg, "dizzy") == 0)   st = EYES_STATE_DIZZY;
    else if (strcmp(arg, "sleep") == 0)   st = EYES_STATE_SLEEP;
    else if (strcmp(arg, "curious") == 0) st = EYES_STATE_CURIOUS;
    else if (strcmp(arg, "radar") == 0)   st = EYES_STATE_RADAR;
    else if (strcmp(arg, "alert") == 0)   st = EYES_STATE_ALERT;
    else if (strcmp(arg, "excited") == 0) st = EYES_STATE_EXCITED;
    else if (strcmp(arg, "party") == 0)   st = EYES_STATE_PARTY;

    if (st >= 0 && st < EYES_STATE_COUNT)
    {
        eyes_ui_show();
        eyes_ui_set_state((eyes_state_t)st);
        snprintf(out, out_size, "OLED -> eyes_ui_set_state(%d) OK.", st);
    }
    else
    {
        snprintf(out, out_size, "Expresion \"%s\" no reconocida.", arg);
    }
}

/** @brief Comando `portal_ui`: vuelve a mostrar la pantalla del Portal Web en la OLED. */
static void cmd_portal_ui(const char *arg, char *out, size_t out_size)
{
    (void)arg;
    option_portal_ui_show();
    snprintf(out, out_size, "OLED restaurada a pantalla Portal Web.");
}

/** @brief Comando avanzado `sfx <0..9>`: reproduce un efecto sonoro en el buzzer. */
static void cmd_sfx(const char *arg, char *out, size_t out_size)
{
    int id = atoi(arg);
    if (id >= EFFECT_STARTUP && id <= EFFECT_EYE20_CHIME)
    {
        robot_audio_play_effect((audio_effect_t)id);
        snprintf(out, out_size, "Buzzer -> Efecto %d reproducido.", id);
    }
    else
    {
        snprintf(out, out_size, "Rango permitido: sfx 0 .. sfx %d.", EFFECT_EYE20_CHIME);
    }
}

/** @brief Comando avanzado `band_rssi <-75..-40>`: calibra y guarda en NVS el radio de banda. */
static void cmd_band_rssi(const char *arg, char *out, size_t out_size)
{
    int r = atoi(arg);
    if (r >= -75 && r <= -40)
    {
        nvs_handle_t h;
        if (nvs_open(DEV_NVS_PORTAL_NS, NVS_READWRITE, &h) == ESP_OK)
        {
            nvs_set_i8(h, "band_rssi", (int8_t)r);
            nvs_commit(h);
            nvs_close(h);
        }
        snprintf(out, out_size, "NVS -> band_rssi = %d dBm.", r);
    }
    else
    {
        snprintf(out, out_size, "Rango permitido: band_rssi -75 a band_rssi -40.");
    }
}

/** @brief Comando avanzado `oled_bright <10..100>`: guarda el brillo OLED en NVS. */
static void cmd_oled_bright(const char *arg, char *out, size_t out_size)
{
    int b = atoi(arg);
    if (b >= 10 && b <= 100)
    {
        nvs_handle_t h;
        if (nvs_open(DEV_NVS_PORTAL_NS, NVS_READWRITE, &h) == ESP_OK)
        {
            nvs_set_u16(h, "oled_bri", (uint16_t)b);
            nvs_commit(h);
            nvs_close(h);
        }
        snprintf(out, out_size, "NVS -> oled_bright = %d%%.", b);
    }
    else
    {
        snprintf(out, out_size, "Rango permitido: oled_bright 10 a oled_bright 100.");
    }
}

/** @brief Comando avanzado `nvs_dump`: inspecciona todas las claves guardadas en `portal_cfg`. */
static void cmd_nvs_dump(const char *arg, char *out, size_t out_size)
{
    (void)arg;
    char nick[13] = "";
    char ssid[33] = "";
    uint16_t focus = 25, brk = 5, eye20 = 1, sm = 1350, wm = 420;

    dev_read_portal_nvs(nick, sizeof(nick), ssid, sizeof(ssid),
                        &focus, &brk, &eye20, &sm, &wm, NULL, NULL);

    snprintf(out, out_size,
             "nick=\"%s\" | ssid=\"%s\"\n"
             "focus=%u/%um (eye20=%u) | sleep=%02u:%02u | wake=%02u:%02u",
             nick[0] ? nick : "(ninguno)",
             ssid[0] ? ssid : "(sin wifi)",
             focus, brk, eye20,
             sm / 60, sm % 60, wm / 60, wm % 60);
}

/** @brief Comando avanzado `sys_reboot`: reinicia el microcontrolador ESP32-C3. */
static void cmd_sys_reboot(const char *arg, char *out, size_t out_size)
{
    (void)arg;
    snprintf(out, out_size, "Reiniciando ESP32-C3...");
    esp_restart();
}

/** @brief Comando avanzado `ai_bond`: verifica los niveles de evolucion del robot*/
static void cmd_ai_bond(const char *arg, char *out, size_t out_size)
{
    int val = atoi(arg); // El despachador ya validó que `arg` no esté vacío
    if (val >= 0 && val <= 1000) {
        robot_ai_set_bond_for_test((uint16_t)val);
        snprintf(out, out_size, "Vinculo fijado en %d (Nivel %u/4)", val, robot_ai_get_level());

    } else {
        snprintf(out, out_size, "Rango invalido (0..1000)");
    }
}

/** @brief Comando `ai_stats`: muestra progreso evolutivo con identidad activa. */
static void cmd_ai_stats(const char *arg, char *out, size_t out_size)
{
    (void)arg;
    uint16_t bond = 0;
    uint32_t awake = 0;
    uint8_t level = 1;
    char nick[13] = {0};
    nvs_handle_t h;
    if (nvs_open(DEV_NVS_PORTAL_NS, NVS_READONLY, &h) == ESP_OK)
    {
        size_t len = sizeof(nick);
        (void)nvs_get_str(h, "nickname", nick, &len);
        nvs_close(h);
    }
    robot_ai_get_stats(&bond, &awake, &level);
    snprintf(out, out_size, "%s | Nivel %u/4 | Vinculo %u/1000 | Despierto %lu min",
             nick[0] ? nick : "Ignacio", level, bond, (unsigned long)awake);
}


/* ============================================================================
 * TABLA MAESTRA DE COMANDOS REGISTRADOS
 * ============================================================================ */
static const dev_cmd_entry_t dev_commands[] = {
    /* Comandos públicos (visibles en `help`) */
    {"help",        false, false, true,  "Muestra esta ayuda basica",                   cmd_help},
    {"status",      false, false, true,  "Diagnostico de RAM, reloj y ajustes",         cmd_status},
    {"eyes",        true,  true,  true,  "Prueba expresion (ej. eyes \"happy\")",       cmd_eyes},
    {"portal_ui",   false, false, true,  "Vuelve a mostrar la pantalla Portal Web",     cmd_portal_ui},
    {"ai_stats",    false, false, true,  "Muestra nivel, vinculo y edad evolutiva",     cmd_ai_stats},

    /* Comandos avanzados / ocultos (documentados en GitHub) */
    {"sfx",         true,   false,  false,  "Reproduce efecto sonoro (ej. sfx 2)",          cmd_sfx},
    {"band_rssi",   true,   false,  false,  "Calibra radio de banda (ej. band_rssi -57)",   cmd_band_rssi},
    {"oled_bright", true,   false,  false,  "Ajusta brillo OLED (ej. oled_bright 80)",      cmd_oled_bright},
    {"nvs_dump",    false,  false,  false,  "Muestra variables NVS de portal_cfg",          cmd_nvs_dump},
    {"sys_reboot",  false,  false,  false,  "Reinicia el ESP32-C3",                         cmd_sys_reboot},
    {"ai_bond",     true,   false,  false,  "Fija vinculo (0..1000)",                       cmd_ai_bond}
};

static const size_t dev_commands_count = sizeof(dev_commands) / sizeof(dev_commands[0]);

/* ============================================================================
 * API PÚBLICA
 * ============================================================================ */

void dev_console_exec(const char *raw_cmd, char *out, size_t out_size)
{
    char cmd[128];
    strncpy(cmd, raw_cmd, sizeof(cmd) - 1);
    cmd[sizeof(cmd) - 1] = '\0';

    /* Limpiar espacios en blanco al inicio y al final */
    char *start = cmd;
    while (*start && isspace((unsigned char)*start))
        start++;
    size_t len = strlen(start);
    while (len > 0 && isspace((unsigned char)start[len - 1]))
        start[--len] = '\0';

    if (len == 0)
    {
        snprintf(out, out_size, "Escribe 'help' para ver comandos basicos.");
        return;
    }

    /* Separar comando (`start`) del argumento (`arg`) tras el primer espacio */
    char *arg = "";
    char *space = strchr(start, ' ');
    if (space)
    {
        *space = '\0';
        arg = space + 1;
        while (*arg && isspace((unsigned char)*arg))
            arg++;
    }

    /* Buscar coincidencia en la tabla `dev_commands[]` */
    for (size_t i = 0; i < dev_commands_count; i++)
    {
        if (strcmp(start, dev_commands[i].name) == 0)
        {
            if (dev_commands[i].has_arg && arg[0] == '\0')
            {
                snprintf(out, out_size,
                         dev_commands[i].is_string_arg
                             ? "Falta argumento. Uso: %s \"texto\""
                             : "Falta argumento. Uso: %s <numero>",
                         dev_commands[i].name);
                return;
            }

            /* Si el argumento es de tipo texto, validar y extraer comillas dobles ("...") */
            if (dev_commands[i].is_string_arg)
            {
                size_t alen = strlen(arg);
                if (alen < 2 || arg[0] != '"' || arg[alen - 1] != '"')
                {
                    snprintf(out, out_size,
                             "Sintaxis invalida. Encierra el texto en comillas: %s \"%s\"",
                             dev_commands[i].name, arg);
                    return;
                }
                arg[alen - 1] = '\0';
                arg++;
            }

            dev_commands[i].handler(arg, out, out_size);
            return;
        }
    }

    snprintf(out, out_size, "Comando desconocido: '%s'. Escribe 'help'.", start);
}
