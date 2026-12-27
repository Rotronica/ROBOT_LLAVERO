/**
 * @file app_fsm.c
 * @brief Implementación de la máquina de estados de navegación (FSM).
 *
 * Gestiona el cambio de pantallas y el ciclo de vida de pausa/reanudación de `robot_life`
 * al entrar o salir de Música, Portal Web o Configuración.
 */

#include <stdint.h>
#include "splash_ui.h"
#include "app_fsm.h"
#include "eyes_ui.h"
#include "menu_ui.h"
#include "option_music_ui.h"
#include "option_portal_ui.h"
#include "option_settings_ui.h"
#include "robot_life.h"
#include "robot_audio.h"
#include "web_portal.h"

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"

#define SPLASH_DURATION_MS 2500 /**< Duración de la pantalla de bienvenida al arrancar */

static const char *TAG = "APP_FSM";

static app_state_t state = APP_STATE_IGNACIO;
static uint8_t menu_index = 0;
static uint8_t current_song = 0;

/**
 * @brief Ejecuta la transición correspondiente al ítem confirmado en el menú carrusel.
 * @param item Opción seleccionada (`menu_item_t`).
 */
static void execute_menu_action(menu_item_t item)
{
    switch (item)
    {
    case MENU_ITEM_IGNACIO:
        state = APP_STATE_IGNACIO;
        eyes_ui_show();
        robot_life_resume();
        robot_audio_play_effect(EFFECT_OK);
        break;

    case MENU_ITEM_MUSIC:
        state = APP_STATE_MUSIC;
        current_song = 0;
        robot_audio_stop();
        option_music_ui_set_title("DIABLADA DE ORURO");
        option_music_ui_set_playing(true);
        option_music_ui_show();
        robot_life_pause();
        robot_audio_play_diablada(0);
        break;

    case MENU_ITEM_PORTAL:
        state = APP_STATE_PORTAL;
        option_portal_ui_set_status("Manten para salir");
        option_portal_ui_show();
        robot_life_pause();
        robot_audio_play_effect(EFFECT_OK);
        /* aquí arrancaremos `web_portal_start()` (AP + HTTP) */
        web_portal_start();
        break;

    case MENU_ITEM_SETTINGS:
        state = APP_STATE_SETTINGS;
        settings_ui_show();
        robot_life_pause();
        robot_audio_play_effect(EFFECT_OK);
        break;

    case MENU_ITEM_GAMES:
    case MENU_ITEM_INFO:
    default:
        robot_audio_play_effect(EFFECT_OK);
        break;
    }
}

/* ============================================================================
 * API PÚBLICA
 * ============================================================================ */

void app_fsm_init(void)
{
    splash_ui_create();
    eyes_ui_create();
    menu_ui_create();
    option_music_ui_create();
    option_portal_ui_create();
    settings_ui_create();
    robot_life_init();

    robot_audio_play_effect(EFFECT_STARTUP);
    state = APP_STATE_IGNACIO;
    menu_index = 0;
    splash_ui_show();

    vTaskDelay(pdMS_TO_TICKS(SPLASH_DURATION_MS));

    eyes_ui_set_state(EYES_STATE_NEUTRAL);
    eyes_ui_show();

    ESP_LOGI(TAG, "FSM iniciada. Modo Compañero activo.");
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
        execute_menu_action((menu_item_t)menu_index);
        return;
    }

    if (state == APP_STATE_MUSIC)
    {
        state = APP_STATE_IGNACIO;
        robot_audio_stop();
        eyes_ui_show();
        robot_life_resume();
        robot_audio_play_effect(EFFECT_CLICK);
        return;
    }

    if (state == APP_STATE_PORTAL)
    {
        /* Aquí detendremos `web_portal_stop()` */
        web_portal_stop();
        state = APP_STATE_MENU;
        menu_index = MENU_ITEM_PORTAL;
        menu_ui_show();
        menu_ui_highlight(MENU_ITEM_PORTAL);
        robot_audio_play_effect(EFFECT_CLICK);
        ESP_LOGI(TAG, "Saliendo de Portal Web al menú");
        return;
    }

    if (state == APP_STATE_SETTINGS)
    {
        int sel = settings_ui_get_selected();

        if (sel == SETTING_BACK)
        {
            state = APP_STATE_MENU;
            menu_index = MENU_ITEM_SETTINGS;
            menu_ui_show();
            menu_ui_highlight(MENU_ITEM_SETTINGS);
            robot_audio_play_effect(EFFECT_CLICK);
            ESP_LOGI(TAG, "Saliendo de Configuración al menú");
        }
        else
        {
            settings_ui_toggle();
        }
        return;
    }
}

void app_fsm_force_eyes_state(void)
{
    ESP_LOGI(TAG, "Forzando estado a OJOS");
    state = APP_STATE_IGNACIO;
    eyes_ui_show();
    eyes_ui_set_state(EYES_STATE_NEUTRAL);
    robot_life_resume();
}
