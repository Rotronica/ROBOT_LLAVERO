#include "robot_life.h"
#include "eyes_ui.h"
#include "robot_sleep.h"
#include "app_fsm.h"     // <-- AÑADIR ESTO
#include "robot_audio.h" // Añadir al principio

#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/timers.h"

static const char *TAG = "ROBOT_LIFE";

#define TIME_TO_SAD_MS 15000
#define TIME_TO_SLEEP_MS 15000
#define HAPPY_HOLD_MS 3000
#define CARESS_LOVE_THRESHOLD 3
#define CARESS_SLEEP_THRESHOLD 5
#define WAKEUP_DEBOUNCE_MS 500
#define SLEEP_VISUAL_DELAY_MS 3000

static int caress_count = 0;
static bool is_asleep = false;
static bool ignore_input = false;
static bool is_paused = false;

static TimerHandle_t tamagotchi_timer = NULL;
static TimerHandle_t caress_timer = NULL;
static TimerHandle_t wakeup_debounce_timer = NULL;
static TimerHandle_t sleep_delay_timer = NULL;

static void enter_sleep_sequence(void);
// Declarar la función de main.c
extern void main_set_waking_up(bool waking_up);

static void wakeup_debounce_cb(TimerHandle_t xTimer)
{
    ignore_input = false;
    ESP_LOGI(TAG, "Debounce terminado. Aceptando toques.");
}

static void sleep_delay_cb(TimerHandle_t xTimer)
{
    ESP_LOGI(TAG, "Animación de sueño terminada. Apagando y durmiendo...");
    enter_sleep_sequence();
}

static void tamagotchi_timer_cb(TimerHandle_t xTimer)
{
    if (is_asleep || is_paused)
        return;

    if (eyes_ui_get_state() == EYES_STATE_SAD)
    {
        ESP_LOGI(TAG, "Mucho tiempo sin cariño. Durmiendo automáticamente...");
        eyes_ui_set_state(EYES_STATE_SLEEP);

        robot_audio_play_effect(EFFECT_SLEEP); // Sonido de Zzz al dormirse solo

        is_asleep = true;
        if (sleep_delay_timer)
            xTimerStart(sleep_delay_timer, 0);
    }
    else
    {
        ESP_LOGI(TAG, "Nadie me acaricia. Me pongo triste.");
        eyes_ui_set_state(EYES_STATE_SAD);

        robot_audio_play_effect(EFFECT_CRY); // <-- SONIDO DE LLORIQUEAR

        xTimerChangePeriod(tamagotchi_timer, pdMS_TO_TICKS(TIME_TO_SLEEP_MS), 0);
        xTimerReset(tamagotchi_timer, 0);
    }
}

static void caress_timeout_cb(TimerHandle_t xTimer)
{
    caress_count = 0;
    if (!is_asleep && !is_paused)
    {
        if (eyes_ui_get_state() != EYES_STATE_SAD)
        {
            eyes_ui_set_state(EYES_STATE_NEUTRAL);
            robot_audio_play_effect(EFFECT_NEUTRAL); // <-- Sonido al volver a neutral
        }
    }
}

static void reset_tamagotchi_timer(void)
{
    if (tamagotchi_timer != NULL)
    {
        xTimerChangePeriod(tamagotchi_timer, pdMS_TO_TICKS(TIME_TO_SAD_MS), 0);
        xTimerReset(tamagotchi_timer, 0);
    }
}

static void enter_sleep_sequence(void)
{
    ESP_LOGI(TAG, "Iniciando secuencia de sueño...");

    // 1. Bloquear botón ANTES de dormir
    extern void main_set_waking_up(bool waking_up);
    main_set_waking_up(true);

    // 2. Dormir (pasando NULL como callback, o uno si lo necesitas)
    robot_sleep_enter(NULL); // <-- CORREGIDO

    // 3. Al despertar, forzar estado a ojos
    ESP_LOGI(TAG, "Despertando, forzando estado a OJOS");
    app_fsm_force_eyes_state(); // <-- Ahora sí está declarada
    // --- SONIDO AL DESPERTAR ---
    robot_audio_play_effect(EFFECT_WAKEUP);

    // 4. Desbloquear botón después de un breve delay
    vTaskDelay(pdMS_TO_TICKS(500));
    main_set_waking_up(false);

    // 5. Restaurar estado de vida
    is_asleep = false;
    caress_count = 0;
    eyes_ui_set_state(EYES_STATE_NEUTRAL);
    ignore_input = true;
    if (wakeup_debounce_timer)
        xTimerStart(wakeup_debounce_timer, 0);
    reset_tamagotchi_timer();
}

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

    reset_tamagotchi_timer();
    ESP_LOGI(TAG, "Lógica de vida iniciada.");
}

bool robot_life_process_caress(void)
{
    if (ignore_input || is_asleep || is_paused)
        return false;

    caress_count++;
    ESP_LOGI(TAG, "Caricia. Total: %d", caress_count);

    if (caress_count >= CARESS_SLEEP_THRESHOLD)
    {
        ESP_LOGI(TAG, "Orden de dormir (5 toques).");
        eyes_ui_set_state(EYES_STATE_SLEEP);
        is_asleep = true;
        xTimerStop(tamagotchi_timer, 0);
        xTimerStop(caress_timer, 0);
        if (sleep_delay_timer)
            xTimerStart(sleep_delay_timer, 0);

        robot_audio_play_effect(EFFECT_SLEEP); // Sonido de Zzz al irse a dormir
        return true;
    }

    if (caress_count >= CARESS_LOVE_THRESHOLD)
    {
        eyes_ui_set_state(EYES_STATE_LOVE);
        robot_audio_play_effect(EFFECT_LOVE); // Sonido de amor
    }
    else
    {
        eyes_ui_set_state(EYES_STATE_HAPPY);
        robot_audio_play_effect(EFFECT_HAPPY); // Sonido de felicidad
    }
    reset_tamagotchi_timer();
    if (caress_timer)
        xTimerReset(caress_timer, 0);
    return true;
}

void robot_life_pause(void)
{
    is_paused = true;
    xTimerStop(tamagotchi_timer, 0);
    xTimerStop(caress_timer, 0);
}

void robot_life_resume(void)
{
    is_paused = false;
    reset_tamagotchi_timer();
}

void robot_life_wakeup(void)
{
    eyes_ui_set_state(EYES_STATE_NEUTRAL);
    reset_tamagotchi_timer();
}