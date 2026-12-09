#include "app_fsm.h"
#include "eyes_ui.h"
#include "menu_ui.h"
#include "option_3d.h"
#include "esp_log.h"

static const char *TAG = "APP_FSM";

/* Estado interno de la FSM */
static app_state_t state = APP_STATE_EYES;
static int menu_index = 0;

/* ============================================================
 * Acciones de las opciones del menú
 * ============================================================ */
static void execute_menu_action(menu_item_t item)
{
    switch (item)
    {
    case MENU_ITEM_EYES:
        /* Volver a la pantalla de ojos */
        state = APP_STATE_EYES;
        option_3d_set_active(false); // Pausar render 3D
        eyes_ui_show();
        break;

    case MENU_ITEM_ANIM3D:
        ESP_LOGI(TAG, "Accion: Animacion 3D");
        state = APP_STATE_3D;
        option_3d_set_active(true); // Activar render 3D
        option_3d_show();
        break;

    case MENU_ITEM_BRIGHTNESS:
        ESP_LOGI(TAG, "Accion: Brillo OLED (pendiente)");
        break;

    case MENU_ITEM_INFO:
        ESP_LOGI(TAG, "Accion: Info Sistema (pendiente)");
        break;

    default:
        break;
    }
}

/* ============================================================
 * API pública
 * ============================================================ */

void app_fsm_init(void)
{
    eyes_ui_create();
    menu_ui_create();
    option_3d_create();

    state = APP_STATE_EYES;
    menu_index = 0;
    eyes_ui_set_state(EYES_STATE_NEUTRAL);
    eyes_ui_show();

    ESP_LOGI(TAG, "FSM iniciada en estado EYES");
}

void app_fsm_on_short_press(void)
{
    if (state == APP_STATE_EYES)
    {
        /* Prueba de estados de ojos (solo para test) */
        static eyes_state_t test = EYES_STATE_NEUTRAL;
        test = (test + 1) % EYES_STATE_COUNT;
        eyes_ui_set_state(test);
        ESP_LOGI(TAG, "Test estado ojos -> %d", (int)test);
        return;
    }

    if (state == APP_STATE_MENU)
    {
        /* Navegación circular por el menú */
        menu_index = (menu_index + 1) % MENU_ITEM_COUNT;
        menu_ui_highlight(menu_index);
        ESP_LOGI(TAG, "Menu -> indice %d", menu_index);
        return;
    }

    /* Si estamos en 3D, la pulsación corta no hace nada */
    if (state == APP_STATE_3D)
    {
        return;
    }
}

void app_fsm_on_long_press(void)
{
    if (state == APP_STATE_EYES)
    {
        /* Entrar al menú desde los ojos */
        state = APP_STATE_MENU;
        menu_index = 0;
        menu_ui_show();
        menu_ui_highlight(0);
        ESP_LOGI(TAG, "Entrando al menu");
        return;
    }

    if (state == APP_STATE_MENU)
    {
        /* Confirmar opción del menú */
        ESP_LOGI(TAG, "Confirmando indice %d", menu_index);
        execute_menu_action((menu_item_t)menu_index);
        return;
    }

    if (state == APP_STATE_3D)
    {
        /* Salir del 3D directamente a los ojos */
        ESP_LOGI(TAG, "Saliendo del 3D a los ojos");
        state = APP_STATE_EYES;
        option_3d_set_active(false);           // Pausar render
        eyes_ui_set_state(EYES_STATE_NEUTRAL); // Resetear a neutral
        eyes_ui_show();                        // Mostrar ojos
        return;
    }
}