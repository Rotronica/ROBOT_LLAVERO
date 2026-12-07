#include "menu_ui.h"
#include "display.h"
#include "esp_log.h"

static const char *TAG = "MENU_UI";

/* ============================================================
 * Layout de la pantalla
 * ============================================================ */
#define LCD_H_RES 128
#define LCD_V_RES 64
#define YELLOW_BAR_H 16 /* Franja amarilla superior del SSD1306 bicolor */

/* Estado interno */
static lv_obj_t *scr_menu = NULL;
static lv_obj_t *menu_btns[MENU_ITEM_COUNT] = {0};
static int selected = 0;

/* Texto de cada opción. El orden debe coincidir con menu_item_t. */
static const char *items[MENU_ITEM_COUNT] = {
    "Modo Ojos",
    "Animacion 3D",
    "Brillo OLED",
    "Info Sistema"};

/**
 * Repinta el resaltado de todos los botones.
 * Se llama tras cada cambio de índice. Debe ejecutarse con el lock tomado.
 */
static void refresh_highlight(void)
{
    for (int i = 0; i < MENU_ITEM_COUNT; i++)
    {
        if (!menu_btns[i])
            continue;

        bool sel = (i == selected);
        lv_obj_set_style_bg_color(menu_btns[i],
                                  sel ? lv_color_white() : lv_color_black(), 0);

        lv_obj_t *label = lv_obj_get_child(menu_btns[i], 0);
        if (label)
        {
            lv_obj_set_style_text_color(label,
                                        sel ? lv_color_black() : lv_color_white(), 0);
        }

        // NUEVO: si este botón es el seleccionado, asegurar que sea visible
        if (sel)
        {
            lv_obj_scroll_to_view(menu_btns[i], LV_ANIM_ON);
        }
    }
}

/* ============================================================
 * API pública
 * ============================================================ */

void menu_ui_create(void)
{
    if (!display_lock())
        return;

    scr_menu = lv_obj_create(NULL);
    lv_obj_set_style_bg_color(scr_menu, lv_color_black(), 0);
    lv_obj_set_style_bg_opa(scr_menu, LV_OPA_COVER, 0);

    /* --- Encabezado (franja amarilla) --- */
    lv_obj_t *header = lv_obj_create(scr_menu);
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
    lv_label_set_text(title, "OPCIONES");
    lv_obj_set_style_text_color(title, lv_color_white(), 0);
    lv_obj_center(title);

    /* --- Lista de opciones (zona azul) --- */
    lv_obj_t *list = lv_obj_create(scr_menu);
    lv_obj_set_size(list, LCD_H_RES, LCD_V_RES - YELLOW_BAR_H);
    lv_obj_align(list, LV_ALIGN_BOTTOM_MID, 0, 0);
    lv_obj_set_flex_flow(list, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_bg_color(list, lv_color_black(), 0);
    lv_obj_set_style_bg_opa(list, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(list, 0, 0);
    lv_obj_set_style_radius(list, 0, 0);
    lv_obj_set_style_pad_hor(list, 2, 0);
    lv_obj_set_style_pad_ver(list, 2, 0);
    lv_obj_set_style_pad_row(list, 1, 0);

    for (int i = 0; i < MENU_ITEM_COUNT; i++)
    {
        lv_obj_t *btn = lv_button_create(list);
        lv_obj_set_width(btn, lv_pct(100));
        lv_obj_set_style_radius(btn, 0, 0);
        lv_obj_set_style_shadow_width(btn, 0, 0);
        lv_obj_set_style_pad_ver(btn, 1, 0);
        lv_obj_set_style_pad_hor(btn, 3, 0);
        lv_obj_set_style_bg_opa(btn, LV_OPA_COVER, 0);

        lv_obj_t *label = lv_label_create(btn);
        lv_label_set_text(label, items[i]);

        menu_btns[i] = btn;
    }

    refresh_highlight();

    display_unlock();
    ESP_LOGI(TAG, "Pantalla de menu creada");
}

void menu_ui_show(void)
{
    if (!display_lock())
        return;
    if (scr_menu)
        lv_screen_load(scr_menu);
    display_unlock();
}

void menu_ui_highlight(int index)
{
    if (index < 0 || index >= MENU_ITEM_COUNT)
        return;
    selected = index;

    if (!display_lock())
        return;
    refresh_highlight();
    display_unlock();
}

int menu_ui_get_selected(void)
{
    return selected;
}