/**
 * @file sound_engine.c
 * @brief Implementación del motor de audio basado en periférico LEDC y FreeRTOS.
 *
 * MANTENIMIENTO:
 * - Utiliza `vTaskDelayUntil()` para mantener una cadencia absoluta y evitar que
 *   las interrupciones de Wi-Fi o refresco OLED acumulen desfase entre robots.
 * - Al finalizar naturalmente una secuencia, notifica a `robot_network` mediante
 *   `robot_network_notify_song_finished()` para permitir el bucle continuo en banda.
 */

#include "sound_engine.h"
#include "driver/ledc.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"

#define BUZZER_GPIO 4                 /**< Pin GPIO conectado al buzzer pasivo */
#define LEDC_TIMER LEDC_TIMER_0       /**< Temporizador hardware LEDC */
#define LEDC_CHANNEL LEDC_CHANNEL_0   /**< Canal PWM LEDC */
#define LEDC_MODE LEDC_LOW_SPEED_MODE /**< Modo de velocidad (compatible con ESP32-C3) */

static const char *TAG = "SOUND_ENGINE";

static TaskHandle_t sound_task = NULL;           /**< Handle de la tarea de reproducción activa */
static volatile bool is_playing = false;         /**< Bandera de estado de reproducción */
static const sound_note_t *current_notes = NULL; /**< Puntero a la partitura actual */
static size_t current_count = 0;                 /**< Total de notas de la partitura actual */

/* Notificación externa hacia robot_network cuando concluye la melodía completa */
extern void robot_network_notify_song_finished(void);

/**
 * @brief Tarea FreeRTOS que recorre el arreglo de notas con temporización absoluta.
 */
static void sound_task_fn(void *arg)
{
    (void)arg;
    TickType_t last_wake_time = xTaskGetTickCount();

    for (size_t i = 0; i < current_count; i++)
    {
        if (current_notes[i].freq == 0)
        {
            /* Silencio: ciclo de trabajo a 0% */
            ledc_set_duty(LEDC_MODE, LEDC_CHANNEL, 0);
            ledc_update_duty(LEDC_MODE, LEDC_CHANNEL);
        }
        else
        {
            /* Nota activa: ajusta frecuencia y aplica onda cuadrada (50% duty = 512/1024) */
            ledc_set_freq(LEDC_MODE, LEDC_TIMER, current_notes[i].freq);
            ledc_set_duty(LEDC_MODE, LEDC_CHANNEL, 512);
            ledc_update_duty(LEDC_MODE, LEDC_CHANNEL);
        }

        TickType_t ticks = pdMS_TO_TICKS(current_notes[i].duration);
        if (ticks > 0)
        {
            vTaskDelayUntil(&last_wake_time, ticks);
        }
    }

    /* Silenciar buzzer al completar la partitura */
    ledc_set_duty(LEDC_MODE, LEDC_CHANNEL, 0);
    ledc_update_duty(LEDC_MODE, LEDC_CHANNEL);

    is_playing = false;
    sound_task = NULL;

    /* Avisar a la red ESP-NOW que terminó la pista para habilitar repetición continua */
    robot_network_notify_song_finished();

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
