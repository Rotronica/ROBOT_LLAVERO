/**
 * @file robot_sleep.c
 * @brief Gestión de bajo consumo mediante Light Sleep y despertar por sensor táctil (GPIO 10).
 *
 * MANTENIMIENTO:
 * - Antes de entrar a `esp_light_sleep_start()`, se detiene el módem Wi-Fi (`esp_wifi_stop()`)
 *   para ahorrar corriente y evitar que el periférico RF quede bloqueado al despertar.
 * - Al despertar, se reactiva el Wi-Fi (`esp_wifi_start()`) y se restaura el canal fijo
 *   (Canal 1) para que ESP-NOW vuelva a operar de inmediato.
 */

#include "robot_sleep.h"
#include "display.h"
#include "esp_log.h"
#include "esp_sleep.h"
#include "esp_wifi.h"
#include "driver/gpio.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

static const char *TAG = "ROBOT_SLEEP";

bool robot_sleep_enter(robot_sleep_wakeup_cb_t wakeup_cb)
{
    ESP_LOGI(TAG, "Preparando para dormir...");

    /* 1. Apagar pantalla OLED */
    display_sleep();

    /* 2. Detener módem Wi-Fi para ahorrar energía y evitar bloqueo RF en Light Sleep */
    esp_wifi_stop();

    /* 3. Configurar GPIO para despertar por nivel alto (sensor capacitivo) */
    gpio_config_t io_conf = {
        .pin_bit_mask = (1ULL << BUTTON_TOUCH),
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_DISABLE,
        .pull_down_en = GPIO_PULLDOWN_ENABLE,
        .intr_type = GPIO_INTR_DISABLE,
    };
    gpio_config(&io_conf);
    gpio_wakeup_enable(BUTTON_TOUCH, GPIO_INTR_HIGH_LEVEL);
    esp_sleep_enable_gpio_wakeup();

    /* 4. Esperar a que el pulsador se suelte antes de entrar en reposo */
    int retries = 0;
    while (gpio_get_level(BUTTON_TOUCH) == 1 && retries < 50)
    {
        vTaskDelay(pdMS_TO_TICKS(10));
        retries++;
    }
    vTaskDelay(pdMS_TO_TICKS(100));

    ESP_LOGI(TAG, "Durmiendo (Light Sleep)...");
    esp_light_sleep_start();

    /* ================= DESPIERTA ================= */
    ESP_LOGI(TAG, "Despertando...");

    /* 5. Reactivar módem Wi-Fi y restaurar el canal 1 usado por ESP-NOW */
    esp_wifi_start();
    esp_wifi_set_ps(WIFI_PS_NONE);
    esp_wifi_set_max_tx_power(44);
    esp_wifi_set_channel(1, WIFI_SECOND_CHAN_NONE);

    /* 6. Encender pantalla OLED */
    display_wake();
    vTaskDelay(pdMS_TO_TICKS(300));

    /* 7. Ejecutar callback opcional de despertar */
    if (wakeup_cb)
    {
        wakeup_cb();
    }

    return true;
}
