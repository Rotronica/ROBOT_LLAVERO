/**
 * @file robot_life.c
 * @brief Máquina de comportamiento orgánico de Ignacio basada en variables internas
 *        (Energía, Afecto y Curiosidad), ritmo circadiano nocturno con cabeceo natural
 *        ("ojos chinos" con micro-parpadeo <-> ojos cerrados), supervisión de estudio
 *        y reposo seguro (`Light Sleep` / `Radar Standby`).
 *
 * ARQUITECTURA DE COMPORTAMIENTO:
 * 1. RITMO CIRCADIANO NOCTURNO Y CABECEO NATURAL (`night_nod_timer`):
 *    - En horario de sueño (ej. 22:30 a 07:00), Ignacio nunca muestra expresiones diurnas
 *      abiertas (`HAPPY`, `CURIOUS`, `LOVE`).
 *    - Al arrancar o ser despertado de noche, mantiene durante 80 segundos exactos
 *      (`NIGHT_DROWSY_HOLD_MS`, gobernados exclusivamente por `caress_timer`) un cabeceo
 *      orgánico entre:
 *        * "Ojos chinos" (`EYES_STATE_NEUTRAL` + `eyes_ui_set_drowsy(true)`).
 *        * Micro-siestas de 2.0 s con los ojos cerrados (`EYES_STATE_SLEEP`).
 *    - Si el usuario insiste con varios toques seguidos, protesta brevemente con el ceño
 *      fruncido (`EYES_STATE_ANGRY`) y un mensaje breve generado por `robot_ai_speak`
 *      durante 3.5 s y regresa al cabeceo de ojos chinos.
 * 2. METABOLISMO ORGÁNICO DIURNO Y EXPRESIÓN SONORA ESPONTÁNEA:
 *    - `energy` (`0..100`): Baja con el tiempo; Ignacio se duerme por sí solo cuando `energy <= 12`.
 *    - `affection` (`0..100`): Sube con caricias; activa `EYES_STATE_LOVE` probabilísticamente
 *      combinando afecto momentáneo y Nivel de vínculo (`1..4`).
 *    - `curiosity` (`0..100`): Alterna entre exploración (`CURIOUS`), observación (`NEUTRAL`)
 *      y pensamientos con texto visible y voz R2-D2/M-O acordes a la emoción de los ojos.
 * 3. SEGURIDAD DE TIMERS EN `LIGHT SLEEP` (`sleep_worker_task`):
 *    - Detiene timers periódicos antes de `esp_light_sleep_start()`, ejecuta el sueño en una
 *      tarea dedicada fuera de `Tmr Svc` y realiza doble refresco de pantalla al despertar.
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
#include "robot_time.h"

#include "esp_log.h"
#include "esp_random.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/timers.h"

static const char *TAG = "ROBOT_LIFE";

/* ============================================================================
 * CONSTANTES DE TIEMPO Y PARÁMETROS ORGÁNICOS
 * ============================================================================ */
#define HEARTBEAT_TICK_MS        30000  /**< Ciclo vital de 30 s (metabolismo diurno y autoguardado) */
#define ENERGY_DECAY_PER_TICK    18     /**< Desde 85, sueño diurno en ~2.5 min sin interacciones */
#define BAND_IDLE_TIMEOUT_TICKS  20     /**< 10 min sin compañeros en Modo Encuentro -> auto-apaga radio */
#define REACTION_HOLD_MS         3400   /**< Duración base de expresión reactiva diurna */
#define NIGHT_DROWSY_HOLD_MS     80000  /**< Tiempo despierto de noche antes de dormirse (80 s = 1m20s) */
#define NIGHT_ANGRY_HOLD_MS      3500   /**< Duración breve de protesta (`ANGRY`) antes de volver a ojos chinos */
#define NIGHT_NOD_DROWSY_MS      4800   /**< Tiempo con "ojos chinos" antes de cabecear cerrando los ojos */
#define NIGHT_NOD_CLOSED_MS      2000   /**< Tiempo con ojos cerrados (`EYES_STATE_SLEEP`) en cada cabeceo */
#define ENCOUNTER_CARESS_HOLD_MS 1500   /**< Duración de corazones en rango de encuentro */
#define FAST_TICKLE_WINDOW_MS    550    /**< Ventana para detectar cosquillas rápidas consecutivas */
#define FAST_TICKLE_TRIGGER      4      /**< Toques rápidos seguidos para provocar mareo (`DIZZY`) */
#define WAKEUP_DEBOUNCE_MS       400    /**< Bloqueo táctil breve tras despertar */
#define SLEEP_VISUAL_DELAY_MS    3000   /**< Animación de ojos cerrados antes de apagar pantalla */
#define EVOLUTION_FLASH_MS       2400   /**< Duración breve de la celebración de vínculo */
#define CIRCADIAN_CHECK_MS       5000   /**< Revisa la validez y franja horaria tras iniciar/corregir el reloj */

/* ============================================================================
 * VARIABLES INTERNAS DE ESTADO EMOCIONAL Y METABÓLICO
 * ============================================================================ */
static uint8_t energy = 85;                /**< Energía física (`0`=agotado/sueño, `100`=descansado) */
static uint8_t affection = 30;             /**< Afecto momentáneo (`0..100`, sube con caricias) */
static uint8_t curiosity = 65;             /**< Nivel de exploración espontánea (`0..100`) */

static uint8_t rapid_tap_streak = 0;       /**< Racha de toques rápidos consecutivos */
static uint8_t night_wake_attempts = 0;    /**< Insistencias táctiles recibidas en horario nocturno */
static bool is_night_angry = false;        /**< true solo durante los 3.5 s de protesta gruñona */
static bool is_night_nodding_shut = false; /**< true durante los 2.0 s de ojos cerrados del cabeceo */
static TickType_t last_caress_tick = 0;    /**< Marca de tiempo del último toque táctil */
static uint16_t band_solo_ticks = 0;       /**< Ticks buscando amigos sin éxito */

static volatile bool is_asleep = false;          /**< true durante los 3 s previos a apagar pantalla */
static volatile bool in_hardware_sleep = false;  /**< true mientras esp_light_sleep_start() bloquea */
static volatile bool is_radar_standby = false;   /**< true si apagó la OLED con Modo Encuentro ON */
static volatile bool ignore_input = false;       /**< true durante debounce breve tras despertar */
static volatile bool is_paused = false;          /**< true mientras navega por el menú */

static bool in_encounter_range = false;
static bool is_band_playing = false;
static bool waiting_next_round = false;
static proximity_phase_t current_encounter_phase = PROXIMITY_PHASE_SOLO;

/* Supervisión activa de Estudio / Escritorio PC (Pomodoro) */
static bool study_active = false;
static bool study_in_break = false;
static uint32_t study_remaining_s = 0;
static uint32_t study_elapsed_focus_s = 0;
static bool study_work_mode = false;
static bool study_night_mode = false;

/* Temporizadores FreeRTOS */
static TimerHandle_t ai_heartbeat_timer = NULL;
static TimerHandle_t study_sec_timer = NULL;
static TimerHandle_t caress_timer = NULL;
static TimerHandle_t night_nod_timer = NULL;
static TimerHandle_t wakeup_debounce_timer = NULL;
static TimerHandle_t sleep_delay_timer = NULL;
static TimerHandle_t evolution_flash_timer = NULL;
static TimerHandle_t circadian_timer = NULL;
static bool circadian_mode_known = false;
static bool last_circadian_night = false;

/* Prototipos internos y dependencias externas */
static void enter_sleep_sequence(void);
static void apply_encounter_eyes(proximity_phase_t phase, bool play_sound);
static void enter_drowsy_night_phase(bool annoyed);
extern void main_set_waking_up(bool waking_up);
extern void robot_network_set_music_start_cb(void (*cb)(uint8_t song_index, uint8_t assigned_role));
extern void robot_network_set_music_stop_cb(void (*cb)(void));

/** @brief Selecciona la frase de despertar usando el reloj local configurado en BOT4. */
static void speak_wakeup_context(void)
{
    robot_ai_speak(robot_ai_is_night_sleep_hours() ? AI_CONTEXT_WAKEUP_NIGHT : AI_CONTEXT_WAKEUP_DAY, 4000);
}

/** @brief Presenta una sola vez la celebración visual de los hitos 200 y 600. */
static void show_pending_evolution_milestone(void)
{
    uint16_t bond = 0;
    if (!robot_ai_take_evolution_milestone(&bond))
        return;

    eyes_ui_set_drowsy(false);
    if (eyes_ui_get_state() == EYES_STATE_HAPPY)
        eyes_ui_set_state(EYES_STATE_NEUTRAL);
    eyes_ui_set_state(EYES_STATE_HAPPY);
    eyes_ui_say((bond >= 600U) ? "Casi nivel 4!" : "Casi nivel 3!", EVOLUTION_FLASH_MS);
    if (evolution_flash_timer)
    {
        xTimerStop(evolution_flash_timer, 0);
        xTimerChangePeriod(evolution_flash_timer, pdMS_TO_TICKS(EVOLUTION_FLASH_MS), 0);
        xTimerStart(evolution_flash_timer, 0);
    }
}

static void evolution_flash_timeout_cb(TimerHandle_t timer)
{
    (void)timer;
    if (eyes_ui_get_state() != EYES_STATE_HAPPY)
        return;

    if (robot_ai_is_night_sleep_hours() && !in_encounter_range)
    {
        eyes_ui_set_state(EYES_STATE_NEUTRAL);
        eyes_ui_set_drowsy(true);
    }
    else if (in_encounter_range)
    {
        apply_encounter_eyes(current_encounter_phase, false);
    }
    else
    {
        eyes_ui_set_state(study_active ? EYES_STATE_CURIOUS : EYES_STATE_NEUTRAL);
    }
}

static void circadian_timer_cb(TimerHandle_t timer)
{
    (void)timer;
    if (!robot_time_is_synced())
        return;

    bool is_night = robot_ai_is_night_sleep_hours();
    if (circadian_mode_known && is_night == last_circadian_night)
        return;

    bool was_known = circadian_mode_known;
    bool was_night = last_circadian_night;
    circadian_mode_known = true;
    last_circadian_night = is_night;

        if (is_asleep || in_hardware_sleep || is_paused || is_radar_standby)
            return;
        if (robot_network_is_enabled() && robot_network_get_best_rssi() >= -86)
        return;

    if (is_night)
    {
        ESP_LOGI(TAG, "Horario circadiano aplicado: modo nocturno.");
        study_night_mode = study_active;
        enter_drowsy_night_phase(false);
    }
    else if (!was_known || was_night)
    {
        ESP_LOGI(TAG, "Horario circadiano aplicado: modo diurno.");
        if (night_nod_timer)
            xTimerStop(night_nod_timer, 0);
        is_night_nodding_shut = false;
        is_night_angry = false;
        eyes_ui_set_drowsy(false);
        if (study_active)
        {
            study_night_mode = false;
            eyes_ui_set_state(EYES_STATE_CURIOUS);
            robot_ai_speak(AI_CONTEXT_STUDY_START, 3500);
        }
        else
        {
            eyes_ui_set_state(EYES_STATE_NEUTRAL);
        }
    }
}

/* ============================================================================
 * RITMO CIRCADIANO NOCTURNO Y CABECEO NATURAL
 * ============================================================================ */

static void night_nod_timer_cb(TimerHandle_t xTimer)
{
    (void)xTimer;
    if (is_asleep || in_hardware_sleep || is_paused || is_radar_standby ||
        is_night_angry || in_encounter_range)
        return;

    if (!robot_ai_is_night_sleep_hours())
        return;

    if (!is_night_nodding_shut)
    {
        /* Cabecea cerrando los ojos por 2.0 s sin apagar pantalla */
        is_night_nodding_shut = true;
        eyes_ui_set_drowsy(false);
        eyes_ui_set_state(EYES_STATE_SLEEP);
        xTimerChangePeriod(night_nod_timer, pdMS_TO_TICKS(NIGHT_NOD_CLOSED_MS), 0);
        xTimerReset(night_nod_timer, 0);
    }
    else
    {
        /* Regresa directo a "ojos chinos" (4.8 s) */
        is_night_nodding_shut = false;
        eyes_ui_set_state(EYES_STATE_NEUTRAL);
        eyes_ui_set_drowsy(true);
        xTimerChangePeriod(night_nod_timer, pdMS_TO_TICKS(NIGHT_NOD_DROWSY_MS), 0);
        xTimerReset(night_nod_timer, 0);
    }
}

/**
 * @brief Gestiona las expresiones nocturnas de Ignacio:
 *        - Si `annoyed == true`: protesta brevemente con `EYES_STATE_ANGRY` + `EFFECT_ANGRY`
 *          durante 3.5 s (`NIGHT_ANGRY_HOLD_MS`) y luego regresa al cabeceo de "ojos chinos".
 *        - Si `annoyed == false`: inicia el cabeceo ("ojos chinos" <-> `SLEEP`) durante
 *          los 80 segundos completos (`NIGHT_DROWSY_HOLD_MS`) antes de dormirse.
 */
static void enter_drowsy_night_phase(bool annoyed)
{
    if (annoyed)
    {
        is_night_angry = true;
        is_night_nodding_shut = false;
        if (night_nod_timer)
            xTimerStop(night_nod_timer, 0);

        eyes_ui_set_drowsy(false);
        eyes_ui_set_state(EYES_STATE_ANGRY);
        /* La protesta muestra una frase breve acorde al ceño y su voz sintetizada. */
        robot_ai_speak(AI_CONTEXT_ANGRY_NIGHT, 3200);

        if (caress_timer)
        {
            xTimerChangePeriod(caress_timer, pdMS_TO_TICKS(NIGHT_ANGRY_HOLD_MS), 0);
            xTimerReset(caress_timer, 0);
        }
    }
    else
    {
        is_night_angry = false;
        is_night_nodding_shut = false;
        eyes_ui_set_state(EYES_STATE_NEUTRAL);
        eyes_ui_set_drowsy(true);
        robot_ai_speak(AI_CONTEXT_SLEEPY, 3500);

        if (night_nod_timer)
        {
            xTimerChangePeriod(night_nod_timer, pdMS_TO_TICKS(NIGHT_NOD_DROWSY_MS), 0);
            xTimerReset(night_nod_timer, 0);
        }

        if (caress_timer)
        {
            xTimerChangePeriod(caress_timer, pdMS_TO_TICKS(NIGHT_DROWSY_HOLD_MS), 0);
            xTimerReset(caress_timer, 0);
        }
    }
}

/* ============================================================================
 * SUPERVISIÓN DE MODO ESTUDIO / ESCRITORIO PC (POMODORO + PAUSA VISUAL 20 MIN)
 * ============================================================================ */

static void show_study_countdown(void)
{
    char hud[24];
    uint32_t mm = study_remaining_s / 60U;
    uint32_t ss = study_remaining_s % 60U;
    bool night_mode = robot_ai_is_night_sleep_hours();

    if (night_mode)
    {
        snprintf(hud, sizeof(hud), "%s %02lu:%02lu",
                 study_in_break ? "Pausa" : "Pomo",
                 (unsigned long)mm, (unsigned long)ss);
        /* Dejar el contador fijo en la franja; los ojos nocturnos no se modifican. */
        eyes_ui_say(hud, 0);
    }
    else
    {
        snprintf(hud, sizeof(hud), "%s %02lu:%02lu",
                 study_in_break ? "Descanso" : (study_work_mode ? "Trabajo" : "Estudio"),
                 (unsigned long)mm, (unsigned long)ss);
        eyes_ui_say(hud, 4500);
    }
}

static void sync_study_mode_with_setting(void)
{
    bool enabled = robot_settings_nvs_get(SETTINGS_KEY_POMODORO);

    if (enabled && !study_active)
    {
        focus_config_t cfg;
        web_portal_get_focus_config(&cfg);
        bool night_mode = robot_ai_is_night_sleep_hours();

        study_active = true;
        study_in_break = false;
        study_night_mode = night_mode;
        study_work_mode = cfg.work_mode;
        study_remaining_s = (uint32_t)cfg.focus_min * 60U;
        study_elapsed_focus_s = 0;

        if (!night_mode)
        {
            if (night_nod_timer)
                xTimerStop(night_nod_timer, 0);
            eyes_ui_set_drowsy(false);
            eyes_ui_set_state(EYES_STATE_CURIOUS);
            robot_ai_speak(AI_CONTEXT_STUDY_START, 3500);
        }
        else
        {
            show_study_countdown();
        }
        if (study_sec_timer)
            xTimerStart(study_sec_timer, 0);
    }
    else if (!enabled && study_active)
    {
        study_active = false;
        study_in_break = false;
        study_night_mode = false;
        if (study_sec_timer)
            xTimerStop(study_sec_timer, 0);
        eyes_ui_clear_speech();
    }
}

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
            if (cfg.eye_break_20min && study_elapsed_focus_s > 0 &&
                (study_elapsed_focus_s % 1200U) == 0 && study_remaining_s > 60)
            {
                /* `robot_ai_speak` dispara `EFFECT_EYE20_CHIME` y el aviso visual */
                if (!robot_ai_is_night_sleep_hours())
                    robot_ai_speak(AI_CONTEXT_STUDY_EYE20, 6000);
                return;
            }
        }

        if (robot_ai_is_night_sleep_hours() || (study_remaining_s % 5U) == 0)
        {
            show_study_countdown();
        }
        return;
    }

    if (!study_in_break)
    {
        study_in_break = true;
        study_remaining_s = (uint32_t)cfg.break_min * 60U;
        robot_ai_record_interaction(15, false);
        robot_ai_record_study_session();
        if (robot_ai_is_night_sleep_hours())
        {
            show_study_countdown();
        }
        else
        {
            eyes_ui_set_drowsy(false);
            eyes_ui_set_state(EYES_STATE_EXCITED);
            /* `robot_ai_speak` dispara la fanfarria `EFFECT_STUDY_ALARM` */
            robot_ai_speak(AI_CONTEXT_STUDY_DONE, 5000);
        }
        show_pending_evolution_milestone();
    }
    else
    {
        study_in_break = false;
        study_remaining_s = (uint32_t)cfg.focus_min * 60U;
        study_elapsed_focus_s = 0;
        if (robot_ai_is_night_sleep_hours())
        {
            show_study_countdown();
        }
        else
        {
            eyes_ui_set_drowsy(false);
            eyes_ui_set_state(EYES_STATE_CURIOUS);
            robot_ai_speak(AI_CONTEXT_STUDY_START, 4000);
        }
    }
}

/* ============================================================================
 * FUNCIONES AUXILIARES DE VISUALIZACIÓN Y REPOSO SEGURO
 * ============================================================================ */

static void apply_encounter_eyes(proximity_phase_t phase, bool play_sound)
{
    if (night_nod_timer)
        xTimerStop(night_nod_timer, 0);
    eyes_ui_set_drowsy(false);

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
            robot_ai_speak(AI_CONTEXT_ENCOUNTER_DETECTED, 4500);
        break;

    case PROXIMITY_PHASE_MEDIUM:
        eyes_ui_set_state(EYES_STATE_ALERT);
        if (play_sound)
            robot_ai_speak(AI_CONTEXT_ENCOUNTER_DETECTED, 4500);
        break;

    case PROXIMITY_PHASE_NEAR:
        eyes_ui_set_state(EYES_STATE_EXCITED);
        if (play_sound)
            robot_ai_speak(AI_CONTEXT_ENCOUNTER_HELLO, 4500);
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

static void sleep_worker_task(void *arg)
{
    (void)arg;
    enter_sleep_sequence();
    vTaskDelete(NULL);
}

static void sleep_delay_cb(TimerHandle_t xTimer)
{
    (void)xTimer;
    if (!is_asleep)
        return;

    if (night_nod_timer)
        xTimerStop(night_nod_timer, 0);

    robot_ai_flush_memory();
    eyes_ui_set_drowsy(false);

    if (robot_settings_nvs_get(SETTINGS_KEY_ENCOUNTER))
    {
        ESP_LOGI(TAG, "Sueño terminado -> Radar Standby (OLED apagada, ESP-NOW activo).");
        is_asleep = false;
        is_radar_standby = true;
        eyes_ui_clear_speech();
        display_sleep();
        return;
    }

    ESP_LOGI(TAG, "Sueño terminado -> Lanzando tarea de Light Sleep...");
    xTaskCreate(sleep_worker_task, "sleep_wrk", 3072, NULL, 5, NULL);
}

/**
 * @brief Ciclo vital cada 30 segundos:
 *        - Actualiza edad y autoguardado en `robot_ai`.
 *        - En horario nocturno, NO interfiere con `caress_timer` (deja que los 80 s
 *          de cabeceo se cumplan íntegros sin acortarse tras despertar).
 *        - En horario diurno, gestiona metabolismo (`energy`, `affection`, `curiosity`)
 *          y expresiones espontáneas (voz R2-D2/M-O, silbido alegre o gorjeo curioso).
 */
static void ai_heartbeat_timer_cb(TimerHandle_t xTimer)
{
    (void)xTimer;
    robot_ai_periodic_tick();

    if (is_asleep || in_hardware_sleep || is_paused)
        return;

    if (robot_settings_nvs_get(SETTINGS_KEY_ENCOUNTER) && !in_encounter_range)
    {
        band_solo_ticks++;
        if (band_solo_ticks >= BAND_IDLE_TIMEOUT_TICKS)
        {
            band_solo_ticks = 0;
            robot_settings_nvs_set(SETTINGS_KEY_ENCOUNTER, false);
            robot_network_set_enabled(false);
            ESP_LOGI(TAG, "Modo Encuentro auto-apagado tras 10 min en solitario.");
        }
    }
    else
    {
        band_solo_ticks = 0;
    }

    if (in_encounter_range || is_radar_standby)
        return;

    /* Mantener cabeceo nocturno aunque el temporizador Pomodoro siga contando en silencio. */
    if (robot_ai_is_night_sleep_hours())
    {
        if (!xTimerIsTimerActive(night_nod_timer) && !is_night_nodding_shut)
        {
            study_night_mode = study_active;
            enter_drowsy_night_phase(false);
        }
        return;
    }

    if (study_active)
    {
        if (study_night_mode)
        {
            study_night_mode = false;
            if (night_nod_timer)
                xTimerStop(night_nod_timer, 0);
            is_night_nodding_shut = false;
            eyes_ui_set_drowsy(false);
            eyes_ui_set_state(EYES_STATE_CURIOUS);
        }
        return;
    }

    /* Metabolismo diurno natural */
    energy = (energy > ENERGY_DECAY_PER_TICK)
                 ? (energy - ENERGY_DECAY_PER_TICK)
                 : 0;
    affection = (affection > 4) ? (affection - 4) : 10;
    curiosity = (uint8_t)(30 + (esp_random() % 65));

    if (energy <= 12)
    {
        ESP_LOGI(TAG, "Energía baja (%u%%) -> Ignacio se va a dormir.", energy);
        eyes_ui_set_drowsy(false);
        eyes_ui_set_state(EYES_STATE_SLEEP);
        robot_ai_speak(AI_CONTEXT_SLEEPY, 2800);

        is_asleep = true;
        if (sleep_delay_timer)
            xTimerStart(sleep_delay_timer, 0);
        return;
    }

    if (robot_ai_is_fireworks_festival())
    {
        eyes_ui_set_drowsy(false);
        eyes_ui_set_state(EYES_STATE_PARTY);
        robot_ai_speak(AI_CONTEXT_BAND_MEET, 3500);
        return;
    }

    eyes_ui_set_drowsy(false);
    eyes_state_t next_mood = (curiosity >= 55)
                                 ? robot_ai_choose_autonomous_mood()
                                 : EYES_STATE_NEUTRAL;
    eyes_ui_set_state(next_mood);

    uint32_t roll = esp_random() % 100;
    if (roll < 40)
    {
        /* Todo pensamiento autónomo que suena también muestra texto coherente con los ojos. */
        robot_ai_speak((next_mood == EYES_STATE_EXCITED)
                           ? AI_CONTEXT_CARESS_HAPPY
                           : AI_CONTEXT_IDLE_EXPLORE,
                       5000);
    }
    else if (roll < 62 && energy >= 45)
    {
        /* HAPPY queda reservado para las celebraciones únicas de evolución. */
        eyes_ui_set_state(EYES_STATE_CURIOUS);
        robot_ai_speak(AI_CONTEXT_CARESS_HAPPY, 5000);
    }
    else if (roll < 78 && next_mood == EYES_STATE_CURIOUS)
    {
        eyes_ui_set_state(EYES_STATE_CURIOUS);
        robot_ai_speak(AI_CONTEXT_IDLE_EXPLORE, 5000);
    }
}

static void caress_timeout_cb(TimerHandle_t xTimer)
{
    (void)xTimer;
    rapid_tap_streak = 0;

    if (is_asleep || in_hardware_sleep || is_paused || is_radar_standby)
        return;

    if (robot_ai_is_night_sleep_hours() && !in_encounter_range)
    {
        if (study_active)
        {
            if (!is_night_angry)
                enter_drowsy_night_phase(false);
            return;
        }

        if (is_night_angry)
        {
            enter_drowsy_night_phase(false);
            return;
        }

        if (night_nod_timer)
            xTimerStop(night_nod_timer, 0);
        night_wake_attempts = 0;
        eyes_ui_set_drowsy(false);
        eyes_ui_set_state(EYES_STATE_SLEEP);
        robot_ai_speak(AI_CONTEXT_SLEEPY, 4500);
        is_asleep = true;
        if (sleep_delay_timer)
            xTimerStart(sleep_delay_timer, 0);
        return;
    }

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

    eyes_ui_set_state((curiosity >= 55) ? robot_ai_choose_autonomous_mood() : EYES_STATE_NEUTRAL);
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
        energy = (energy < 50) ? 60 : energy;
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
        display_wake();
    }

    if (night_nod_timer)
        xTimerStop(night_nod_timer, 0);

    waiting_next_round = false;
    in_encounter_range = true;
    is_band_playing = true;
    band_solo_ticks = 0;
    current_encounter_phase = PROXIMITY_PHASE_FOUND;

    if (caress_timer)
        xTimerStop(caress_timer, 0);

    robot_ai_record_band_session();
    eyes_ui_set_drowsy(false);
    eyes_ui_set_state(EYES_STATE_PARTY);
    robot_ai_speak(AI_CONTEXT_BAND_MEET, 4000);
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
        show_pending_evolution_milestone();
    }
}

/* ============================================================================
 * GESTIÓN DE SUEÑO PROFUNDO (LIGHT SLEEP) Y DESPERTAR BLINDADO
 * ============================================================================ */

static void enter_sleep_sequence(void)
{
    ESP_LOGI(TAG, "Entrando en Light Sleep...");
    in_hardware_sleep = true;

    if (ai_heartbeat_timer)
        xTimerStop(ai_heartbeat_timer, 0);
    if (caress_timer)
        xTimerStop(caress_timer, 0);
    if (night_nod_timer)
        xTimerStop(night_nod_timer, 0);

    robot_ai_flush_memory();
    eyes_ui_clear_speech();

    if (robot_network_is_enabled())
        robot_network_set_enabled(false);

    main_set_waking_up(true);
    robot_sleep_enter(NULL);

    ESP_LOGI(TAG, "Despertando de Light Sleep -> Estabilizando hardware...");
    vTaskDelay(pdMS_TO_TICKS(350));
    display_wake();
    vTaskDelay(pdMS_TO_TICKS(150));

    app_fsm_force_eyes_state();
    vTaskDelay(pdMS_TO_TICKS(150));
    main_set_waking_up(false);

    in_hardware_sleep = false;
    is_asleep = false;
    is_radar_standby = false;
    is_band_playing = false;
    waiting_next_round = false;
    in_encounter_range = false;
    current_encounter_phase = PROXIMITY_PHASE_SOLO;
    rapid_tap_streak = 0;
    ignore_input = false;

    if (robot_ai_is_night_sleep_hours())
    {
        night_wake_attempts = 1;
        enter_drowsy_night_phase(false);
    }
    else
    {
        energy = 85;
        is_night_angry = false;
        eyes_ui_set_drowsy(false);
        eyes_ui_set_state(EYES_STATE_NEUTRAL);
    }
    if (!robot_ai_is_night_sleep_hours())
        speak_wakeup_context();
    /* En horario nocturno enter_drowsy_night_phase conserva el mensaje de sueño. */

    if (ai_heartbeat_timer)
        xTimerStart(ai_heartbeat_timer, 0);

    if (robot_settings_nvs_get(SETTINGS_KEY_ENCOUNTER))
        robot_network_set_enabled(true);
}

/* ============================================================================
 * API PÚBLICA DEL MÓDULO
 * ============================================================================ */

void robot_life_init(void)
{
    robot_ai_init();

    ai_heartbeat_timer = xTimerCreate("ai_hb", pdMS_TO_TICKS(HEARTBEAT_TICK_MS), pdTRUE, NULL, ai_heartbeat_timer_cb);
    study_sec_timer = xTimerCreate("study_sec", pdMS_TO_TICKS(1000), pdTRUE, NULL, study_sec_timer_cb);
    caress_timer = xTimerCreate("caress_timer", pdMS_TO_TICKS(REACTION_HOLD_MS), pdFALSE, NULL, caress_timeout_cb);
    night_nod_timer = xTimerCreate("night_nod", pdMS_TO_TICKS(NIGHT_NOD_DROWSY_MS), pdFALSE, NULL, night_nod_timer_cb);
    wakeup_debounce_timer = xTimerCreate("wakeup_debounce", pdMS_TO_TICKS(WAKEUP_DEBOUNCE_MS), pdFALSE, NULL, wakeup_debounce_cb);
    sleep_delay_timer = xTimerCreate("sleep_delay", pdMS_TO_TICKS(SLEEP_VISUAL_DELAY_MS), pdFALSE, NULL, sleep_delay_cb);
    evolution_flash_timer = xTimerCreate("evo_flash", pdMS_TO_TICKS(EVOLUTION_FLASH_MS), pdFALSE, NULL, evolution_flash_timeout_cb);
    circadian_timer = xTimerCreate("circadian", pdMS_TO_TICKS(CIRCADIAN_CHECK_MS), pdTRUE, NULL, circadian_timer_cb);

    circadian_mode_known = robot_time_is_synced();
    last_circadian_night = circadian_mode_known && robot_ai_is_night_sleep_hours();

    energy = 85;
    affection = 30;
    curiosity = 70;
    rapid_tap_streak = 0;
    night_wake_attempts = 0;
    is_night_angry = false;
    is_night_nodding_shut = false;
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
    if (circadian_timer)
        xTimerStart(circadian_timer, 0);

    sync_study_mode_with_setting();

    /* Si arranca dentro del horario nocturno, inicia cabeceando con "ojos chinos" */
    if (robot_ai_is_night_sleep_hours())
    {
        enter_drowsy_night_phase(false);
    }

    robot_network_set_proximity_cb(on_proximity_change);
    robot_network_set_music_start_cb(on_band_music_start);
    robot_network_set_music_stop_cb(on_band_music_stop);

    ESP_LOGI(TAG, "Lógica de vida orgánica de Ignacio iniciada.");
}

bool robot_life_process_caress(void)
{
    if (ignore_input || is_paused || in_hardware_sleep)
        return false;

    TickType_t now = xTaskGetTickCount();
    bool is_fast_tap = (last_caress_tick != 0 && (now - last_caress_tick) <= pdMS_TO_TICKS(FAST_TICKLE_WINDOW_MS));
    last_caress_tick = now;

    /* 1. Cancelar sueño previo o despertar de Radar Standby con sonido EFFECT_WAKEUP */
    if (is_asleep || is_radar_standby)
    {
        bool was_standby = is_radar_standby;
        is_asleep = false;
        is_radar_standby = false;
        if (sleep_delay_timer)
            xTimerStop(sleep_delay_timer, 0);
        if (was_standby)
            display_wake();

        if (!robot_ai_is_night_sleep_hours())
            speak_wakeup_context();

        if (robot_ai_is_night_sleep_hours())
        {
            night_wake_attempts = 1;
            enter_drowsy_night_phase(false);
        }
        else
        {
            energy = (energy < 40) ? 55 : energy;
            is_night_angry = false;
            eyes_ui_set_drowsy(false);
            eyes_ui_set_state(EYES_STATE_NEUTRAL);
        }

        ignore_input = true;
        if (wakeup_debounce_timer)
            xTimerStart(wakeup_debounce_timer, 0);
        return true;
    }

    /* 2. Comportamiento estricto en Horario Nocturno: cabeceo o gruñón breve */
    if (robot_ai_is_night_sleep_hours() && !in_encounter_range)
    {
        night_wake_attempts++;
        enter_drowsy_night_phase(night_wake_attempts >= 2);
        return true;
    }

    if (is_band_playing)
        return false;

    if (in_encounter_range)
    {
        robot_ai_record_interaction(4, is_fast_tap);
        eyes_ui_set_state(EYES_STATE_LOVE);
        robot_ai_speak(AI_CONTEXT_CARESS_LOVE, ENCOUNTER_CARESS_HOLD_MS);
        show_pending_evolution_milestone();
        if (caress_timer)
        {
            xTimerChangePeriod(caress_timer, pdMS_TO_TICKS(ENCOUNTER_CARESS_HOLD_MS), 0);
            xTimerReset(caress_timer, 0);
        }
        return true;
    }

    /* 3. Interacción diurna orgánica: actualiza vínculo en IA y afecto momentáneo */
    robot_ai_record_interaction(5, is_fast_tap);
    affection = (affection + 18 > 100) ? 100 : (affection + 18);

    if (is_fast_tap)
        rapid_tap_streak++;
    else
        rapid_tap_streak = 1;

    /* Cosquillas rápidas consecutivas -> Mareo divertido (`DIZZY`) */
    if (rapid_tap_streak >= FAST_TICKLE_TRIGGER)
    {
        rapid_tap_streak = 0;
        eyes_ui_set_state(EYES_STATE_DIZZY);
        robot_ai_speak(AI_CONTEXT_DIZZY_TICKLES, 3200);
        show_pending_evolution_milestone();

        if (caress_timer)
        {
            xTimerChangePeriod(caress_timer, pdMS_TO_TICKS(REACTION_HOLD_MS), 0);
            xTimerReset(caress_timer, 0);
        }
        return true;
    }

    /* Si ya tiene poca energía (<= 35) y recibe mimos suaves, se arrulla y duerme */
    if (energy <= 35 && !is_fast_tap && (esp_random() % 100) < 60)
    {
        eyes_ui_set_state(EYES_STATE_SLEEP);
        robot_ai_speak(AI_CONTEXT_SLEEPY, 2600);
        show_pending_evolution_milestone();
        is_asleep = true;
        if (caress_timer)
            xTimerStop(caress_timer, 0);
        if (sleep_delay_timer)
            xTimerStart(sleep_delay_timer, 0);
        return true;
    }

    /* Reacción afectiva probabilística según Afecto + Nivel de Vínculo */
    uint8_t lvl = robot_ai_get_level();
    uint8_t love_chance = (uint8_t)(affection / 2 + lvl * 8 +
                                    (robot_ai_is_tender_personality() ? 15 : 0));
    if (love_chance > 95)
        love_chance = 95;

    if (affection >= 65 && (esp_random() % 100) < love_chance)
    {
        eyes_ui_set_state(EYES_STATE_LOVE);
        robot_ai_speak(AI_CONTEXT_CARESS_LOVE, 3200);
    }
    else
    {
        /* HAPPY se reserva al hito; una caricia normal da curiosidad positiva. */
        eyes_ui_set_state(EYES_STATE_CURIOUS);
        robot_ai_speak(AI_CONTEXT_CARESS_HAPPY, 2800);
    }
    show_pending_evolution_milestone();

    if (caress_timer)
    {
        xTimerChangePeriod(caress_timer, pdMS_TO_TICKS(REACTION_HOLD_MS), 0);
        xTimerReset(caress_timer, 0);
    }
    return true;
}

void robot_life_pause(void)
{
    is_paused = true;
    is_asleep = false;
    is_night_angry = false;
    is_night_nodding_shut = false;
    eyes_ui_set_drowsy(false);
    if (sleep_delay_timer)
        xTimerStop(sleep_delay_timer, 0);
    if (night_nod_timer)
        xTimerStop(night_nod_timer, 0);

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
    rapid_tap_streak = 0;
}

void robot_life_resume(void)
{
    is_paused = false;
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

    if (robot_ai_is_night_sleep_hours())
    {
        enter_drowsy_night_phase(false);
    }
    else
    {
        eyes_ui_set_drowsy(false);
        eyes_ui_set_state(study_active ? EYES_STATE_CURIOUS : EYES_STATE_NEUTRAL);
    }
}

void robot_life_wakeup(void)
{
    is_asleep = false;
    is_night_angry = false;
    is_night_nodding_shut = false;
    eyes_ui_set_drowsy(false);
    if (sleep_delay_timer)
        xTimerStop(sleep_delay_timer, 0);
    if (night_nod_timer)
        xTimerStop(night_nod_timer, 0);
    if (is_radar_standby)
    {
        is_radar_standby = false;
        display_wake();
    }
    energy = 85;
    eyes_ui_set_state(EYES_STATE_NEUTRAL);
    rapid_tap_streak = 0;
    night_wake_attempts = 0;
    is_band_playing = false;
    waiting_next_round = false;
    in_encounter_range = false;
    current_encounter_phase = PROXIMITY_PHASE_SOLO;
    if (robot_settings_nvs_get(SETTINGS_KEY_ENCOUNTER))
        robot_network_set_enabled(true);
}
