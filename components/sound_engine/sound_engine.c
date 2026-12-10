#include "sound_engine.h"
#include "driver/ledc.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"

#define BUZZER_GPIO 4 // Ajusta a tu pin
#define LEDC_TIMER LEDC_TIMER_0
#define LEDC_CHANNEL LEDC_CHANNEL_0
#define LEDC_MODE LEDC_LOW_SPEED_MODE

static const char *TAG = "SOUND_ENGINE";
static TaskHandle_t sound_task = NULL;
static bool is_playing = false;

// Variables globales para pasar la melodía a la tarea
static const sound_note_t *current_notes = NULL;
static size_t current_count = 0;

static void sound_task_fn(void *arg)
{
    for (size_t i = 0; i < current_count; i++)
    {
        if (current_notes[i].freq == 0)
        {
            // Silencio
            ledc_set_duty(LEDC_MODE, LEDC_CHANNEL, 0);
            ledc_update_duty(LEDC_MODE, LEDC_CHANNEL);
        }
        else
        {
            ledc_set_freq(LEDC_MODE, LEDC_TIMER, current_notes[i].freq);
            ledc_set_duty(LEDC_MODE, LEDC_CHANNEL, 512); // 50%
            ledc_update_duty(LEDC_MODE, LEDC_CHANNEL);
        }
        vTaskDelay(pdMS_TO_TICKS(current_notes[i].duration));
    }

    // Apagar buzzer
    ledc_set_duty(LEDC_MODE, LEDC_CHANNEL, 0);
    ledc_update_duty(LEDC_MODE, LEDC_CHANNEL);

    is_playing = false;
    sound_task = NULL;
    vTaskDelete(NULL);
}

void sound_engine_init(void)
{
    ledc_timer_config_t timer_cfg = {
        .speed_mode = LEDC_MODE,
        .timer_num = LEDC_TIMER,
        .freq_hz = 1000,
        .duty_resolution = LEDC_TIMER_10_BIT,
        .clk_cfg = LEDC_AUTO_CLK};
    ledc_timer_config(&timer_cfg);

    ledc_channel_config_t ch_cfg = {
        .gpio_num = BUZZER_GPIO,
        .speed_mode = LEDC_MODE,
        .channel = LEDC_CHANNEL,
        .timer_sel = LEDC_TIMER,
        .duty = 0,
        .hpoint = 0};
    ledc_channel_config(&ch_cfg);
    ESP_LOGI(TAG, "Motor de sonido inicializado");
}

void sound_engine_play(const sound_note_t *notes, size_t count)
{
    if (is_playing)
    {
        sound_engine_stop();
    }

    current_notes = notes;
    current_count = count;
    is_playing = true;

    xTaskCreate(sound_task_fn, "sound_task", 2048, NULL, 5, &sound_task);
}

void sound_engine_stop(void)
{
    if (sound_task)
    {
        vTaskDelete(sound_task);
        sound_task = NULL;
    }
    ledc_set_duty(LEDC_MODE, LEDC_CHANNEL, 0);
    ledc_update_duty(LEDC_MODE, LEDC_CHANNEL);
    is_playing = false;
}

bool sound_engine_is_playing(void)
{
    return is_playing;
}