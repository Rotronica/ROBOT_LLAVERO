/**
 * @file app_fsm.c
 * @brief Máquina de estados finitos (FSM) de navegación de la interfaz de Ignacio.
 *
 * CARACTERÍSTICAS:
 * - Gestiona transiciones entre Ojos (`APP_STATE_IGNACIO`), Menú, Música, Portal Web
 *   y Configuración.
 * - Inicia la sincronización horaria SNTP (`robot_time_init_and_sync`) en segundo plano.
 * - Detecta doble toque rápido (< 400 ms) en la pantalla principal cuando `SETTING_TIME_MODE`
 *   está activado para mostrar la hora durante 4 segundos y regresar solo a los ojos.
 */

#include <stdint.h>
#include "splash_ui.h"
#include "app_fsm.h"
#include "eyes_ui.h"
#include "menu_ui.h"
#include "option_music_ui.h"
#include "option_portal_ui.h"
#include "option_settings_ui.h"
#include "clock_ui.h"
#include "web_portal.h"
#include "robot_life.h"
#include "robot_audio.h"

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/timers.h"
#include "esp_log.h"

#define SPLASH_DURATION_MS     2500 /**< Duración del logo de inicio en ms */
#define DOUBLE_TAP_WINDOW_MS   400  /**< Ventana máxima entre dos toques para ver la hora */
#define CLOCK_PEEK_DURATION_MS 8000 /**< Tiempo que permanece visible el reloj tras doble toque */

static const char *TAG = "APP_FSM";

static app_state_t state = APP_STATE_IGNACIO;
static uint8_t menu_index = 0;
static uint8_t current_song = 0;
static TimerHandle_t clock_peek_timer = NULL;
static volatile bool is_peeking_clock = false;

/**
 * @brief Callback ejecutado al vencer los 4 segundos de visualización rápida del reloj.
 */
static void clock_peek_timeout_cb(TimerHandle_t xTimer)
{
    (void)xTimer;
    if (!is_peeking_clock)
        return;

    is_peeking_clock = false;
    clock_ui_hide();

    if (state == APP_STATE_IGNACIO)
    {
        eyes_ui_show();
        robot_life_resume();
    }
}

/**
 * @brief Ejecuta la transición correspondiente al ítem confirmado en el menú carrusel.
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
        option_portal_ui_show();
        robot_life_pause();
        web_portal_start();
        robot_audio_play_effect(EFFECT_OK);
        break;

    case MENU_ITEM_SETTINGS:
        state = APP_STATE_SETTINGS;
        settings_ui_show();
        robot_life_pause();
        robot_audio_play_effect(EFFECT_OK);
        break;

    case MENU_ITEM_INFO:
        state = APP_STATE_INFO;
        menu_ui_show_info();
        robot_life_pause();
        robot_audio_play_effect(EFFECT_OK);
        break;

    case MENU_ITEM_GAMES:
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
    char robot_name[32] = "Ignacio";
    splash_ui_create();
    web_portal_get_robot_name(robot_name, sizeof(robot_name));
    splash_ui_set_robot_name(robot_name);
    eyes_ui_create();
    menu_ui_create();
    menu_ui_set_robot_name(robot_name);
    option_music_ui_create();
    option_portal_ui_create();
    settings_ui_create();
    clock_ui_create();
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
        /* Si está viendo el reloj temporal, un toque corto vuelve de inmediato a Ignacio */
        if (is_peeking_clock)
        {
            is_peeking_clock = false;
            if (clock_peek_timer)
                xTimerStop(clock_peek_timer, 0);
            clock_ui_hide();
            eyes_ui_show();
            robot_life_resume();
            return;
        }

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

    if (state == APP_STATE_INFO)
    {
        state = APP_STATE_MENU;
        menu_ui_show();
        menu_ui_highlight(MENU_ITEM_INFO);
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

void app_fsm_on_double_press(void)
{
    if (state != APP_STATE_IGNACIO || is_peeking_clock)
        return;

    if (!settings_ui_get_value(SETTING_TIME_MODE))
        return;

    is_peeking_clock = true;
    robot_life_pause();
    clock_ui_show();
    robot_audio_play_effect(EFFECT_CLICK);

    if (!clock_peek_timer)
    {
        clock_peek_timer = xTimerCreate("clk_peek",
                                        pdMS_TO_TICKS(CLOCK_PEEK_DURATION_MS),
                                        pdFALSE, NULL, clock_peek_timeout_cb);
    }
    xTimerReset(clock_peek_timer, 0);
}


void app_fsm_on_long_press(void)
{
    if (state == APP_STATE_IGNACIO)
    {
        if (is_peeking_clock)
        {
            is_peeking_clock = false;
            if (clock_peek_timer)
                xTimerStop(clock_peek_timer, 0);
            clock_ui_hide();
        }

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
    is_peeking_clock = false;
    clock_ui_hide();
    state = APP_STATE_IGNACIO;
    eyes_ui_show();
    eyes_ui_set_state(EYES_STATE_NEUTRAL);
    eyes_ui_set_drowsy(false);
    robot_life_resume();
}
