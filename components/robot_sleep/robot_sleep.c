#include "robot_sleep.h"
#include "display.h"
#include "esp_log.h"
#include "esp_sleep.h"
#include "driver/gpio.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

static const char *TAG = "ROBOT_SLEEP";

bool robot_sleep_enter(robot_sleep_wakeup_cb_t wakeup_cb)
{
    ESP_LOGI(TAG, "Preparando para dormir...");

    // 1. Apagar pantalla
    display_sleep();

    // 2. Configurar GPIO para despertar (pulsador a GND)
    gpio_config_t io_conf = {
        .pin_bit_mask = (1ULL << BUTTON_TOUCH),
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_DISABLE,
        .pull_down_en = GPIO_PULLDOWN_ENABLE,
        .intr_type = GPIO_INTR_DISABLE,
    };
    gpio_config(&io_conf);
    // gpio_wakeup_enable(BUTTON_TOUCH, GPIO_INTR_LOW_LEVEL);
    gpio_wakeup_enable(BUTTON_TOUCH, GPIO_INTR_HIGH_LEVEL);
    esp_sleep_enable_gpio_wakeup();

    // 3. Esperar a que el pulsador se suelte
    int retries = 0;
    while (gpio_get_level(BUTTON_TOUCH) == 1 && retries < 50)
    {
        vTaskDelay(pdMS_TO_TICKS(10));
        retries++;
    }
    vTaskDelay(pdMS_TO_TICKS(100));

    ESP_LOGI(TAG, "Durmiendo...");
    esp_light_sleep_start();

    // --- DESPIERTA ---
    ESP_LOGI(TAG, "Despertando...");
    display_wake();
    vTaskDelay(pdMS_TO_TICKS(300));

    // 4. Llamar al callback si existe
    if (wakeup_cb)
    {
        wakeup_cb();
    }

    return true;
}