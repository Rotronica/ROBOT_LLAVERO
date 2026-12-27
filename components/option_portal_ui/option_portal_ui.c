/**
 * @file option_portal_ui.c
 * @brief Implementación visual de la pantalla del Portal Web en OLED bicolor (128x64).
 *
 * DISTRIBUCIÓN EN PANTALLA:
 * - Franja amarilla (`y = 0..15`): Ícono Wi-Fi + título `"PORTAL WEB"`.
 * - Zona azul (`y = 16..63`):
 *     * Línea 1 (`y = 19`): `"WiFi: IGNACIO-SETUP"`
 *     * Línea 2 (`y = 33`): `"IP: 192.168.4.1"`
 *     * Línea 3 (`y = 49`): Estado dinámico (`"Manten para salir"` / `"AP Activo"`)
 */

#include "option_portal_ui.h"
#include "display.h"
#include "lvgl.h"
#include "esp_log.h"

static const char *TAG = "PORTAL_UI";

#define LCD_H_RES 128
#define YELLOW_BAR_H 16

static lv_obj_t *scr_portal = NULL;
static lv_obj_t *lbl_ssid = NULL;
static lv_obj_t *lbl_ip = NULL;
static lv_obj_t *lbl_status = NULL;

void option_portal_ui_create(void)
{
    if (!display_lock())
        return;

    scr_portal = lv_obj_create(NULL);
    lv_obj_set_style_bg_color(scr_portal, lv_color_black(), 0);
    lv_obj_set_style_bg_opa(scr_portal, LV_OPA_COVER, 0);

    /* --- Franja amarilla superior: Encabezado --- */
    lv_obj_t *header = lv_obj_create(scr_portal);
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

    lv_obj_t *lbl_title = lv_label_create(header);
    lv_label_set_text(lbl_title, LV_SYMBOL_WIFI " PORTAL WEB");
    lv_obj_set_style_text_color(lbl_title, lv_color_white(), 0);
    lv_obj_center(lbl_title);

    /* --- Zona azul inferior: Datos de acceso AP e IP --- */
    lbl_ssid = lv_label_create(scr_portal);
    lv_label_set_text(lbl_ssid, "Red: IGNACIO-SETUP");
    lv_obj_set_style_text_color(lbl_ssid, lv_color_white(), 0);
    lv_obj_align(lbl_ssid, LV_ALIGN_TOP_MID, 0, 20);

    lbl_ip = lv_label_create(scr_portal);
    lv_label_set_text(lbl_ip, "IP: 192.168.4.1");
    lv_obj_set_style_text_color(lbl_ip, lv_color_white(), 0);
    lv_obj_align(lbl_ip, LV_ALIGN_TOP_MID, 0, 34);

    lbl_status = lv_label_create(scr_portal);
    lv_label_set_text(lbl_status, "Manten para salir");
    lv_obj_set_style_text_color(lbl_status, lv_color_white(), 0);
    lv_obj_align(lbl_status, LV_ALIGN_TOP_MID, 0, 49);

    display_unlock();
    ESP_LOGI(TAG, "Pantalla Portal Web creada");
}

void option_portal_ui_show(void)
{
    if (!display_lock())
        return;
    if (scr_portal)
        lv_screen_load(scr_portal);
    display_unlock();
}

void option_portal_ui_set_status(const char *status_text)
{
    if (!status_text || !lbl_status)
        return;
    if (!display_lock())
        return;
    lv_label_set_text(lbl_status, status_text);
    display_unlock();
}
