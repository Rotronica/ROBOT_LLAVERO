#include "splash_ui.h"
#include "app_fsm.h"
#include "eyes_ui.h"
#include "menu_ui.h"
#include "option_3d.h"
#include "robot_life.h"
#include "robot_audio.h"

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"

/* ============================================================
 * CONFIGURACIÓN DE TIEMPOS (MODO TAMAGOTCHI Y SPLASH)
 * ============================================================ */
// Tiempo que se muestra el logo de inicio (en milisegundos)
#define SPLASH_DURATION_MS 2500 // 2 segundos (ajusta a tu gusto)

// ... (el resto de tus macros: TIME_TO_SAD_MS, etc.)

static const char *TAG = "APP_FSM";

static app_state_t state = APP_STATE_EYES;
static int menu_index = 0;

static void execute_menu_action(menu_item_t item)
{
    switch (item)
    {
    case MENU_ITEM_EYES:
        state = APP_STATE_EYES;
        option_3d_set_active(false);
        eyes_ui_show();
        robot_life_resume();
        break;

    case MENU_ITEM_ANIM3D:
        state = APP_STATE_3D;
        option_3d_set_active(true);
        option_3d_show();
        robot_life_pause();
        break;

    case MENU_ITEM_BRIGHTNESS:
    case MENU_ITEM_INFO:
    default:
        break;
    }
}

void app_fsm_init(void)
{
    // 1. Crear todas las pantallas
    splash_ui_create();
    eyes_ui_create();
    menu_ui_create();
    option_3d_create();
    robot_life_init();

    // 2. Reproducir el sonido de arranque
    robot_audio_play_effect(EFFECT_STARTUP);

    // 3. Mostrar el splash screen
    state = APP_STATE_EYES; // Estado inicial real
    menu_index = 0;
    splash_ui_show();

    // 4. Esperar 2 segundos (con delay de FreeRTOS para no bloquear el sistema)
    vTaskDelay(pdMS_TO_TICKS(SPLASH_DURATION_MS));

    // 5. Pasar a los ojos
    eyes_ui_set_state(EYES_STATE_NEUTRAL);
    eyes_ui_show();

    ESP_LOGI(TAG, "FSM iniciada. Modo Mascota activo.");
}

void app_fsm_on_short_press(void)
{
    if (state == APP_STATE_EYES)
    {
        robot_life_process_caress();
        return;
    }

    if (state == APP_STATE_MENU)
    {
        menu_index = (menu_index + 1) % MENU_ITEM_COUNT;
        menu_ui_highlight(menu_index);
        // --- SONIDO DE NAVEGACIÓN ---
        robot_audio_play_effect(EFFECT_CLICK);
        return;
    }
}

void app_fsm_on_long_press(void)
{
    if (state == APP_STATE_EYES)
    {
        state = APP_STATE_MENU;
        menu_index = 0;
        menu_ui_show();
        menu_ui_highlight(0);
        robot_life_pause();
        robot_life_wakeup();
        // --- SONIDO AL ENTRAR AL MENÚ ---
        robot_audio_play_effect(EFFECT_OK); // o EFFECT_CLICK
        // --------------------------------
        return;
    }

    if (state == APP_STATE_MENU)
    {
        execute_menu_action((menu_item_t)menu_index);
        // --- SONIDO AL ENTRAR AL MENÚ ---
        robot_audio_play_effect(EFFECT_OK); // o EFFECT_CLICK
        // --------------------------------
        return;
    }

    if (state == APP_STATE_3D)
    {
        state = APP_STATE_EYES;
        option_3d_set_active(false);
        eyes_ui_show();
        robot_life_resume();

        // --- SONIDO AL VOLVER A LOS OJOS ---
        robot_audio_play_effect(EFFECT_CLICK);
        return;
    }
}
void app_fsm_force_eyes_state(void)
{
    ESP_LOGI("APP_FSM", "Forzando estado a OJOS");
    state = APP_STATE_EYES;
    eyes_ui_show();
    eyes_ui_set_state(EYES_STATE_NEUTRAL);
    robot_life_resume();
}