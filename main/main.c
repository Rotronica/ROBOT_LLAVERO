#include <stdio.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"

#include "button_gpio.h"
#include "iot_button.h"

#include "robot_network.h"
#include "robot_settings_nvs.h"
#include "display.h"
#include "app_fsm.h"
#include "robot_sleep.h"
#include "robot_audio.h"
#include "robot_time.h"

/**
 * @file main.c
 * @brief Punto de entrada. Solo hace 3 cosas:
 *   1. Crear el pulsador (TTP223 o mecánico) con antirrebote.
 *   2. Registrar callbacks que delegan en la FSM.
 *   3. Inicializar pantalla y FSM.
 *
 * NO contiene lógica de UI ni de navegación. Eso vive en app_fsm.c.
 */

static const char *TAG = "MAIN";

/* ============================================================
 * Configuración del pulsador
 * - BUTTON_TOUCH: GPIO donde está la salida OUT del TTP223 definido en robot_sleep
 *   (o el pin de un pulsador mecánico a GND).
 * - BUTTON_ACTIVE_LEVEL: 1 si el sensor entrega HIGH al tocar
 *   (TTP223 por defecto), 0 si es un pulsador a GND con pull-up.
 * ============================================================ */
// #define BUTTON_ACTIVE_LEVEL 0
#define BUTTON_ACTIVE_LEVEL 1 // <-- 1 significa que se activa con HIGH

// --- VARIABLE GLOBAL DE BLOQUEO ---
static bool is_waking_up = false;

// Función para que otros módulos bloqueen/desbloqueen el botón
void main_set_waking_up(bool waking_up)
{
    is_waking_up = waking_up;
    ESP_LOGI(TAG, "Waking up = %s", waking_up ? "TRUE" : "FALSE");
}
/* ============================================================
 * Callbacks del pulsador
 * Se ejecutan en la tarea interna del componente iot_button.
 * Deben ser RÁPIDOS: solo delegan en la FSM, que a su vez
 * toma el lock de LVGL el tiempo mínimo necesario.
 * ============================================================ */
static void on_short_press(void *arg, void *usr_data)
{
    if (is_waking_up)
    {
        ESP_LOGW(TAG, "Pulsacion CORTA IGNORADA (despertando)");
        return;
    }
    ESP_LOGI(TAG, "Pulsacion CORTA -> FSM");
    app_fsm_on_short_press();
}

static void on_long_press(void *arg, void *usr_data)
{
    if (is_waking_up)
    {
        ESP_LOGW(TAG, "Pulsacion LARGA IGNORADA (despertando)");
        return;
    }
    ESP_LOGI(TAG, "Pulsacion LARGA -> FSM");
    app_fsm_on_long_press();
}
static void on_double_press(void *arg, void *usr_data)
{
    if (is_waking_up)
        return;
    ESP_LOGI(TAG, "Pulsacion DOBLE -> FSM");
    app_fsm_on_double_press();
}


/* ============================================================
 * Configuración y creación del botón
 * ============================================================ */
static button_handle_t create_button(void)
{
    button_config_t btn_cfg = {
        .long_press_time = 1500, /* 1.5 s para considerar "larga" */
        .short_press_time = 200, /* antirrebote / pulsación mínima */
    };

    button_gpio_config_t gpio_cfg = {
        .gpio_num = BUTTON_TOUCH,
        .active_level = BUTTON_ACTIVE_LEVEL,
        .disable_pull = true, /* pull-up interno si es mecánico desactivado */
    };

    button_handle_t btn = NULL;
    esp_err_t err = iot_button_new_gpio_device(&btn_cfg, &gpio_cfg, &btn);
    if (err != ESP_OK || btn == NULL)
    {
        ESP_LOGE(TAG, "Error al crear el boton: %s", esp_err_to_name(err));
        return NULL;
    }

    iot_button_register_cb(btn, BUTTON_SINGLE_CLICK,
                           NULL, on_short_press, NULL);
    iot_button_register_cb(btn, BUTTON_DOUBLE_CLICK,
                           NULL, on_double_press, NULL);
    iot_button_register_cb(btn, BUTTON_LONG_PRESS_START,
                           NULL, on_long_press, NULL);

    return btn;
}

/* ============================================================
 * app_main
 * ============================================================ */
void app_main(void)
{
    ESP_LOGI(TAG, "Arrancando...");
    /* Inicializar NVS antes de cualquier otra cosa */
    robot_settings_nvs_init();

    /* 1. Hardware de pantalla (I2C + SSD1306 + LVGL) */
    display_init();
    ESP_LOGI(TAG, "Display listo");

    robot_audio_init();

    ESP_LOGI(TAG, "Preparando robot network...");
    robot_network_init();
    if (robot_settings_nvs_get(SETTINGS_KEY_ENCOUNTER))
    {
        robot_network_set_enabled(true);
        ESP_LOGI(TAG, "Robot network activado!!");
    }

    /* Restaurar la hora antes de robot_life_init; NTP termina en segundo plano durante splash. */
    robot_time_init_and_sync();

    /* 2. Crear pantallas e iniciar FSM ya con TZ y hora persistida disponibles */
    app_fsm_init();
    ESP_LOGI(TAG, "FSM lista");

    /* 3. Pulsador. Si falla, seguimos mostrando los ojos sin control. */
    if (create_button() == NULL)
    {
        ESP_LOGE(TAG, "Sin boton: la UI queda estatica");
    }

    /* El trabajo real lo hacen:
     *   - la tarea interna de esp_lvgl_port (render)
     *   - la tarea interna de iot_button (debounce/eventos)
     * app_main puede dormir indefinidamente. */
    while (1)
    {
        vTaskDelay(pdMS_TO_TICKS(1000));
    }
}