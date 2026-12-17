#include "robot_settings_nvs.h"
#include "nvs_flash.h"
#include "nvs.h"
#include "esp_log.h"

static const char *TAG = "SETTINGS_NVS";

#define NVS_NAMESPACE "robot_cfg"

static bool settings_values[SETTINGS_KEY_COUNT] = {
    false, // Modo Banda (default OFF)
    true,  // Mascota (default ON)
    false, // Pomodoro (default OFF)
    true   // Sonido (default ON)
};

static const char *key_names[SETTINGS_KEY_COUNT] = {
    "band",
    "pet",
    "pomodoro",
    "sound"};

void robot_settings_nvs_init(void)
{
    /* 1. Inicializar NVS (si falla por falta de espacio, borrar y reintentar) */
    esp_err_t err = nvs_flash_init();
    if (err == ESP_ERR_NVS_NO_FREE_PAGES || err == ESP_ERR_NVS_NEW_VERSION_FOUND)
    {
        ESP_ERROR_CHECK(nvs_flash_erase());
        err = nvs_flash_init();
    }
    ESP_ERROR_CHECK(err);

    /* 2. Abrir namespace y cargar valores */
    nvs_handle_t handle;
    err = nvs_open(NVS_NAMESPACE, NVS_READWRITE, &handle);
    if (err != ESP_OK)
    {
        ESP_LOGE(TAG, "Error abriendo NVS: %s", esp_err_to_name(err));
        return;
    }

    for (int i = 0; i < SETTINGS_KEY_COUNT; i++)
    {
        uint8_t val = 0;
        if (nvs_get_u8(handle, key_names[i], &val) == ESP_OK)
        {
            settings_values[i] = (val != 0);
            ESP_LOGI(TAG, "Cargado %s = %s", key_names[i], val ? "ON" : "OFF");
        }
        else
        {
            /* Si no existe, guardar el valor por defecto */
            nvs_set_u8(handle, key_names[i], settings_values[i] ? 1 : 0);
            ESP_LOGI(TAG, "Default %s = %s", key_names[i], settings_values[i] ? "ON" : "OFF");
        }
    }

    nvs_commit(handle);
    nvs_close(handle);
    ESP_LOGI(TAG, "Configuraciones cargadas");
}

bool robot_settings_nvs_get(settings_key_t key)
{
    if (key >= SETTINGS_KEY_COUNT)
        return false;
    return settings_values[key];
}

void robot_settings_nvs_set(settings_key_t key, bool value)
{
    if (key >= SETTINGS_KEY_COUNT)
        return;
    settings_values[key] = value;

    nvs_handle_t handle;
    if (nvs_open(NVS_NAMESPACE, NVS_READWRITE, &handle) == ESP_OK)
    {
        nvs_set_u8(handle, key_names[key], value ? 1 : 0);
        nvs_commit(handle);
        nvs_close(handle);
        ESP_LOGI(TAG, "Guardado %s = %s", key_names[key], value ? "ON" : "OFF");
    }
}