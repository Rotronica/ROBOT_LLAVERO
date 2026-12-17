#include <stdint.h>
#include "splash_ui.h"
#include "app_fsm.h"
#include "eyes_ui.h"
#include "menu_ui.h"
#include "option_music_ui.h"
#include "option_settings_ui.h"
#include "robot_life.h"
#include "robot_audio.h"

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"

#define SPLASH_DURATION_MS 2500

static const char *TAG = "APP_FSM";

static app_state_t state = APP_STATE_IGNACIO;
static uint8_t menu_index = 0;
static uint8_t current_song = 0;

static void execute_menu_action(menu_item_t item)
{
    switch (item)
    {
    case MENU_ITEM_IGNACIO:
        state = APP_STATE_IGNACIO;
        eyes_ui_show();
        robot_life_resume();
        robot_audio_play_effect(EFFECT_OK); // Aquí sí suena el OK
        break;

    case MENU_ITEM_MUSIC:
        state = APP_STATE_MUSIC;
        current_song = 0;

        // 1. Detener cualquier sonido previo
        robot_audio_stop();

        // 2. Configurar interfaz
        option_music_ui_set_title("DIABLADA DE ORURO");
        option_music_ui_set_playing(true);
        option_music_ui_show();
        robot_life_pause();

        // 3. ¡AQUÍ ARRANCA LA MÚSICA! (Descomentado)
        robot_audio_play_diablada(0);

        // NOTA: No ponemos EFFECT_OK aquí para no cortar la canción
        break;
    case MENU_ITEM_SETTINGS:
        state = APP_STATE_SETTINGS;
        settings_ui_show();
        robot_life_pause();
        robot_audio_play_effect(EFFECT_OK);
        break;
    case MENU_ITEM_GAMES:
    case MENU_ITEM_FOCUS:
    case MENU_ITEM_INFO:
    default:
        robot_audio_play_effect(EFFECT_OK);
        break;
    }
}

void app_fsm_init(void)
{
    splash_ui_create();
    eyes_ui_create();
    menu_ui_create();
    option_music_ui_create();
    settings_ui_create();
    robot_life_init();

    robot_audio_play_effect(EFFECT_STARTUP);
    state = APP_STATE_IGNACIO;
    menu_index = 0;
    splash_ui_show();

    vTaskDelay(pdMS_TO_TICKS(SPLASH_DURATION_MS));

    eyes_ui_set_state(EYES_STATE_NEUTRAL);
    eyes_ui_show();

    ESP_LOGI(TAG, "FSM iniciada. Modo Mascota activo.");
}

void app_fsm_on_short_press(void)
{
    if (state == APP_STATE_IGNACIO)
    {
        robot_life_process_caress();
        return;
    }

    if (state == APP_STATE_MENU)
    {
        menu_index = (menu_index + 1) % MENU_ITEM_COUNT;
        menu_ui_highlight(menu_index);
        robot_audio_play_effect(EFFECT_CLICK);
        return;
    }

    if (state == APP_STATE_MUSIC)
    {
        // Cambiar de canción
        current_song = (current_song + 1) % 2;
        if (current_song == 0)
        {
            option_music_ui_set_title("DIABLADA DE ORURO");
            robot_audio_play_diablada(0);
        }
        else
        {
            option_music_ui_set_title("VIVA SAN JOSE");
            robot_audio_play_diablada(1);
        }
        option_music_ui_set_playing(true);

        // NO ponemos EFFECT_OK aquí para que no corte la nueva canción
        return;
    }
    if (state == APP_STATE_SETTINGS)
    {
        settings_ui_next();
        robot_audio_play_effect(EFFECT_CLICK);
        return;
    }
}

void app_fsm_on_long_press(void)
{
    if (state == APP_STATE_IGNACIO)
    {
        state = APP_STATE_MENU;
        menu_index = 0;
        menu_ui_show();
        menu_ui_highlight(0);
        robot_life_pause();
        robot_life_wakeup();
        robot_audio_play_effect(EFFECT_OK);
        return;
    }

    if (state == APP_STATE_MENU)
    {
        // Ejecutamos la acción.
        // El sonido OK ahora se maneja DENTRO de execute_menu_action
        execute_menu_action((menu_item_t)menu_index);
        return;
    }

    if (state == APP_STATE_MUSIC)
    {
        state = APP_STATE_IGNACIO;
        robot_audio_stop(); // Detener la canción
        eyes_ui_show();
        robot_life_resume();
        robot_audio_play_effect(EFFECT_CLICK);
        return;
    }
    /* --- NUEVO: Estado de Configuración --- */
    if (state == APP_STATE_SETTINGS)
    {
        int sel = settings_ui_get_selected();

        if (sel == SETTING_BACK)
        {
            /* Salir al menú */
            state = APP_STATE_MENU;
            menu_index = 0;
            menu_ui_show();
            menu_ui_highlight(0); // Resaltar "Configuracion"
            robot_audio_play_effect(EFFECT_CLICK);
            ESP_LOGI(TAG, "Saliendo de Configuracion al menu");
        }
        else
        {
            /* Alternar el checkbox */
            settings_ui_toggle();
        }
        return;
    }
}

void app_fsm_force_eyes_state(void)
{
    ESP_LOGI("APP_FSM", "Forzando estado a OJOS");
    state = APP_STATE_IGNACIO;
    eyes_ui_show();
    eyes_ui_set_state(EYES_STATE_NEUTRAL);
    robot_life_resume();
}