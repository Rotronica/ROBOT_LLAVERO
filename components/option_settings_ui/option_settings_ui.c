#include "robot_settings_nvs.h"
#include "robot_network.h"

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
static lv_obj_t *checks_outer[SETTING_COUNT] = {0}; // Marco exterior
static lv_obj_t *checks_inner[SETTING_COUNT] = {0}; // Relleno interior
static lv_obj_t *labels[SETTING_COUNT] = {0};
static int selected_index = 0;
static bool values[SETTING_COUNT] = {false, true, false, true, false};

/* Textos de las opciones */
static const char *item_texts[SETTING_COUNT] = {
    "Modo Encuentro",
    "Mascota",
    "Pomodoro",
    "Sonido",
    "Volver"};

/**
 * @brief Repinta todas las filas según el índice seleccionado y los valores.
 *
 * LÓGICA DE COLORES (monocromo):
 *   Fila seleccionada -> fondo BLANCO, texto NEGRO.
 *   Fila normal       -> fondo NEGRO,  texto BLANCO.
 *
 * Checkbox con ESTADO VISUAL FIJO:
 *   - Marco exterior: siempre tiene fondo NEGRO para aislar el interior.
 *     Su borde cambia (blanco o negro) para hacer contraste con la fila.
 *   - Relleno interior: SIEMPRE BLANCO si está activado, oculto (negro) si no.
 */
static void refresh_ui(void)
{
    for (int i = 0; i < SETTING_COUNT; i++)
    {
        if (!rows[i])
            continue;

        bool sel = (i == selected_index);

        lv_color_t bg_row_color = sel ? lv_color_white() : lv_color_black();
        lv_color_t fg_color = sel ? lv_color_black() : lv_color_white();

        /* Fondo de la fila (cinta seleccionadora) */
        lv_obj_set_style_bg_color(rows[i], bg_row_color, 0);

        /* Texto */
        if (labels[i])
        {
            lv_obj_set_style_text_color(labels[i], fg_color, 0);
        }

        /* Checkbox: estado fijo independiente de la cinta seleccionadora */
        if (checks_outer[i] && checks_inner[i])
        {
            /* Fondo negro fijo en el marco para que el núcleo blanco resalte siempre */
            lv_obj_set_style_bg_color(checks_outer[i], lv_color_black(), 0);
            /* Borde contrastante: negro sobre cinta blanca, blanco sobre fondo negro */
            lv_obj_set_style_border_color(checks_outer[i], fg_color, 0);

            /* Núcleo interior: siempre blanco; se oculta si values[i] es false */
            lv_obj_set_style_bg_color(checks_inner[i], lv_color_white(), 0);
            lv_obj_set_hidden(checks_inner[i], !values[i]);
        }

        /* Scroll automático */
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
    if (!display_lock())
        return;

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
    lv_obj_set_size(list, LCD_H_RES, LCD_V_RES - YELLOW_BAR_H);
    lv_obj_align(list, LV_ALIGN_BOTTOM_MID, 0, 0);
    lv_obj_set_flex_flow(list, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_bg_color(list, lv_color_black(), 0);
    lv_obj_set_style_bg_opa(list, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(list, 0, 0);
    lv_obj_set_style_radius(list, 0, 0);
    lv_obj_set_style_pad_hor(list, 2, 0);
    lv_obj_set_style_pad_ver(list, 2, 0);
    lv_obj_set_style_pad_row(list, 2, 0);
    lv_obj_set_scrollbar_mode(list, LV_SCROLLBAR_MODE_OFF);

    for (int i = 0; i < SETTING_COUNT; i++)
    {
        lv_obj_t *row = lv_obj_create(list);
        lv_obj_set_size(row, LCD_H_RES - 4, 16);
        lv_obj_set_style_radius(row, 0, 0);
        lv_obj_set_style_border_width(row, 0, 0);
        lv_obj_set_style_pad_hor(row, 2, 0);
        lv_obj_set_style_pad_ver(row, 0, 0);
        lv_obj_set_style_bg_opa(row, LV_OPA_COVER, 0);
        lv_obj_set_scrollable(row, false);

        rows[i] = row;

        if (i == SETTING_BACK)
        {
            /* "Volver" sin checkbox */
            lv_obj_t *label = lv_label_create(row);
            lv_label_set_text(label, item_texts[i]);
            lv_obj_set_style_text_font(label, &lv_font_montserrat_12, 0);
            lv_obj_center(label);
            labels[i] = label;
        }
        else
        {
            /* --- Marco exterior del checkbox (8x8) --- */
            lv_obj_t *outer = lv_obj_create(row);
            lv_obj_set_size(outer, 8, 8);
            lv_obj_set_style_radius(outer, 0, 0);
            lv_obj_set_style_border_width(outer, 1, 0);
            lv_obj_set_style_bg_opa(outer, LV_OPA_COVER, 0);
            lv_obj_set_style_pad_all(outer, 0, 0);
            lv_obj_set_pos(outer, 0, 4);
            lv_obj_set_scrollable(outer, false);

            /* --- Relleno interior (4x4) --- */
            lv_obj_t *inner = lv_obj_create(outer);
            lv_obj_set_size(inner, 4, 4);
            lv_obj_set_style_radius(inner, 0, 0);
            lv_obj_set_style_border_width(inner, 0, 0);
            lv_obj_set_style_bg_opa(inner, LV_OPA_COVER, 0);
            lv_obj_center(inner);

            /* --- Etiqueta --- */
            lv_obj_t *label = lv_label_create(row);
            lv_label_set_text(label, item_texts[i]);
            lv_obj_set_style_text_font(label, &lv_font_montserrat_12, 0);
            lv_obj_set_pos(label, 12, 1);

            checks_outer[i] = outer;
            checks_inner[i] = inner;
            labels[i] = label;
        }
    }

    /* Sincronizar valores iniciales desde NVS */
    values[SETTING_ENCOUNTER_MODE] = robot_settings_nvs_get(SETTINGS_KEY_ENCOUNTER);
    values[SETTING_PET_MODE] = robot_settings_nvs_get(SETTINGS_KEY_PET);
    values[SETTING_POMODORO] = robot_settings_nvs_get(SETTINGS_KEY_POMODORO);
    values[SETTING_SOUND] = robot_settings_nvs_get(SETTINGS_KEY_SOUND);

    refresh_ui();

    display_unlock();
    ESP_LOGI(TAG, "Pantalla de configuración creada");
}

void settings_ui_show(void)
{
    /* Reiniciar el cursor a la primera opción cada vez que se entra */
    selected_index = 0;
    if (!display_lock())
        return;
    if (scr_settings)
    {
        lv_screen_load(scr_settings);
        refresh_ui(); // <-- Refrescar para aplicar el nuevo selected_index
    }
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
    if (selected_index == SETTING_BACK)
        return;

    values[selected_index] = !values[selected_index];

    /* Guardar en NVS según la opción */
    switch (selected_index)
    {
    case SETTING_ENCOUNTER_MODE:
        robot_settings_nvs_set(SETTINGS_KEY_ENCOUNTER, values[selected_index]);
        robot_network_set_enabled(values[selected_index]);
        break;
    case SETTING_PET_MODE:
        robot_settings_nvs_set(SETTINGS_KEY_PET, values[selected_index]);
        break;
    case SETTING_POMODORO:
        robot_settings_nvs_set(SETTINGS_KEY_POMODORO, values[selected_index]);
        break;
    case SETTING_SOUND:
        robot_settings_nvs_set(SETTINGS_KEY_SOUND, values[selected_index]);
        robot_audio_set_enabled(values[selected_index]);
        break;
    default:
        break;
    }

    if (!display_lock())
        return;
    refresh_ui();
    display_unlock();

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
