/**
 * @file robot_life.c
 * @brief Máquina de comportamiento emocional, ciclo Tamagotchi y coordinación visual/sonora
 *        del Modo Encuentro y Banda de Carnaval.
 *
 * ARQUITECTURA DEL MÓDULO:
 * Este módulo actúa como el "cerebro emocional" del robot y arbitra entre dos modos de operación:
 *   1. MODO MASCOTA (Tamagotchi): Cuando el robot está solo (`PROXIMITY_PHASE_SOLO`).
 *      - Responde a caricias táctiles (1-3: feliz, 4: amor, 5: dormir).
 *      - Si no recibe atención en 15 s pasa a triste (`SAD`), y tras otros 15 s va a dormir:
 *        * Si el Modo Encuentro está DESACTIVADO: entra a Light Sleep real (apaga pantalla y Wi-Fi).
 *        * Si el Modo Encuentro está ACTIVADO: entra en **Radar Standby** (apaga solo la pantalla
 *          OLED para ahorrar batería, pero deja ESP-NOW escuchando al 100% para despertar al
 *          instante si otro robot se acerca o si el usuario toca el sensor).
 *   2. MODO ENCUENTRO / BANDA: Cuando detecta otros robots por ESP-NOW.
 *      - Congela el temporizador Tamagotchi para evitar que se entristezca o duerma en grupo.
 *      - Cambia los ojos según la distancia RSSI (`RADAR` -> `ALERT` -> `EXCITED` -> `PARTY`).
 *      - Dispara y detiene la reproducción musical sincronizada de la banda.
 */

#include <stdint.h>
#include "robot_life.h"
#include "eyes_ui.h"
#include "display.h"            // Para apagar/encender solo la OLED en Radar Standby
#include "robot_sleep.h"
#include "app_fsm.h"            // Para forzar retorno a la pantalla de ojos al despertar
#include "robot_audio.h"        // Control de efectos de sonido y pistas de banda
#include "robot_network.h"      // Callbacks de proximidad y sincronización ESP-NOW
#include "robot_settings_nvs.h" // Lectura de configuración persistente (Modo Encuentro)

#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/timers.h"

static const char *TAG = "ROBOT_LIFE";

/* ============================================================================
 * CONSTANTES DE TIEMPO Y UMBRALES DE INTERACCIÓN
 * ============================================================================ */
#define TIME_TO_SAD_MS 60000          /**< Tiempo sin caricias antes de ponerse triste (60 s) */
#define TIME_TO_SLEEP_MS 45000        /**< Tiempo adicional en estado triste antes de dormirse (15 s) */
#define HAPPY_HOLD_MS 3000            /**< Duración de la expresión feliz tras una caricia (3 s) */
#define ENCOUNTER_CARESS_HOLD_MS 1500 /**< Duración de corazones si se acaricia en encuentro sin tocar música */
#define CARESS_LOVE_THRESHOLD 4       /**< Número de toques consecutivos para mostrar ojos de amor */
#define CARESS_SLEEP_THRESHOLD 7      /**< Número de toques consecutivos para mandar a dormir manualmente */
#define WAKEUP_DEBOUNCE_MS 500        /**< Tiempo de bloqueo táctil tras despertar para evitar falsos toques */
#define SLEEP_VISUAL_DELAY_MS 3000    /**< Tiempo mostrando ojos cerrados antes de apagar pantalla/sistema */

/* ============================================================================
 * VARIABLES DE ESTADO INTERNO
 * ============================================================================ */
static uint8_t caress_count = 0;                                         /**< Contador acumulado de caricias en la ventana activa */
static bool is_asleep = false;                                           /**< true durante la animación previa a dormir o en Light Sleep */
static bool is_radar_standby = false;                                    /**< true si apagó la OLED por sueño con Modo Encuentro activo */
static bool ignore_input = false;                                        /**< true durante el debounce posterior al despertar */
static bool is_paused = false;                                           /**< true mientras el usuario navega por el menú de opciones */
static bool in_encounter_range = false;                                  /**< true mientras exista al menos un robot compañero en rango */
static bool is_band_playing = false;                                     /**< true mientras la música de banda esté sonando */
static bool waiting_next_round = false;                                  /**< true si salió del menú a mitad de canción y espera la siguiente vuelta */
static proximity_phase_t current_encounter_phase = PROXIMITY_PHASE_SOLO; /**< Última fase RSSI reportada */

/* Temporizadores de software (FreeRTOS) */
static TimerHandle_t tamagotchi_timer = NULL;      /**< Controla la transición Neutral -> Triste -> Dormido */
static TimerHandle_t caress_timer = NULL;          /**< Devuelve los ojos a Neutral tras una caricia */
static TimerHandle_t wakeup_debounce_timer = NULL; /**< Libera el bloqueo táctil tras despertar */
static TimerHandle_t sleep_delay_timer = NULL;     /**< Ejecuta el apagado tras la animación de ojos cerrados */

/* Prototipos internos y dependencias externas */
static void enter_sleep_sequence(void);
extern void main_set_waking_up(bool waking_up);
extern void robot_network_set_music_start_cb(void (*cb)(uint8_t song_index, uint8_t assigned_role));
extern void robot_network_set_music_stop_cb(void (*cb)(void));

/* ============================================================================
 * FUNCIONES AUXILIARES DE VISUALIZACIÓN Y TEMPORIZADORES
 * ============================================================================ */

/**
 * @brief Actualiza la expresión de los ojos y efectos sonoros según la fase de proximidad.
 * @param phase Fase actual de cercanía (`FAR`, `MEDIUM`, `NEAR`, `FOUND`).
 * @param play_sound `true` para emitir el efecto sonoro de transición; `false` para restaurar solo visualmente.
 */
static void apply_encounter_eyes(proximity_phase_t phase, bool play_sound)
{
    /* Mientras la música suena, se bloquean los ojos en modo fiesta (estrellas) */
    if (is_band_playing)
    {
        eyes_ui_set_state(EYES_STATE_PARTY);
        return;
    }

    /* Si salió del menú y espera la próxima vuelta de banda, mantiene cara emocionada en silencio */
    if (waiting_next_round)
    {
        eyes_ui_set_state(EYES_STATE_EXCITED);
        return;
    }

    switch (phase)
    {
    case PROXIMITY_PHASE_FAR:
        eyes_ui_set_state(EYES_STATE_RADAR);
        if (play_sound)
            robot_audio_play_effect(EFFECT_HAPPY_1);
        break;

    case PROXIMITY_PHASE_MEDIUM:
        eyes_ui_set_state(EYES_STATE_ALERT);
        if (play_sound)
            robot_audio_play_effect(EFFECT_HAPPY_2);
        break;

    case PROXIMITY_PHASE_NEAR:
        eyes_ui_set_state(EYES_STATE_EXCITED);
        if (play_sound)
            robot_audio_play_effect(EFFECT_DIZZY);
        break;

    case PROXIMITY_PHASE_FOUND:
        eyes_ui_set_state(EYES_STATE_PARTY);
        break;

    default:
        eyes_ui_set_state(EYES_STATE_NEUTRAL);
        break;
    }
}

/**
 * @brief Reinicia la cuenta regresiva hacia el estado triste (15 s).
 * @note Solo actúa si el robot está despierto, activo en pantalla, fuera del menú y sin compañeros cerca.
 */
static void reset_tamagotchi_timer(void)
{
    if (tamagotchi_timer != NULL && !in_encounter_range && !is_paused && !is_asleep && !is_radar_standby)
    {
        xTimerChangePeriod(tamagotchi_timer, pdMS_TO_TICKS(TIME_TO_SAD_MS), 0);
        xTimerReset(tamagotchi_timer, 0);
    }
}

/**
 * @brief Callback del timer de debounce: habilita nuevamente el sensor táctil tras despertar.
 */
static void wakeup_debounce_cb(TimerHandle_t xTimer)
{
    (void)xTimer;
    ignore_input = false;
    ESP_LOGI(TAG, "Debounce terminado. Aceptando toques.");
}

/**
 * @brief Callback del timer de sueño: se ejecuta 3 s después de cerrar los ojos.
 *        - Con Modo Encuentro activo: apaga solo la pantalla OLED (`display_sleep()`) y deja
 *          el radar ESP-NOW escuchando al 100%.
 *        - Con Modo Encuentro desactivado: entra a Light Sleep real (`enter_sleep_sequence()`).
 */
static void sleep_delay_cb(TimerHandle_t xTimer)
{
    (void)xTimer;

    if (robot_settings_nvs_get(SETTINGS_KEY_ENCOUNTER))
    {
        ESP_LOGI(TAG, "Animación de sueño terminada -> Radar Standby (OLED apagada, ESP-NOW activo al 100%%).");
        is_asleep = false;
        is_radar_standby = true;
        caress_count = 0;
        display_sleep();
        return;
    }

    ESP_LOGI(TAG, "Animación de sueño terminada. Apagando y durmiendo...");
    enter_sleep_sequence();
}

/**
 * @brief Máquina de estados por inactividad del modo Tamagotchi.
 *        - Primer vencimiento (15 s): pasa de `NEUTRAL`/`HAPPY` a `SAD` (triste).
 *        - Segundo vencimiento (15 s): pasa de `SAD` a `SLEEP` (ojos cerrados 3 s).
 */
static void tamagotchi_timer_cb(TimerHandle_t xTimer)
{
    (void)xTimer;
    if (is_asleep || is_paused || in_encounter_range || is_radar_standby)
        return;

    if (eyes_ui_get_state() == EYES_STATE_SAD)
    {
        ESP_LOGI(TAG, "Mucho tiempo sin cariño. Durmiendo automáticamente...");
        eyes_ui_set_state(EYES_STATE_SLEEP);
        robot_audio_play_effect(EFFECT_SLEEP);

        is_asleep = true;
        if (sleep_delay_timer)
            xTimerStart(sleep_delay_timer, 0);
    }
    else
    {
        ESP_LOGI(TAG, "Nadie me acaricia. Me pongo triste.");
        eyes_ui_set_state(EYES_STATE_SAD);
        robot_audio_play_effect(EFFECT_CRY);

        xTimerChangePeriod(tamagotchi_timer, pdMS_TO_TICKS(TIME_TO_SLEEP_MS), 0);
        xTimerReset(tamagotchi_timer, 0);
    }
}

/**
 * @brief Callback al expirar la ventana de caricia (3 s en modo solo, 1.5 s en modo encuentro).
 *        Resetea el contador de toques y devuelve los ojos a su estado base correspondiente.
 */
static void caress_timeout_cb(TimerHandle_t xTimer)
{
    (void)xTimer;
    caress_count = 0;

    if (is_asleep || is_paused || is_radar_standby)
        return;

    /* Si hay robots cerca, restaura la expresión visual de proximidad en lugar de NEUTRAL */
    if (in_encounter_range)
    {
        apply_encounter_eyes(current_encounter_phase, false);
        return;
    }

    /* En modo solitario, vuelve a mirada neutral si no estaba triste */
    if (eyes_ui_get_state() != EYES_STATE_SAD)
    {
        eyes_ui_set_state(EYES_STATE_NEUTRAL);
        robot_audio_play_effect(EFFECT_NEUTRAL);
    }
}

/* ============================================================================
 * CALLBACKS DE RED ESP-NOW (PROXIMIDAD Y BANDA SINCRONIZADA)
 * ============================================================================ */

/**
 * @brief Invocado por `robot_network` cuando cambia la fase de cercanía con otros robots.
 * @param phase Nueva fase calculada por histéresis RSSI.
 */
static void on_proximity_change(proximity_phase_t phase)
{
    if (is_asleep || is_paused)
        return;
    if (!robot_settings_nvs_get(SETTINGS_KEY_ENCOUNTER))
        return;

    /* Si estaba en Radar Standby con la OLED apagada y detecta un compañero, enciende la pantalla */
    if (is_radar_standby && phase != PROXIMITY_PHASE_SOLO)
    {
        is_radar_standby = false;
        caress_count = 0;
        display_wake();
        ESP_LOGI(TAG, "¡Radar activado! Pantalla encendida por proximidad.");
    }

    current_encounter_phase = phase;

    if (phase == PROXIMITY_PHASE_SOLO)
    {
        /* Al alejarse todos los compañeros, detiene la música y reactiva el ciclo Tamagotchi */
        if (is_band_playing)
            robot_audio_stop();

        in_encounter_range = false;
        is_band_playing = false;
        waiting_next_round = false;
        caress_count = 0;

        if (!is_radar_standby)
        {
            eyes_ui_set_state(EYES_STATE_NEUTRAL);
            reset_tamagotchi_timer();
        }
        ESP_LOGI(TAG, "Fuera de rango (SOLO) -> Audio detenido y Tamagotchi reanudado.");
        return;
    }

    /* Al detectar un robot por primera vez, congela los timers de mascota */
    if (!in_encounter_range)
    {
        in_encounter_range = true;
        if (tamagotchi_timer)
            xTimerStop(tamagotchi_timer, 0);
        if (caress_timer)
            xTimerStop(caress_timer, 0);
        ESP_LOGI(TAG, "Robots percibidos -> Tamagotchi pausado.");
    }

    /* Cooldown de 3.5 s para evitar pitidos repetitivos si la señal RSSI oscila */
    static TickType_t last_beep_tick = 0;
    TickType_t now = xTaskGetTickCount();
    bool can_beep = ((now - last_beep_tick) >= pdMS_TO_TICKS(3500));
    if (can_beep && phase != PROXIMITY_PHASE_FOUND)
    {
        last_beep_tick = now;
    }

    apply_encounter_eyes(phase, can_beep);
}


/**
 * @brief Invocado exactamente en el instante sincronizado para iniciar la música de banda.
 * @param song_index Índice de la melodía a reproducir.
 * @param assigned_role Instrumento asignado dinámicamente (`0=Trompeta`, `1=Barítono`, `2=Trombón`, `3=Saxo`).
 */
static void on_band_music_start(uint8_t song_index, uint8_t assigned_role)
{
    if (is_asleep || is_paused)
        return;
    if (!robot_settings_nvs_get(SETTINGS_KEY_ENCOUNTER))
        return;

    /* Si estaba en Radar Standby con OLED apagada, la enciende al instante para la fiesta */
    if (is_radar_standby)
    {
        is_radar_standby = false;
        caress_count = 0;
        display_wake();
    }

    /* Aquí inicia una vuelta limpia sincronizada, por lo que termina cualquier espera previa */
    waiting_next_round = false;
    in_encounter_range = true;
    is_band_playing = true;
    current_encounter_phase = PROXIMITY_PHASE_FOUND;

    if (tamagotchi_timer)
        xTimerStop(tamagotchi_timer, 0);
    if (caress_timer)
        xTimerStop(caress_timer, 0);

    eyes_ui_set_state(EYES_STATE_PARTY);
    ESP_LOGI(TAG, "¡Tocando banda sincronizada! Rol=%d, Cancion=%d", assigned_role, song_index);

    robot_audio_play_band(song_index, assigned_role);
}

/**
 * @brief Invocado cuando la banda debe detenerse (salida de rango o desactivación).
 */
static void on_band_music_stop(void)
{
    if (is_band_playing)
    {
        robot_audio_stop();
    }
    is_band_playing = false;

    if (!is_asleep && !is_paused && !is_radar_standby)
    {
        if (in_encounter_range)
        {
            apply_encounter_eyes(current_encounter_phase, false);
        }
        else
        {
            eyes_ui_set_state(EYES_STATE_NEUTRAL);
        }
    }
}

/* ============================================================================
 * GESTIÓN DE SUEÑO PROFUNDO (LIGHT SLEEP)
 * ============================================================================ */

/**
 * @brief Ejecuta la entrada a Light Sleep (cuando Modo Encuentro está desactivado) y restaura al despertar.
 */
static void enter_sleep_sequence(void)
{
    ESP_LOGI(TAG, "Iniciando secuencia de sueño...");

    if (robot_network_is_enabled())
    {
        robot_network_set_enabled(false);
    }

    main_set_waking_up(true);
    robot_sleep_enter(NULL); // Bloquea aquí hasta que el hardware despierta

    ESP_LOGI(TAG, "Despertando, forzando estado a OJOS");
    app_fsm_force_eyes_state();
    robot_audio_play_effect(EFFECT_WAKEUP);

    vTaskDelay(pdMS_TO_TICKS(500));
    main_set_waking_up(false);

    /* Reseteo limpio de todas las banderas de estado */
    is_asleep = false;
    is_radar_standby = false;
    is_band_playing = false;
    waiting_next_round = false;
    in_encounter_range = false;
    current_encounter_phase = PROXIMITY_PHASE_SOLO;
    caress_count = 0;

    eyes_ui_set_state(EYES_STATE_NEUTRAL);
    ignore_input = true;
    if (wakeup_debounce_timer)
        xTimerStart(wakeup_debounce_timer, 0);
    reset_tamagotchi_timer();

    if (robot_settings_nvs_get(SETTINGS_KEY_ENCOUNTER))
    {
        robot_network_set_enabled(true);
        ESP_LOGI(TAG, "Modo Encuentro reactivado tras despertar.");
    }
}

/* ============================================================================
 * API PÚBLICA DEL MÓDULO
 * ============================================================================ */

/**
 * @brief Inicializa timers, variables de estado y registra los callbacks de red.
 */
void robot_life_init(void)
{
    tamagotchi_timer = xTimerCreate("tama_timer", pdMS_TO_TICKS(TIME_TO_SAD_MS), pdFALSE, (void *)0, tamagotchi_timer_cb);
    caress_timer = xTimerCreate("caress_timer", pdMS_TO_TICKS(HAPPY_HOLD_MS), pdFALSE, (void *)0, caress_timeout_cb);
    wakeup_debounce_timer = xTimerCreate("wakeup_debounce", pdMS_TO_TICKS(WAKEUP_DEBOUNCE_MS), pdFALSE, (void *)0, wakeup_debounce_cb);
    sleep_delay_timer = xTimerCreate("sleep_delay", pdMS_TO_TICKS(SLEEP_VISUAL_DELAY_MS), pdFALSE, (void *)0, sleep_delay_cb);

    caress_count = 0;
    is_asleep = false;
    is_radar_standby = false;
    ignore_input = false;
    is_paused = false;
    in_encounter_range = false;
    is_band_playing = false;
    waiting_next_round = false;
    current_encounter_phase = PROXIMITY_PHASE_SOLO;

    reset_tamagotchi_timer();

    robot_network_set_proximity_cb(on_proximity_change);
    robot_network_set_music_start_cb(on_band_music_start);
    robot_network_set_music_stop_cb(on_band_music_stop);

    ESP_LOGI(TAG, "Lógica de vida iniciada.");
}

/**
 * @brief Procesa un evento de toque/caricia desde el sensor capacitivo.
 * @return `true` si el toque fue consumido como interacción; `false` si fue ignorado.
 */
bool robot_life_process_caress(void)
{
    if (ignore_input || is_asleep || is_paused)
        return false;

    /* Si estaba en Radar Standby (OLED apagada), el primer toque despierta la pantalla
       igual que al salir de Light Sleep, sin contar como caricia */
    if (is_radar_standby)
    {
        is_radar_standby = false;
        caress_count = 0;
        display_wake();
        eyes_ui_set_state(EYES_STATE_NEUTRAL);
        robot_audio_play_effect(EFFECT_WAKEUP);
        ignore_input = true;
        if (wakeup_debounce_timer)
            xTimerStart(wakeup_debounce_timer, 0);
        reset_tamagotchi_timer();
        ESP_LOGI(TAG, "Despertado de Radar Standby por toque.");
        return true;
    }

    /* Durante la ejecución musical en grupo se ignora el toque para no cortar la canción */
    if (is_band_playing)
    {
        return false;
    }

    /* En rango de encuentro (sin tocar música), muestra corazones por 1.5 s y restaura fase visual */
    if (in_encounter_range)
    {
        eyes_ui_set_state(EYES_STATE_LOVE);
        robot_audio_play_effect(EFFECT_HAPPY_1);
        if (caress_timer)
        {
            xTimerChangePeriod(caress_timer, pdMS_TO_TICKS(ENCOUNTER_CARESS_HOLD_MS), 0);
            xTimerReset(caress_timer, 0);
        }
        return true;
    }

    /* Flujo normal del modo mascota (Tamagotchi) */
    caress_count++;
    ESP_LOGI(TAG, "Caricia. Total: %d", caress_count);

    if (caress_count >= CARESS_SLEEP_THRESHOLD)
    {
        ESP_LOGI(TAG, "Orden de dormir (5 toques).");
        eyes_ui_set_state(EYES_STATE_SLEEP);
        is_asleep = true;
        is_band_playing = false;
        xTimerStop(tamagotchi_timer, 0);
        xTimerStop(caress_timer, 0);
        if (sleep_delay_timer)
            xTimerStart(sleep_delay_timer, 0);

        robot_audio_play_effect(EFFECT_SLEEP);
        return true;
    }

    if (caress_count >= CARESS_LOVE_THRESHOLD)
    {
        eyes_ui_set_state(EYES_STATE_LOVE);
        robot_audio_play_effect(EFFECT_LOVE);
    }
    else
    {
        eyes_ui_set_state(EYES_STATE_HAPPY);
        switch (caress_count)
        {
        case 1:
            robot_audio_play_effect(EFFECT_HAPPY_1);
            break;
        case 2:
            robot_audio_play_effect(EFFECT_HAPPY_2);
            break;
        default:
            robot_audio_play_effect(EFFECT_HAPPY_3);
            break;
        }
    }

    reset_tamagotchi_timer();
    if (caress_timer)
    {
        xTimerChangePeriod(caress_timer, pdMS_TO_TICKS(HAPPY_HOLD_MS), 0);
        xTimerReset(caress_timer, 0);
    }
    return true;
}

/**
 * @brief Pausa la máquina emocional y detiene el audio activo (usado al abrir el menú).
 */
void robot_life_pause(void)
{
    is_paused = true;
    if (is_radar_standby)
    {
        is_radar_standby = false;
        display_wake();
    }
    if (is_band_playing)
    {
        robot_audio_stop();
        waiting_next_round = true;
    }
    is_band_playing = false;
    robot_network_notify_song_finished();
    xTimerStop(tamagotchi_timer, 0);
    xTimerStop(caress_timer, 0);
    caress_count = 0;
    ESP_LOGI(TAG, "Lógica de vida pausada. Caricias reseteadas.");
}

/**
 * @brief Reanuda la máquina emocional al salir del menú hacia la pantalla de ojos.
 * @note Calcula la fase de proximidad real según el RSSI actual para restaurar la
 *       expresión exacta (`RADAR`, `ALERT`, `EXCITED` o `PARTY`) sin falsos bailes.
 */
void robot_life_resume(void)
{
    is_paused = false;

    if (robot_settings_nvs_get(SETTINGS_KEY_ENCOUNTER) && robot_network_is_enabled())
    {
        int8_t rssi = robot_network_get_best_rssi();
        if (rssi >= -86)
        {
            in_encounter_range = true;

            proximity_phase_t p;
            if (rssi >= -55)
                p = PROXIMITY_PHASE_FOUND;
            else if (rssi >= -66)
                p = PROXIMITY_PHASE_NEAR;
            else if (rssi >= -76)
                p = PROXIMITY_PHASE_MEDIUM;
            else
                p = PROXIMITY_PHASE_FAR;

            current_encounter_phase = p;
            apply_encounter_eyes(p, false);

            ESP_LOGI(TAG, "Saliendo del menú -> Fase restaurada=%d (RSSI=%d).", p, rssi);
            return;
        }
    }

    waiting_next_round = false;
    in_encounter_range = false;
    current_encounter_phase = PROXIMITY_PHASE_SOLO;
    eyes_ui_set_state(EYES_STATE_NEUTRAL);
    reset_tamagotchi_timer();
}

/**
 * @brief Restaura el estado emocional despierto y reinicia contadores (usado tras arranque o reset).
 */
void robot_life_wakeup(void)
{
    if (is_radar_standby)
    {
        is_radar_standby = false;
        display_wake();
    }
    eyes_ui_set_state(EYES_STATE_NEUTRAL);
    caress_count = 0;
    is_band_playing = false;
    waiting_next_round = false;
    in_encounter_range = false;
    current_encounter_phase = PROXIMITY_PHASE_SOLO;
    reset_tamagotchi_timer();

    if (robot_settings_nvs_get(SETTINGS_KEY_ENCOUNTER))
    {
        robot_network_set_enabled(true);
    }
    ESP_LOGI(TAG, "Lógica de vida despertada. Caricias reseteadas.");
}
