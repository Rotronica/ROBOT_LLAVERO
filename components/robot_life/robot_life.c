#include <stdint.h>
#include "robot_life.h"
#include "eyes_ui.h"
#include "robot_sleep.h"
#include "app_fsm.h"     // Para app_fsm_force_eyes_state()
#include "robot_audio.h" // Para reproducir efectos de sonido
#include "robot_network.h"
#include "robot_settings_nvs.h"

#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/timers.h"

static const char *TAG = "ROBOT_LIFE";

#define TIME_TO_SAD_MS 15000
#define TIME_TO_SLEEP_MS 15000
#define HAPPY_HOLD_MS 3000
#define CARESS_LOVE_THRESHOLD 4
#define CARESS_SLEEP_THRESHOLD 5
#define WAKEUP_DEBOUNCE_MS 500
#define SLEEP_VISUAL_DELAY_MS 3000

static uint8_t caress_count = 0;
static bool is_asleep = false;
static bool ignore_input = false;
static bool is_paused = false;
static bool in_encounter_range = false; // True mientras perciba otros robots
static bool is_band_playing = false;

static TimerHandle_t tamagotchi_timer = NULL;
static TimerHandle_t caress_timer = NULL;
static TimerHandle_t wakeup_debounce_timer = NULL;
static TimerHandle_t sleep_delay_timer = NULL;

static void enter_sleep_sequence(void);
extern void main_set_waking_up(bool waking_up);

extern void robot_network_set_music_start_cb(void (*cb)(uint8_t song_index, uint8_t assigned_role));
extern void robot_network_set_music_stop_cb(void (*cb)(void));

static void reset_tamagotchi_timer(void)
{
    if (tamagotchi_timer != NULL && !in_encounter_range && !is_paused && !is_asleep)
    {
        xTimerChangePeriod(tamagotchi_timer, pdMS_TO_TICKS(TIME_TO_SAD_MS), 0);
        xTimerReset(tamagotchi_timer, 0);
    }
}

static void wakeup_debounce_cb(TimerHandle_t xTimer)
{
    (void)xTimer;
    ignore_input = false;
    ESP_LOGI(TAG, "Debounce terminado. Aceptando toques.");
}

static void sleep_delay_cb(TimerHandle_t xTimer)
{
    (void)xTimer;
    ESP_LOGI(TAG, "Animación de sueño terminada. Apagando y durmiendo...");
    enter_sleep_sequence();
}

static void tamagotchi_timer_cb(TimerHandle_t xTimer)
{
    (void)xTimer;
    // Si está dormido, pausado o percibiendo otros robots, el Tamagotchi no actúa
    if (is_asleep || is_paused || in_encounter_range)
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

static void caress_timeout_cb(TimerHandle_t xTimer)
{
    (void)xTimer;
    caress_count = 0;
    if (!is_asleep && !is_paused && !in_encounter_range)
    {
        if (eyes_ui_get_state() != EYES_STATE_SAD)
        {
            eyes_ui_set_state(EYES_STATE_NEUTRAL);
            robot_audio_play_effect(EFFECT_NEUTRAL);
        }
    }
}

/* ============================================================
 * CALLBACKS DE PROXIMIDAD Y BANDA SINCRONIZADA
 * ============================================================ */
static void on_proximity_change(proximity_phase_t phase)
{
    if (is_asleep || is_paused)
        return;
    if (!robot_settings_nvs_get(SETTINGS_KEY_ENCOUNTER))
        return;

    if (phase == PROXIMITY_PHASE_SOLO)
    {
        // Sale de rango: reanuda la vida Tamagotchi
        in_encounter_range = false;
        is_band_playing = false;
        caress_count = 0;

        eyes_ui_set_state(EYES_STATE_NEUTRAL);
        reset_tamagotchi_timer();
        ESP_LOGI(TAG, "Fuera de rango (SOLO) -> Tamagotchi reanudado.");
        return;
    }

    // Entra o permanece en rango de percepción: congela el Tamagotchi
    if (!in_encounter_range)
    {
        in_encounter_range = true;
        if (tamagotchi_timer)
            xTimerStop(tamagotchi_timer, 0);
        if (caress_timer)
            xTimerStop(caress_timer, 0);
        ESP_LOGI(TAG, "Robots percibidos -> Tamagotchi pausado.");
    }

    switch (phase)
    {
    case PROXIMITY_PHASE_FAR:
        eyes_ui_set_state(EYES_STATE_CURIOUS);
        if (!is_band_playing)
            robot_audio_play_effect(EFFECT_HAPPY_1);
        break;
    case PROXIMITY_PHASE_MEDIUM:
        eyes_ui_set_state(EYES_STATE_HAPPY);
        if (!is_band_playing)
            robot_audio_play_effect(EFFECT_HAPPY_2);
        break;
    case PROXIMITY_PHASE_NEAR:
        eyes_ui_set_state(EYES_STATE_DIZZY);
        if (!is_band_playing)
            robot_audio_play_effect(EFFECT_DIZZY);
        break;
    case PROXIMITY_PHASE_FOUND:
        eyes_ui_set_state(EYES_STATE_LOVE);
        break;
    default:
        break;
    }
}

static void on_band_music_start(uint8_t song_index, uint8_t assigned_role)
{
    if (is_asleep || is_paused)
        return;
    if (!robot_settings_nvs_get(SETTINGS_KEY_ENCOUNTER))
        return;

    in_encounter_range = true;
    is_band_playing = true;
    if (tamagotchi_timer)
        xTimerStop(tamagotchi_timer, 0);

    eyes_ui_set_state(EYES_STATE_LOVE);
    ESP_LOGI(TAG, "¡Tocando banda sincronizada! Rol=%d, Cancion=%d", assigned_role, song_index);

    robot_audio_play_diablada(song_index);
    // Llama a la nueva función multivoz
    robot_audio_play_band(song_index, assigned_role);
}

static void on_band_music_stop(void)
{
    is_band_playing = false;
    if (!is_asleep && !is_paused)
    {
        // Si aún sigue percibiendo robots cerca, mantiene ojos felices; si no, vuelve a neutral
        eyes_ui_set_state(in_encounter_range ? EYES_STATE_HAPPY : EYES_STATE_NEUTRAL);
    }
}

/* ============================================================
 * SECUENCIA DE SUEÑO
 * ============================================================ */
static void enter_sleep_sequence(void)
{
    ESP_LOGI(TAG, "Iniciando secuencia de sueño...");
    main_set_waking_up(true);
    robot_sleep_enter(NULL);

    ESP_LOGI(TAG, "Despertando, forzando estado a OJOS");
    app_fsm_force_eyes_state();
    robot_audio_play_effect(EFFECT_WAKEUP);

    vTaskDelay(pdMS_TO_TICKS(500));
    main_set_waking_up(false);

    is_asleep = false;
    is_band_playing = false;
    in_encounter_range = false;
    caress_count = 0;
    eyes_ui_set_state(EYES_STATE_NEUTRAL);
    ignore_input = true;
    if (wakeup_debounce_timer)
        xTimerStart(wakeup_debounce_timer, 0);
    reset_tamagotchi_timer();
}

/* ============================================================
 * API PÚBLICA
 * ============================================================ */
void robot_life_init(void)
{
    tamagotchi_timer = xTimerCreate("tama_timer", pdMS_TO_TICKS(TIME_TO_SAD_MS), pdFALSE, (void *)0, tamagotchi_timer_cb);
    caress_timer = xTimerCreate("caress_timer", pdMS_TO_TICKS(HAPPY_HOLD_MS), pdFALSE, (void *)0, caress_timeout_cb);
    wakeup_debounce_timer = xTimerCreate("wakeup_debounce", pdMS_TO_TICKS(WAKEUP_DEBOUNCE_MS), pdFALSE, (void *)0, wakeup_debounce_cb);
    sleep_delay_timer = xTimerCreate("sleep_delay", pdMS_TO_TICKS(SLEEP_VISUAL_DELAY_MS), pdFALSE, (void *)0, sleep_delay_cb);

    caress_count = 0;
    is_asleep = false;
    ignore_input = false;
    is_paused = false;
    in_encounter_range = false;
    is_band_playing = false;

    reset_tamagotchi_timer();

    robot_network_set_proximity_cb(on_proximity_change);
    robot_network_set_music_start_cb(on_band_music_start);
    robot_network_set_music_stop_cb(on_band_music_stop);

    ESP_LOGI(TAG, "Lógica de vida iniciada.");
}

bool robot_life_process_caress(void)
{
    if (ignore_input || is_asleep || is_paused)
        return false;

    // Si está en medio de un encuentro con otros robots, solo reacciona con ojos de cariño sin activar sueño
    if (in_encounter_range)
    {
        eyes_ui_set_state(EYES_STATE_LOVE);
        robot_audio_play_effect(EFFECT_HAPPY_1);
        return true;
    }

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
        xTimerReset(caress_timer, 0);
    return true;
}

void robot_life_pause(void)
{
    is_paused = true;
    is_band_playing = false;
    xTimerStop(tamagotchi_timer, 0);
    xTimerStop(caress_timer, 0);
    caress_count = 0;
    ESP_LOGI(TAG, "Lógica de vida pausada. Caricias reseteadas.");
}

void robot_life_resume(void)
{
    is_paused = false;
    if (!in_encounter_range)
    {
        reset_tamagotchi_timer();
    }
}

void robot_life_wakeup(void)
{
    eyes_ui_set_state(EYES_STATE_NEUTRAL);
    caress_count = 0;
    is_band_playing = false;
    in_encounter_range = false;
    reset_tamagotchi_timer();
    ESP_LOGI(TAG, "Lógica de vida despertada. Caricias reseteadas.");
}
