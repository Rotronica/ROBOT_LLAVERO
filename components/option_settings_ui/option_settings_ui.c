#include "option_settings_ui.h"
#include "display.h"
#include "robot_audio.h"
#include "esp_log.h"
#include "lvgl.h"

static const char *TAG = "SETTINGS_UI";

#define LCD_H_RES 128
#define LCD_V_RES 64
#define YELLOW_BAR_H 16

/* Estado interno */
static lv_obj_t *scr_settings = NULL;
static lv_obj_t *rows[SETTING_COUNT] = {0};
static lv_obj_t *checks[SETTING_COUNT] = {0};
static lv_obj_t *labels[SETTING_COUNT] = {0};
static int selected_index = 0;
static bool values[SETTING_COUNT] = {false, true, false, true}; // valores por defecto

/* Textos de las opciones */
static const char *item_texts[SETTING_COUNT] = {
    "Modo Banda",
    "Mascota",
    "Pomodoro",
    "Sonido",
    "Volver"};

/* Callback para animar opacidad (no usado, pero por si acaso) */
static void anim_opa_cb(void *var, int32_t v)
{
    lv_obj_set_style_opa((lv_obj_t *)var, v, 0);
}

/**
 * @brief Repinta todas las filas según el índice seleccionado y los valores.
 */
static void refresh_ui(void)
{
    for (int i = 0; i < SETTING_COUNT; i++)
    {
        if (!rows[i])
            continue;

        bool sel = (i == selected_index);

        /* Fondo de la fila: blanco si está seleccionada, negro si no */
        lv_obj_set_style_bg_color(rows[i], sel ? lv_color_white() : lv_color_black(), 0);

        /* Texto invertido para que se lea sobre el fondo */
        if (labels[i])
        {
            lv_obj_set_style_text_color(labels[i], sel ? lv_color_black() : lv_color_white(), 0);
        }

        /* Checkbox: dibujamos un pequeño cuadrado con borde */
        if (checks[i])
        {
            if (values[i])
            {
                /* Activado: cuadrado blanco lleno */
                lv_obj_set_style_bg_color(checks[i], sel ? lv_color_black() : lv_color_white(), 0);
                lv_obj_set_style_border_color(checks[i], sel ? lv_color_black() : lv_color_white(), 0);
            }
            else
            {
                /* Desactivado: solo borde */
                lv_obj_set_style_bg_color(checks[i], lv_color_black(), 0);
                lv_obj_set_style_border_color(checks[i], sel ? lv_color_black() : lv_color_white(), 0);
            }
        }
        /* Scroll automático para que la fila seleccionada sea visible */
        if (sel)
        {
            lv_obj_scroll_to_view(rows[i], LV_ANIM_ON);
        }
    }
}

/* ============================================================
 * API PÚBLICA
 * ============================================================ */

void settings_ui_create(void)
{
    if (!display_lock()) return;

    scr_settings = lv_obj_create(NULL);
    lv_obj_set_style_bg_color(scr_settings, lv_color_black(), 0);
    lv_obj_set_style_bg_opa(scr_settings, LV_OPA_COVER, 0);

    /* --- Encabezado (franja amarilla) --- */
    lv_obj_t *header = lv_obj_create(scr_settings);
    lv_obj_set_size(header, LCD_H_RES, YELLOW_BAR_H);
    lv_obj_align(header, LV_ALIGN_TOP_MID, 0, 0);
    lv_obj_set_style_bg_color(header, lv_color_black(), 0);
    lv_obj_set_style_bg_opa(header, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(header, 1, 0);
    lv_obj_set_style_border_side(header, LV_BORDER_SIDE_BOTTOM, 0);
    lv_obj_set_style_border_color(header, lv_color_white(), 0);
    lv_obj_set_style_radius(header, 0, 0);
    lv_obj_set_style_pad_all(header, 0, 0);
    lv_obj_set_scrollable(header, false);

    lv_obj_t *title = lv_label_create(header);
    lv_label_set_text(title, "CONFIGURACION");
    lv_obj_set_style_text_color(title, lv_color_white(), 0);
    lv_obj_center(title);

    /* --- Lista de opciones (zona azul) --- */
    lv_obj_t *list = lv_obj_create(scr_settings);
    lv_obj_set_size(list, LCD_H_RES, LCD_V_RES - YELLOW_BAR_H); // 48px de alto
    lv_obj_align(list, LV_ALIGN_BOTTOM_MID, 0, 0);
    lv_obj_set_flex_flow(list, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_bg_color(list, lv_color_black(), 0);
    lv_obj_set_style_bg_opa(list, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(list, 0, 0);
    lv_obj_set_style_radius(list, 0, 0);
    lv_obj_set_style_pad_hor(list, 2, 0);
    lv_obj_set_style_pad_ver(list, 2, 0);   // padding vertical cómodo
    lv_obj_set_style_pad_row(list, 2, 0);   // separación entre filas
    lv_obj_set_scrollbar_mode(list, LV_SCROLLBAR_MODE_OFF); // ocultar scrollbar

    for (int i = 0; i < SETTING_COUNT; i++) {
        /* Fila (contenedor) de 12px de alto */
        lv_obj_t *row = lv_obj_create(list);
        lv_obj_set_size(row, LCD_H_RES - 4, 12);
        lv_obj_set_style_radius(row, 0, 0);
        lv_obj_set_style_border_width(row, 0, 0);
        lv_obj_set_style_pad_hor(row, 2, 0);
        lv_obj_set_style_pad_ver(row, 0, 0);
        lv_obj_set_style_bg_opa(row, LV_OPA_COVER, 0);
        lv_obj_set_scrollable(row, false);

        /* Checkbox (cuadrado de 8x8) */
        lv_obj_t *check = lv_obj_create(row);
        lv_obj_set_size(check, 8, 8);
        lv_obj_set_style_radius(check, 1, 0);
        lv_obj_set_style_border_width(check, 1, 0);
        lv_obj_set_pos(check, 0, 2);
        lv_obj_set_scrollable(check, false);

        /* Etiqueta de texto */
        lv_obj_t *label = lv_label_create(row);
        lv_label_set_text(label, item_texts[i]);
        lv_obj_set_pos(label, 12, 0);
        // Si el texto aún se corta, puedes ajustar la fuente:
        // lv_obj_set_style_text_font(label, &lv_font_montserrat_12, 0);

        rows[i] = row;
        checks[i] = check;
        labels[i] = label;
    }

    refresh_ui();

    display_unlock();
    ESP_LOGI(TAG, "Pantalla de configuración creada");
}

void settings_ui_show(void)
{
    if (!display_lock())
        return;
    if (scr_settings)
        lv_screen_load(scr_settings);
    display_unlock();
}

void settings_ui_next(void)
{
    selected_index = (selected_index + 1) % SETTING_COUNT;
    if (!display_lock())
        return;
    refresh_ui();
    display_unlock();
}

void settings_ui_toggle(void)
{
    values[selected_index] = !values[selected_index];
    if (!display_lock())
        return;
    refresh_ui();
    display_unlock();

    /* Sonido de confirmación */
    robot_audio_play_effect(EFFECT_OK);

    ESP_LOGI(TAG, "Opción %d -> %s", selected_index,
             values[selected_index] ? "ON" : "OFF");
}

int settings_ui_get_selected(void)
{
    return selected_index;
}

bool settings_ui_get_value(setting_item_t item)
{
    if (item >= SETTING_COUNT)
        return false;
    return values[item];
}

void settings_ui_set_value(setting_item_t item, bool value)
{
    if (item >= SETTING_COUNT)
        return;
    values[item] = value;
    if (!display_lock())
        return;
    refresh_ui();
    display_unlock();
}