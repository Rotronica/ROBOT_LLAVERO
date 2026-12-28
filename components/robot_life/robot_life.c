/**
 * @file robot_life.c
 * @brief Implementación de la máquina de comportamiento emocional, personalidad evolutiva,
 *        supervisión de estudio y gestión segura de reposo (`Light Sleep` / `Radar Standby`).
 *
 * NOTAS DE DISEÑO Y MANTENIMIENTO:
 * - **Seguridad de Timers FreeRTOS (`sleep_worker_task`):** `robot_sleep_enter()` bloquea el CPU
 *   durante `esp_light_sleep_start()`. Por ello nunca se invoca directamente dentro de un
 *   callback de `xTimer` (`Tmr Svc`), sino desde una tarea dedicada de un solo uso, evitando
 *   congelar los demás temporizadores tras sueños largos (> 5 min).
 * - **Despertar Inmediato:** Durante los 3 s de animación previa de ojos cerrados (`is_asleep`),
 *   un toque táctil cancela el apagado y despierta a Ignacio al instante.
 */

#include <stdint.h>
#include <stdio.h>
#include "robot_life.h"
#include "robot_ai.h"
#include "eyes_ui.h"
#include "display.h"
#include "robot_sleep.h"
#include "app_fsm.h"
#include "robot_audio.h"
#include "robot_network.h"
#include "robot_settings_nvs.h"
#include "web_portal.h"

#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/timers.h"

static const char *TAG = "ROBOT_LIFE";

/* ============================================================================
 * CONSTANTES DE TIEMPO Y UMBRALES DE COMPORTAMIENTO
 * ============================================================================ */
#define EXPLORE_TICK_MS          30000  /**< Tick periódico de IA, reloj biológico y exploración (30 s) */
#define IDLE_TO_SLEEP_TICKS      4      /**< Ticks sin interacción antes de ir a dormir (~2 min) */
#define BAND_IDLE_TIMEOUT_TICKS  20     /**< Ticks sin amigos en Modo Encuentro antes de apagar radio (10 min) */
#define HAPPY_HOLD_MS            3200   /**< Duración de expresión feliz/mareada tras caricia (3.2 s) */
#define ENCOUNTER_CARESS_HOLD_MS 1500   /**< Duración de corazones si se acaricia en encuentro */
#define CARESS_LOVE_THRESHOLD    4      /**< Toques acumulados para mostrar ojos de amor (`LOVE`) */
#define CARESS_SLEEP_THRESHOLD   7      /**< Toques acumulados para mandar a dormir manualmente */
#define FAST_TICKLE_WINDOW_MS    550    /**< Intervalo máximo entre toques para detectar cosquillas rápidas */
#define FAST_TICKLE_TRIGGER      4      /**< Toques rápidos consecutivos para provocar mareo (`DIZZY`) */
#define WAKEUP_DEBOUNCE_MS       450    /**< Bloqueo táctil breve tras despertar para evitar doble disparo */
#define SLEEP_VISUAL_DELAY_MS    3000   /**< Tiempo mostrando ojos cerrados antes de apagar pantalla/sistema */

/* ============================================================================
 * VARIABLES DE ESTADO INTERNO
 * ============================================================================ */
static uint8_t caress_count = 0;          /**< Caricias acumuladas en la ventana activa */
static uint8_t rapid_tap_streak = 0;      /**< Racha de toques consecutivos rápidos (cosquillas) */
static TickType_t last_caress_tick = 0;   /**< Marca de tiempo del último toque táctil */
static uint8_t idle_ticks = 0;            /**< Conteo de ticks de 30 s sin interacción */
static uint16_t band_solo_ticks = 0;      /**< Conteo de ticks de 30 s buscando amigos sin éxito */

static volatile bool is_asleep = false;          /**< true durante la animación previa de ojos cerrados */
static volatile bool in_hardware_sleep = false;  /**< true mientras esp_light_sleep_start() está bloqueado */
static volatile bool is_radar_standby = false;   /**< true si apagó la OLED con Modo Encuentro activo */
static volatile bool ignore_input = false;       /**< true durante debounce corto tras despertar */
static volatile bool is_paused = false;          /**< true mientras el usuario está en el menú */

static bool in_encounter_range = false;   /**< true si hay al menos un robot compañero en rango */
static bool is_band_playing = false;      /**< true mientras la banda toca música sincronizada */
static bool waiting_next_round = false;   /**< true si salió del menú a mitad de canción */
static proximity_phase_t current_encounter_phase = PROXIMITY_PHASE_SOLO;

/* Supervisión activa de Estudio / Trabajo en PC (Pomodoro) */
static bool study_active = false;
static bool study_in_break = false;
static uint32_t study_remaining_s = 0;
static uint32_t study_elapsed_focus_s = 0;

/* Temporizadores de software (FreeRTOS) */
static TimerHandle_t ai_heartbeat_timer = NULL;    /**< Tick de 30 s para IA, rutinas y sueño */
static TimerHandle_t study_sec_timer = NULL;       /**< Temporizador de 1 s para modo Estudio/PC */
static TimerHandle_t caress_timer = NULL;          /**< Restaura estado tras caricia o mareo */
static TimerHandle_t wakeup_debounce_timer = NULL; /**< Libera bloqueo táctil tras despertar */
static TimerHandle_t sleep_delay_timer = NULL;     /**< Dispara reposo tras animación de ojos cerrados */

/* Prototipos internos y dependencias externas */
static void enter_sleep_sequence(void);
extern void main_set_waking_up(bool waking_up);
extern void robot_network_set_music_start_cb(void (*cb)(uint8_t song_index, uint8_t assigned_role));
extern void robot_network_set_music_stop_cb(void (*cb)(void));

/* ============================================================================
 * SUPERVISIÓN DE MODO ESTUDIO / ESCRITORIO PC (POMODORO + PAUSA 20 MIN)
 * ============================================================================ */

/**
 * @brief Arranca o detiene la supervisión de enfoque según el check `SETTING_POMODORO`.
 */
static void sync_study_mode_with_setting(void)
{
    bool enabled = robot_settings_nvs_get(SETTINGS_KEY_POMODORO);

    if (enabled && !study_active)
    {
        focus_config_t cfg;
        web_portal_get_focus_config(&cfg);

        study_active = true;
        study_in_break = false;
        study_remaining_s = (uint32_t)cfg.focus_min * 60U;
        study_elapsed_focus_s = 0;

        eyes_ui_set_state(EYES_STATE_CURIOUS);
        robot_ai_speak(AI_CONTEXT_STUDY_START, 3500);
        if (study_sec_timer)
            xTimerStart(study_sec_timer, 0);
        ESP_LOGI(TAG, "Supervisión de Enfoque iniciada (%u/%u min).", cfg.focus_min, cfg.break_min);
    }
    else if (!enabled && study_active)
    {
        study_active = false;
        study_in_break = false;
        if (study_sec_timer)
            xTimerStop(study_sec_timer, 0);
        eyes_ui_clear_speech();
        ESP_LOGI(TAG, "Supervisión de Enfoque desactivada.");
    }
}

/**
 * @brief Callback de 1 s que actualiza el reloj de enfoque en la franja amarilla,
 *        dispara el recordatorio visual/postural cada 20 min y alterna bloques de descanso.
 */
static void study_sec_timer_cb(TimerHandle_t xTimer)
{
    (void)xTimer;
    if (!study_active || is_paused || is_asleep || in_hardware_sleep || in_encounter_range)
        return;

    focus_config_t cfg;
    web_portal_get_focus_config(&cfg);

    if (study_remaining_s > 0)
    {
        study_remaining_s--;

        if (!study_in_break)
        {
            study_elapsed_focus_s++;

            /* Recordatorio visual/postural cada 20 minutos (1200 s) si está activado */
            if (cfg.eye_break_20min && study_elapsed_focus_s > 0 &&
                (study_elapsed_focus_s % 1200U) == 0 && study_remaining_s > 60)
            {
                robot_audio_play_effect(EFFECT_HAPPY_1);
                robot_ai_speak(AI_CONTEXT_STUDY_EYE20, 6000);
                return;
            }
        }

        /* Mostrar contador discreto en la franja amarilla cada 5 segundos */
        if ((study_remaining_s % 5U) == 0)
        {
            char hud[32];
            uint32_t mm = study_remaining_s / 60U;
            uint32_t ss = study_remaining_s % 60U;
            snprintf(hud, sizeof(hud), "%s %02lu:%02lu",
                     study_in_break ? "Descanso" : "Enfoque",
                     (unsigned long)mm, (unsigned long)ss);
            eyes_ui_say(hud, 4500);
        }
        return;
    }

    /* Transición al finalizar bloque de enfoque o bloque de descanso */
    if (!study_in_break)
    {
        study_in_break = true;
        study_remaining_s = (uint32_t)cfg.break_min * 60U;
        robot_ai_record_interaction(15, false);
        eyes_ui_set_state(EYES_STATE_HAPPY);
        robot_audio_play_effect(EFFECT_HAPPY_2);
        robot_ai_speak(AI_CONTEXT_STUDY_DONE, 5000);
    }
    else
    {
        study_in_break = false;
        study_remaining_s = (uint32_t)cfg.focus_min * 60U;
        study_elapsed_focus_s = 0;
        eyes_ui_set_state(EYES_STATE_CURIOUS);
        robot_audio_play_effect(EFFECT_OK);
        robot_ai_speak(AI_CONTEXT_STUDY_START, 4000);
    }
}

/* ============================================================================
 * FUNCIONES AUXILIARES DE VISUALIZACIÓN Y TEMPORIZADORES
 * ============================================================================ */

static void apply_encounter_eyes(proximity_phase_t phase, bool play_sound)
{
    if (is_band_playing)
    {
        eyes_ui_set_state(EYES_STATE_PARTY);
        return;
    }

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

static void wakeup_debounce_cb(TimerHandle_t xTimer)
{
    (void)xTimer;
    ignore_input = false;
}

/**
 * @brief Tarea dedicada que ejecuta `Light Sleep` fuera de la cola `Tmr Svc`,
 *        evitando congelar los timers del sistema en sueños largos (> 5 min).
 */
static void sleep_worker_task(void *arg)
{
    (void)arg;
    enter_sleep_sequence();
    vTaskDelete(NULL);
}

/**
 * @brief Callback ejecutado 3 s después de cerrar los ojos (`EYES_STATE_SLEEP`).
 */
static void sleep_delay_cb(TimerHandle_t xTimer)
{
    (void)xTimer;
    if (!is_asleep)
        return;

    /* Consolidar memoria emocional en NVS antes de apagar pantalla o dormir */
    robot_ai_flush_memory();

    if (robot_settings_nvs_get(SETTINGS_KEY_ENCOUNTER))
    {
        ESP_LOGI(TAG, "Sueño terminado -> Radar Standby (OLED apagada, ESP-NOW activo).");
        is_asleep = false;
        is_radar_standby = true;
        caress_count = 0;
        eyes_ui_clear_speech();
        display_sleep();
        return;
    }

    ESP_LOGI(TAG, "Sueño terminado -> Lanzando tarea de Light Sleep...");
    xTaskCreate(sleep_worker_task, "sleep_wrk", 3072, NULL, 5, NULL);
}

/**
 * @brief Latido periódico cada 30 segundos:
 *        - Actualiza edad y autoguardado en `robot_ai`.
 *        - Auto-apaga `Modo Encuentro` si lleva 10 min sin hallar compañeros (ahorro batería).
 *        - Gestiona la personalidad autónoma (`CURIOUS`, `PARTY` en San Juan, o `SLEEP`).
 */
static void ai_heartbeat_timer_cb(TimerHandle_t xTimer)
{
    (void)xTimer;
    robot_ai_periodic_tick();

    if (is_asleep || in_hardware_sleep || is_paused)
        return;

    /* Auto-apagado inteligente del Modo Encuentro tras 10 min en solitario para ahorrar batería */
    if (robot_settings_nvs_get(SETTINGS_KEY_ENCOUNTER) && !in_encounter_range)
    {
        band_solo_ticks++;
        if (band_solo_ticks >= BAND_IDLE_TIMEOUT_TICKS)
        {
            band_solo_ticks = 0;
            robot_settings_nvs_set(SETTINGS_KEY_ENCOUNTER, false);
            robot_network_set_enabled(false);
            ESP_LOGI(TAG, "Modo Encuentro auto-apagado tras 10 min sin compañeros.");
        }
    }
    else
    {
        band_solo_ticks = 0;
    }

    if (in_encounter_range || is_radar_standby || study_active)
        return;

    idle_ticks++;

    /* En horario nocturno o tras ~2 min de calma, Ignacio se echa a dormir tranquilo */
    uint8_t sleep_limit = robot_ai_is_night_sleep_hours() ? 2 : IDLE_TO_SLEEP_TICKS;
    if (idle_ticks >= sleep_limit)
    {
        ESP_LOGI(TAG, "Ignacio se echa a descansar tranquilo.");
        eyes_ui_set_state(EYES_STATE_SLEEP);
        robot_ai_speak(AI_CONTEXT_SLEEPY, 2800);
        robot_audio_play_effect(EFFECT_SLEEP);

        is_asleep = true;
        if (sleep_delay_timer)
            xTimerStart(sleep_delay_timer, 0);
        return;
    }

    /* En noche de San Juan (23-24 junio) celebra con fuegos artificiales */
    if (robot_ai_is_fireworks_festival())
    {
        eyes_ui_set_state(EYES_STATE_PARTY);
        robot_ai_speak(AI_CONTEXT_BAND_MEET, 3500);
        return;
    }

    /* Personalidad autónoma: observa con curiosidad y expresa pensamientos acordes a su Nivel */
    eyes_state_t next_mood = robot_ai_choose_autonomous_mood();
    eyes_ui_set_state(next_mood);
    if ((idle_ticks % 2) == 1)
    {
        robot_ai_speak(AI_CONTEXT_IDLE_EXPLORE, 3200);
    }
}

/**
 * @brief Restaura el estado visual base tras terminar la ventana de caricia o mareo.
 */
static void caress_timeout_cb(TimerHandle_t xTimer)
{
    (void)xTimer;
    caress_count = 0;
    rapid_tap_streak = 0;

    if (is_asleep || in_hardware_sleep || is_paused || is_radar_standby)
        return;

    if (in_encounter_range)
    {
        apply_encounter_eyes(current_encounter_phase, false);
        return;
    }

    if (study_active)
    {
        eyes_ui_set_state(EYES_STATE_CURIOUS);
        return;
    }

    eyes_ui_set_state(robot_ai_choose_autonomous_mood());
}

/* ============================================================================
 * CALLBACKS DE RED ESP-NOW (PROXIMIDAD Y BANDA SINCRONIZADA)
 * ============================================================================ */

static void on_proximity_change(proximity_phase_t phase)
{
    if (is_asleep || in_hardware_sleep || is_paused)
        return;
    if (!robot_settings_nvs_get(SETTINGS_KEY_ENCOUNTER))
        return;

    if (is_radar_standby && phase != PROXIMITY_PHASE_SOLO)
    {
        is_radar_standby = false;
        caress_count = 0;
        display_wake();
    }

    current_encounter_phase = phase;

    if (phase == PROXIMITY_PHASE_SOLO)
    {
        if (is_band_playing)
            robot_audio_stop();

        in_encounter_range = false;
        is_band_playing = false;
        waiting_next_round = false;
        caress_count = 0;
        idle_ticks = 0;

        if (!is_radar_standby)
            eyes_ui_set_state(study_active ? EYES_STATE_CURIOUS : EYES_STATE_NEUTRAL);
        return;
    }

    band_solo_ticks = 0;
    if (!in_encounter_range)
    {
        in_encounter_range = true;
        if (caress_timer)
            xTimerStop(caress_timer, 0);
    }

    static TickType_t last_beep_tick = 0;
    TickType_t now = xTaskGetTickCount();
    bool can_beep = ((now - last_beep_tick) >= pdMS_TO_TICKS(3500));
    if (can_beep && phase != PROXIMITY_PHASE_FOUND)
        last_beep_tick = now;

    apply_encounter_eyes(phase, can_beep);
}

static void on_band_music_start(uint8_t song_index, uint8_t assigned_role)
{
    if (is_asleep || in_hardware_sleep || is_paused)
        return;
    if (!robot_settings_nvs_get(SETTINGS_KEY_ENCOUNTER))
        return;

    if (is_radar_standby)
    {
        is_radar_standby = false;
        caress_count = 0;
        display_wake();
    }

    waiting_next_round = false;
    in_encounter_range = true;
    is_band_playing = true;
    band_solo_ticks = 0;
    current_encounter_phase = PROXIMITY_PHASE_FOUND;

    if (caress_timer)
        xTimerStop(caress_timer, 0);

    robot_ai_record_band_session();
    eyes_ui_set_state(EYES_STATE_PARTY);
    robot_ai_speak(AI_CONTEXT_BAND_MEET, 4000);
    ESP_LOGI(TAG, "¡Tocando banda sincronizada! Rol=%d, Cancion=%d", assigned_role, song_index);

    robot_audio_play_band(song_index, assigned_role);
}

static void on_band_music_stop(void)
{
    if (is_band_playing)
        robot_audio_stop();
    is_band_playing = false;

    if (!is_asleep && !in_hardware_sleep && !is_paused && !is_radar_standby)
    {
        if (in_encounter_range)
            apply_encounter_eyes(current_encounter_phase, false);
        else
            eyes_ui_set_state(study_active ? EYES_STATE_CURIOUS : EYES_STATE_NEUTRAL);
    }
}

/* ============================================================================
 * GESTIÓN DE SUEÑO PROFUNDO (LIGHT SLEEP)
 * ============================================================================ */

static void enter_sleep_sequence(void)
{
    ESP_LOGI(TAG, "Iniciando secuencia de Light Sleep...");
    in_hardware_sleep = true;
    robot_ai_flush_memory();
    eyes_ui_clear_speech();

    if (robot_network_is_enabled())
        robot_network_set_enabled(false);

    main_set_waking_up(true);
    robot_sleep_enter(NULL); /* Bloquea hasta despertar por GPIO_INTR_HIGH_LEVEL */

    ESP_LOGI(TAG, "Despertando de Light Sleep -> Restaurando UI...");
    app_fsm_force_eyes_state();
    robot_audio_play_effect(EFFECT_WAKEUP);

    vTaskDelay(pdMS_TO_TICKS(350));
    main_set_waking_up(false);

    in_hardware_sleep = false;
    is_asleep = false;
    is_radar_standby = false;
    is_band_playing = false;
    waiting_next_round = false;
    in_encounter_range = false;
    current_encounter_phase = PROXIMITY_PHASE_SOLO;
    caress_count = 0;
    rapid_tap_streak = 0;
    idle_ticks = 0;

    eyes_ui_set_state(EYES_STATE_NEUTRAL);
    ignore_input = false;

    if (robot_settings_nvs_get(SETTINGS_KEY_ENCOUNTER))
        robot_network_set_enabled(true);
}

/* ============================================================================
 * API PÚBLICA DEL MÓDULO
 * ============================================================================ */

void robot_life_init(void)
{
    robot_ai_init();

    ai_heartbeat_timer = xTimerCreate("ai_hb", pdMS_TO_TICKS(EXPLORE_TICK_MS), pdTRUE, NULL, ai_heartbeat_timer_cb);
    study_sec_timer = xTimerCreate("study_sec", pdMS_TO_TICKS(1000), pdTRUE, NULL, study_sec_timer_cb);
    caress_timer = xTimerCreate("caress_timer", pdMS_TO_TICKS(HAPPY_HOLD_MS), pdFALSE, NULL, caress_timeout_cb);
    wakeup_debounce_timer = xTimerCreate("wakeup_debounce", pdMS_TO_TICKS(WAKEUP_DEBOUNCE_MS), pdFALSE, NULL, wakeup_debounce_cb);
    sleep_delay_timer = xTimerCreate("sleep_delay", pdMS_TO_TICKS(SLEEP_VISUAL_DELAY_MS), pdFALSE, NULL, sleep_delay_cb);

    caress_count = 0;
    rapid_tap_streak = 0;
    idle_ticks = 0;
    band_solo_ticks = 0;
    is_asleep = false;
    in_hardware_sleep = false;
    is_radar_standby = false;
    ignore_input = false;
    is_paused = false;
    in_encounter_range = false;
    is_band_playing = false;
    waiting_next_round = false;
    current_encounter_phase = PROXIMITY_PHASE_SOLO;

    if (ai_heartbeat_timer)
        xTimerStart(ai_heartbeat_timer, 0);

    sync_study_mode_with_setting();

    robot_network_set_proximity_cb(on_proximity_change);
    robot_network_set_music_start_cb(on_band_music_start);
    robot_network_set_music_stop_cb(on_band_music_stop);

    ESP_LOGI(TAG, "Lógica de vida inteligente de Ignacio iniciada.");
}

bool robot_life_process_caress(void)
{
    if (ignore_input || is_paused || in_hardware_sleep)
        return false;

    idle_ticks = 0;
    TickType_t now = xTaskGetTickCount();
    bool is_fast_tap = (last_caress_tick != 0 && (now - last_caress_tick) <= pdMS_TO_TICKS(FAST_TICKLE_WINDOW_MS));
    last_caress_tick = now;

    /* 1. Despertar de inmediato si estaba en la animación de 3 s cerrando los ojos */
    if (is_asleep)
    {
        is_asleep = false;
        if (sleep_delay_timer)
            xTimerStop(sleep_delay_timer, 0);
        caress_count = 0;
        eyes_ui_clear_speech();

        if (robot_ai_is_night_sleep_hours())
        {
            eyes_ui_set_state(EYES_STATE_ANGRY);
            robot_audio_play_effect(EFFECT_CRY);
            robot_ai_speak(AI_CONTEXT_ANGRY_NIGHT, 3000);
        }
        else
        {
            eyes_ui_set_state(EYES_STATE_NEUTRAL);
            robot_audio_play_effect(EFFECT_WAKEUP);
        }

        ignore_input = true;
        if (wakeup_debounce_timer)
            xTimerStart(wakeup_debounce_timer, 0);
        ESP_LOGI(TAG, "Despertado al instante durante animación previa de sueño.");
        return true;
    }

    /* 2. Despertar de Radar Standby (OLED apagada con Modo Encuentro activo) */
    if (is_radar_standby)
    {
        is_radar_standby = false;
        caress_count = 0;
        display_wake();

        if (robot_ai_is_night_sleep_hours())
        {
            eyes_ui_set_state(EYES_STATE_ANGRY);
            robot_audio_play_effect(EFFECT_CRY);
            robot_ai_speak(AI_CONTEXT_ANGRY_NIGHT, 3000);
        }
        else
        {
            eyes_ui_set_state(EYES_STATE_NEUTRAL);
            robot_audio_play_effect(EFFECT_WAKEUP);
        }

        ignore_input = true;
        if (wakeup_debounce_timer)
            xTimerStart(wakeup_debounce_timer, 0);
        return true;
    }

    if (is_band_playing)
        return false;

    if (in_encounter_range)
    {
        robot_ai_record_interaction(4, is_fast_tap);
        eyes_ui_set_state(EYES_STATE_LOVE);
        robot_audio_play_effect(EFFECT_HAPPY_1);
        if (caress_timer)
        {
            xTimerChangePeriod(caress_timer, pdMS_TO_TICKS(ENCOUNTER_CARESS_HOLD_MS), 0);
            xTimerReset(caress_timer, 0);
        }
        return true;
    }

    /* Registrar interacción en la memoria evolutiva de Ignacio */
    robot_ai_record_interaction(5, is_fast_tap);
    caress_count++;

    if (is_fast_tap)
        rapid_tap_streak++;
    else
        rapid_tap_streak = 1;

    /* 3. Ráfaga muy rápida de toques -> Cosquillas intensas -> Mareo divertido (`DIZZY`) */
    if (rapid_tap_streak >= FAST_TICKLE_TRIGGER && caress_count < CARESS_SLEEP_THRESHOLD)
    {
        rapid_tap_streak = 0;
        eyes_ui_set_state(EYES_STATE_DIZZY);
        robot_audio_play_effect(EFFECT_DIZZY);
        robot_ai_speak(AI_CONTEXT_DIZZY_TICKLES, 3000);

        if (caress_timer)
        {
            xTimerChangePeriod(caress_timer, pdMS_TO_TICKS(HAPPY_HOLD_MS), 0);
            xTimerReset(caress_timer, 0);
        }
        return true;
    }

    /* 4. Orden manual de dormir (7 toques acumulados) */
    if (caress_count >= CARESS_SLEEP_THRESHOLD)
    {
        eyes_ui_set_state(EYES_STATE_SLEEP);
        robot_ai_speak(AI_CONTEXT_SLEEPY, 2500);
        is_asleep = true;
        is_band_playing = false;
        if (caress_timer)
            xTimerStop(caress_timer, 0);
        if (sleep_delay_timer)
            xTimerStart(sleep_delay_timer, 0);

        robot_audio_play_effect(EFFECT_SLEEP);
        return true;
    }

    /* 5. Respuesta afectiva progresiva (`HAPPY` -> `LOVE`) con voz acorde a su Nivel */
    if (caress_count >= CARESS_LOVE_THRESHOLD)
    {
        eyes_ui_set_state(EYES_STATE_LOVE);
        robot_audio_play_effect(EFFECT_LOVE);
        robot_ai_speak(AI_CONTEXT_CARESS_LOVE, 3000);
    }
    else
    {
        eyes_ui_set_state(EYES_STATE_HAPPY);
        robot_ai_speak(AI_CONTEXT_CARESS_HAPPY, 2600);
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

    if (caress_timer)
    {
        xTimerChangePeriod(caress_timer, pdMS_TO_TICKS(HAPPY_HOLD_MS), 0);
        xTimerReset(caress_timer, 0);
    }
    return true;
}

void robot_life_pause(void)
{
    is_paused = true;
    is_asleep = false;
    if (sleep_delay_timer)
        xTimerStop(sleep_delay_timer, 0);

    robot_ai_flush_memory();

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
    if (caress_timer)
        xTimerStop(caress_timer, 0);
    caress_count = 0;
    rapid_tap_streak = 0;
}

void robot_life_resume(void)
{
    is_paused = false;
    idle_ticks = 0;

    /* Verificar si el usuario activó o desactivó Pomodoro en Configuración */
    sync_study_mode_with_setting();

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
            return;
        }
    }

    waiting_next_round = false;
    in_encounter_range = false;
    current_encounter_phase = PROXIMITY_PHASE_SOLO;
    eyes_ui_set_state(study_active ? EYES_STATE_CURIOUS : EYES_STATE_NEUTRAL);
}

void robot_life_wakeup(void)
{
    is_asleep = false;
    if (sleep_delay_timer)
        xTimerStop(sleep_delay_timer, 0);

    if (is_radar_standby)
    {
        is_radar_standby = false;
        display_wake();
    }
    eyes_ui_set_state(EYES_STATE_NEUTRAL);
    caress_count = 0;
    rapid_tap_streak = 0;
    idle_ticks = 0;
    is_band_playing = false;
    waiting_next_round = false;
    in_encounter_range = false;
    current_encounter_phase = PROXIMITY_PHASE_SOLO;

    if (robot_settings_nvs_get(SETTINGS_KEY_ENCOUNTER))
        robot_network_set_enabled(true);
}
