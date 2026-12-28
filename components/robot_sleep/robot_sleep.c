/**
 * @file robot_sleep.c
 * @brief Gestión de bajo consumo mediante Light Sleep y despertar por sensor táctil (GPIO 10).
 *
 * MANTENIMIENTO:
 * - No llama a `gpio_config()` sobre `BUTTON_TOUCH` para no pisar la configuración
 *   del driver `iot_button` ni activar resistencias pull-down que atenúen el TTP223.
 * - Habilita `gpio_wakeup_enable()` antes de dormir y lo deshabilita al despertar.
 * - Detiene el módem Wi-Fi antes de `esp_light_sleep_start()` y lo restaura en Canal 1
 *   al despertar para mantener compatibilidad total con ESP-NOW.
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

    /* 3. Esperar a que el sensor táctil esté en reposo (LOW) antes de dormir */
    int retries = 0;
    while (gpio_get_level(BUTTON_TOUCH) == 1 && retries < 80)
    {
        vTaskDelay(pdMS_TO_TICKS(10));
        retries++;
    }
    vTaskDelay(pdMS_TO_TICKS(80));

    /* 4. Habilitar despertar por nivel alto sin alterar la configuración de iot_button */
    gpio_wakeup_enable(BUTTON_TOUCH, GPIO_INTR_HIGH_LEVEL);
    esp_sleep_enable_gpio_wakeup();

    ESP_LOGI(TAG, "Durmiendo (Light Sleep)...");
    esp_light_sleep_start();

    /* ================= DESPIERTA ================= */
    gpio_wakeup_disable(BUTTON_TOUCH);
    esp_sleep_disable_wakeup_source(ESP_SLEEP_WAKEUP_GPIO);
    ESP_LOGI(TAG, "Despertando de Light Sleep...");

    /* 5. Reactivar módem Wi-Fi y restaurar el Canal 1 usado por ESP-NOW */
    esp_wifi_start();
    esp_wifi_set_ps(WIFI_PS_NONE);
    esp_wifi_set_max_tx_power(44);
    esp_wifi_set_channel(1, WIFI_SECOND_CHAN_NONE);

    /* 6. Encender pantalla OLED */
    display_wake();
    vTaskDelay(pdMS_TO_TICKS(250));

    /* 7. Ejecutar callback opcional de despertar */
    if (wakeup_cb)
    {
        wakeup_cb();
    }

    return true;
}
