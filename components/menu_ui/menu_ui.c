/**
 * @file menu_ui.c
 * @brief Implementación de la pantalla de menú tipo carrusel con navegación táctil.
 *
 * DISTRIBUCIÓN DE PANTALLA (128x64 bicolor):
 * - Franja amarilla (`y = 0..15`): Título centrado de la opción activa.
 * - Zona azul (`y = 16..63`): Tres íconos visibles simultáneamente (anterior, activo grande, siguiente).
 */

#include "menu_ui.h"
#include "display.h"
#include "web_portal.h"
#include "esp_log.h"
#include <stdio.h>

static const char *TAG = "MENU_UI";

#define LCD_H_RES 128    /**< Resolución horizontal OLED en píxeles */
#define LCD_V_RES 64     /**< Resolución vertical OLED en píxeles */
#define YELLOW_BAR_H 16  /**< Altura de la franja amarilla superior */

static lv_obj_t *scr_menu = NULL;
static lv_obj_t *label_title = NULL;
static lv_obj_t *scr_info = NULL;
static lv_obj_t *icon_objs[MENU_ITEM_COUNT] = {0};
static lv_obj_t *icon_labels[MENU_ITEM_COUNT] = {0};
static int selected = 0;
static char main_robot_name[32] = "Ignacio";
static char company_ascii[48];

/** @brief Copia un texto a un buffer OLED descartando bytes no ASCII imprimibles. */
static void copy_ascii_text(char *dst, size_t dst_size, const char *src)
{
    if (!dst || dst_size == 0)
        return;
    size_t out = 0;
    for (size_t in = 0; src && src[in] != '\0' && out + 1 < dst_size; ++in)
    {
        unsigned char ch = (unsigned char)src[in];
        if (ch >= 0x20 && ch <= 0x7E)
            dst[out++] = (char)ch;
    }
    dst[out] = '\0';
}

/** @brief Títulos mostrados en la franja amarilla según la opción seleccionada. */
static const char *items_text[MENU_ITEM_COUNT] = {
    "Ignacio",
    "Musica",
    "Juegos",
    "Portal Web",
    "Configuracion",
    "Info"
};

/** @brief Símbolos vectoriales LVGL asociados a cada opción del menú. */
static const char *items_icon[MENU_ITEM_COUNT] = {
    LV_SYMBOL_HOME,     /**< Ignacio (Home / Compañero) */
    LV_SYMBOL_AUDIO,    /**< Música del Carnaval */
    LV_SYMBOL_PLAY,     /**< Juegos */
    LV_SYMBOL_WIFI,     /**< Portal Web / Punto de Acceso Wi-Fi */
    LV_SYMBOL_SETTINGS, /**< Configuración rápida */
    LV_SYMBOL_LIST      /**< Información del sistema */
};

/**
 * @brief Reposiciona y redimensiona los íconos según `selected` para generar el efecto carrusel.
 */
static void refresh_carousel(void)
{
    for (int i = 0; i < MENU_ITEM_COUNT; i++)
    {
        if (!icon_objs[i])
            continue;

        int offset = i - selected;
        int x_pos = 64 + (offset * 38);

        if (offset < -1 || offset > 1)
        {
            lv_obj_set_hidden(icon_objs[i], true);
            continue;
        }
        else
        {
            lv_obj_set_hidden(icon_objs[i], false);
        }

        bool is_sel = (offset == 0);
        int size = is_sel ? 28 : 18;

        lv_obj_set_size(icon_objs[i], size, size);
        lv_obj_set_pos(icon_objs[i], x_pos - (size / 2), 22 + (is_sel ? 0 : 4));

        lv_obj_set_style_radius(icon_objs[i], 6, 0);
        lv_obj_set_style_bg_color(icon_objs[i], is_sel ? lv_color_white() : lv_color_black(), 0);
        lv_obj_set_style_border_color(icon_objs[i], lv_color_white(), 0);
        lv_obj_set_style_border_width(icon_objs[i], is_sel ? 0 : 1, 0);

        if (icon_labels[i])
        {
            lv_obj_set_style_text_color(icon_labels[i],
                                        is_sel ? lv_color_black() : lv_color_white(), 0);
            lv_obj_center(icon_labels[i]);
        }
    }

    if (label_title)
    {
        if (selected == MENU_ITEM_IGNACIO)
        {
            char robot_name[64] = "Ignacio";
            web_portal_get_robot_name(robot_name, sizeof(robot_name));
            copy_ascii_text(main_robot_name, sizeof(main_robot_name), robot_name);
            items_text[MENU_ITEM_IGNACIO] = main_robot_name;
        }
        lv_label_set_text(label_title, items_text[selected]);
    }
}

/* ============================================================================
 * API PÚBLICA
 * ============================================================================ */

void menu_ui_create(void)
{
    if (!display_lock())
        return;

    scr_menu = lv_obj_create(NULL);
    lv_obj_set_style_bg_color(scr_menu, lv_color_black(), 0);
    lv_obj_set_style_bg_opa(scr_menu, LV_OPA_COVER, 0);

    /* Franja amarilla superior: título de la opción activa */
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

    label_title = lv_label_create(header);
    lv_label_set_text(label_title, items_text[0]);
    lv_obj_set_style_text_color(label_title, lv_color_white(), 0);
    lv_obj_center(label_title);

    /* Ficha de créditos dedicada, conservando el requisito ASCII de la OLED. */
    scr_info = lv_obj_create(NULL);
    lv_obj_set_style_bg_color(scr_info, lv_color_black(), 0);
    lv_obj_set_style_bg_opa(scr_info, LV_OPA_COVER, 0);
    lv_obj_t *info_title = lv_label_create(scr_info);
    lv_label_set_text(info_title, "INFO / CREDITOS");
    lv_obj_set_style_text_color(info_title, lv_color_white(), 0);
    lv_obj_set_style_text_font(info_title, &lv_font_montserrat_10, 0);
    lv_obj_align(info_title, LV_ALIGN_TOP_MID, 0, 0);

    lv_obj_t *info_body = lv_label_create(scr_info);
    lv_obj_set_style_text_color(info_body, lv_color_white(), 0);
    lv_obj_set_style_text_font(info_body, &lv_font_montserrat_10, 0);
    lv_label_set_long_mode(info_body, LV_LABEL_LONG_WRAP);
    lv_obj_set_width(info_body, 126);
    lv_obj_align(info_body, LV_ALIGN_TOP_LEFT, 1, 14);
    char name[32] = "Ignacio";
    char ascii_name[32];
    char info_text[128];
    web_portal_get_robot_name(name, sizeof(name));
    copy_ascii_text(ascii_name, sizeof(ascii_name), name);
    copy_ascii_text(company_ascii, sizeof(company_ascii), DEVELOPER_COMPANY_NAME);
    snprintf(info_text, sizeof(info_text), "Rodrigo Calle Condori\nOruro - Bolivia\n%s\nV1.0 / %s",
             company_ascii, ascii_name[0] ? ascii_name : "Ignacio");
    lv_label_set_text(info_body, info_text);

    /* Zona azul inferior: carrusel de íconos */
    for (int i = 0; i < MENU_ITEM_COUNT; i++)
    {
        lv_obj_t *icon_cont = lv_obj_create(scr_menu);
        lv_obj_set_style_pad_all(icon_cont, 0, 0);
        lv_obj_set_style_shadow_width(icon_cont, 0, 0);
        lv_obj_set_scrollable(icon_cont, false);

        lv_obj_t *icon_lbl = lv_label_create(icon_cont);
        lv_label_set_text(icon_lbl, items_icon[i]);
        lv_obj_set_style_text_font(icon_lbl, &lv_font_montserrat_14, 0);

        icon_objs[i] = icon_cont;
        icon_labels[i] = icon_lbl;
    }

    selected = 0;
    refresh_carousel();

    display_unlock();
    ESP_LOGI(TAG, "Menú carrusel creado con %d opciones", MENU_ITEM_COUNT);
}

void menu_ui_show(void)
{
    if (!display_lock())
        return;
    if (scr_menu)
        lv_screen_load(scr_menu);
    display_unlock();
}

/** @brief Actualiza el título de la opción principal sin enviar texto no ASCII a LVGL. */
void menu_ui_set_robot_name(const char *name)
{
    if (!name || !display_lock())
        return;
    copy_ascii_text(main_robot_name, sizeof(main_robot_name), name);
    items_text[MENU_ITEM_IGNACIO] = main_robot_name;
    if (selected == MENU_ITEM_IGNACIO && label_title)
        lv_label_set_text(label_title, main_robot_name);
    display_unlock();
}

/** @brief Carga la pantalla de créditos y sincroniza su apodo con NVS. */
void menu_ui_show_info(void)
{
    if (!scr_info || !display_lock())
        return;
    lv_obj_t *body = lv_obj_get_child(scr_info, 1);
    if (body)
    {
           char name[64] = "Ignacio";
        char info_text[128];
        web_portal_get_robot_name(name, sizeof(name));
           char ascii_name[32];
           copy_ascii_text(ascii_name, sizeof(ascii_name), name);
        copy_ascii_text(company_ascii, sizeof(company_ascii), DEVELOPER_COMPANY_NAME);
        snprintf(info_text, sizeof(info_text), "Rodrigo Calle Condori\nOruro - Bolivia\n%s\nV1.0 / %s",
               company_ascii, ascii_name[0] ? ascii_name : "Ignacio");
        lv_label_set_text(body, info_text);
    }
    lv_screen_load(scr_info);
    display_unlock();
}

void menu_ui_highlight(int index)
{
    if (index < 0 || index >= MENU_ITEM_COUNT)
        return;
    selected = index;

    if (!display_lock())
        return;
    refresh_carousel();
    display_unlock();
}

int menu_ui_get_selected(void)
{
    return selected;
}
