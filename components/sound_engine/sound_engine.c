/**
 * @file sound_engine.c
 * @brief Worker de reproducción PWM protegido frente a reemplazos concurrentes.
 */

#include "sound_engine.h"
#include "driver/ledc.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/semphr.h"
#include "esp_log.h"
#include <string.h>

#define BUZZER_GPIO 4
#define LEDC_TIMER LEDC_TIMER_0
#define LEDC_CHANNEL LEDC_CHANNEL_0
#define LEDC_MODE LEDC_LOW_SPEED_MODE
#define SOUND_MAX_NOTES 256

static const char *TAG = "SOUND_ENGINE";
static TaskHandle_t sound_task;
static SemaphoreHandle_t playback_mutex;
static sound_note_t playback_notes[SOUND_MAX_NOTES];
static size_t playback_count;
static uint32_t playback_generation;
static bool is_playing;
static bool notify_network_on_completion;

extern void robot_network_notify_song_finished(void);

/** Retoma inmediatamente con la orden current cuando una partitura se reemplaza. */
static void sound_task_fn(void *arg)
{
    (void)arg;
    for (;;)
    {
        uint32_t ignored = 0;
        (void)xTaskNotifyWait(0, UINT32_MAX, &ignored, portMAX_DELAY);

        for (;;)
        {
            xSemaphoreTake(playback_mutex, portMAX_DELAY);
            uint32_t generation = playback_generation;
            size_t count = playback_count;
            xSemaphoreGive(playback_mutex);
            if (count == 0)
                break;

            bool completed = true;
            for (size_t i = 0; i < count; ++i)
            {
                xSemaphoreTake(playback_mutex, portMAX_DELAY);
                bool superseded = generation != playback_generation;
                sound_note_t note = {0, 0};
                if (!superseded)
                    note = playback_notes[i];
                xSemaphoreGive(playback_mutex);
                if (superseded)
                {
                    completed = false;
                    break;
                }

                if (note.freq == 0)
                    (void)ledc_set_duty(LEDC_MODE, LEDC_CHANNEL, 0);
                else
                {
                    (void)ledc_set_freq(LEDC_MODE, LEDC_TIMER, note.freq);
                    (void)ledc_set_duty(LEDC_MODE, LEDC_CHANNEL, 512);
                }
                (void)ledc_update_duty(LEDC_MODE, LEDC_CHANNEL);

                uint32_t notification = 0;
                TickType_t wait_ticks = pdMS_TO_TICKS(note.duration);
                if (wait_ticks > 0 &&
                    xTaskNotifyWait(0, UINT32_MAX, &notification, wait_ticks) == pdTRUE)
                {
                    completed = false;
                    break;
                }
            }

            (void)ledc_set_duty(LEDC_MODE, LEDC_CHANNEL, 0);
            (void)ledc_update_duty(LEDC_MODE, LEDC_CHANNEL);
            xSemaphoreTake(playback_mutex, portMAX_DELAY);
            bool generation_changed = generation != playback_generation;
            bool notify_network = completed && !generation_changed && is_playing &&
                                  notify_network_on_completion;
            if (!generation_changed)
                is_playing = false;
            xSemaphoreGive(playback_mutex);

            if (generation_changed)
                continue;
            if (notify_network)
                robot_network_notify_song_finished();
            break;
        }
    }
}

void sound_engine_init(void)
{
    if (!playback_mutex)
        playback_mutex = xSemaphoreCreateMutex();

    ledc_timer_config_t timer_cfg = {
        .speed_mode = LEDC_MODE,
        .timer_num = LEDC_TIMER,
        .freq_hz = 1000,
        .duty_resolution = LEDC_TIMER_10_BIT,
        .clk_cfg = LEDC_AUTO_CLK};
    (void)ledc_timer_config(&timer_cfg);

    ledc_channel_config_t ch_cfg = {
        .gpio_num = BUZZER_GPIO,
        .speed_mode = LEDC_MODE,
        .channel = LEDC_CHANNEL,
        .timer_sel = LEDC_TIMER,
        .duty = 0,
        .hpoint = 0};
    (void)ledc_channel_config(&ch_cfg);

    if (playback_mutex && !sound_task &&
        xTaskCreate(sound_task_fn, "sound_task", 3072, NULL, 5, &sound_task) != pdPASS)
    {
        sound_task = NULL;
        ESP_LOGE(TAG, "No se pudo crear el worker del buzzer");
    }
    ESP_LOGI(TAG, "Motor de sonido inicializado");
}

void sound_engine_play(const sound_note_t *notes, size_t count)
{
    sound_engine_play_managed(notes, count, false);
}

void sound_engine_play_managed(const sound_note_t *notes, size_t count, bool notify_network)
{
    if (!notes || count == 0 || !playback_mutex || !sound_task)
        return;
    if (count > SOUND_MAX_NOTES)
        count = SOUND_MAX_NOTES;

    xSemaphoreTake(playback_mutex, portMAX_DELAY);
    memcpy(playback_notes, notes, count * sizeof(*notes));
    playback_count = count;
    playback_generation++;
    is_playing = true;
    notify_network_on_completion = notify_network;
    xSemaphoreGive(playback_mutex);
    (void)xTaskNotify(sound_task, 1, eSetValueWithOverwrite);
}

void sound_engine_stop(void)
{
    if (!playback_mutex)
        return;
    xSemaphoreTake(playback_mutex, portMAX_DELAY);
    playback_generation++;
    playback_count = 0;
    is_playing = false;
    notify_network_on_completion = false;
    xSemaphoreGive(playback_mutex);
    if (sound_task)
        (void)xTaskNotify(sound_task, 1, eSetValueWithOverwrite);
}

bool sound_engine_is_playing(void)
{
    if (!playback_mutex)
        return false;
    xSemaphoreTake(playback_mutex, portMAX_DELAY);
    bool playing = is_playing;
    xSemaphoreGive(playback_mutex);
    return playing;
}
