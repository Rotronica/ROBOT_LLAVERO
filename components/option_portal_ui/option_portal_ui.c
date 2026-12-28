/**
 * @file option_portal_ui.c
 * @brief Implementación visual del Portal Web con Código QR estándar legible por cámara móvil.
 *
 * REGLAS ÓPTICAS PARA OLED BICOLOR (128x64):
 * - El área azul comienza en `y = 16` y termina en `y = 63` (`48 px` de alto).
 * - El QR mide `46x46 px` (`y = 17..62`), quedando 100% en la zona azul sin invadir
 *   la franja amarilla (`y = 0..15`).
 * - Usa colores estándar de QR (`dark = negro`, `light = blanco`) con margen blanco de `2 px`
 *   (*quiet zone*) porque los escáneres de celular rechazan los QR invertidos.
 */

#include "option_portal_ui.h"
#include "display.h"
#include "lvgl.h"
#include "esp_log.h"
#include <stdio.h>
#include <string.h>

static const char *TAG = "PORTAL_UI";

#define LCD_H_RES    128
#define YELLOW_BAR_H 16
#define QR_SIZE_PX   46 /**< Cabe 100% dentro de los 48 px azules (`y = 17..62`) */

static lv_obj_t *scr_portal  = NULL;
static lv_obj_t *qr_code     = NULL;
static lv_obj_t *lbl_marquee = NULL;
static char current_ssid[24] = "IGNACIO-SETUP";

/**
 * @brief Actualiza el payload corto (`http://192.168.4.1`, 18 caracteres = QR Versión 1 21x21).
 */
static void update_qr_payload(void)
{
    if (!qr_code)
        return;

    const char *short_url = "http://192.168.4.1";
    lv_qrcode_update(qr_code, short_url, (uint32_t)strlen(short_url));
}

/**
 * @brief Refresca la marquesina deslizante de la franja amarilla con el SSID y la IP.
 */
static void refresh_yellow_marquee(const char *extra_status)
{
    if (!lbl_marquee)
        return;

    char banner[80];
    if (extra_status && extra_status[0] != '\0')
    {
        snprintf(banner, sizeof(banner), "%s - %s - 192.168.4.1   ",
                 extra_status, current_ssid);
    }
    else
    {
        snprintf(banner, sizeof(banner), "%s - 192.168.4.1   ", current_ssid);
    }
    lv_label_set_text(lbl_marquee, banner);
}

/* ============================================================================
 * API PÚBLICA
 * ============================================================================ */

void option_portal_ui_create(void)
{
    if (!display_lock())
        return;

    scr_portal = lv_obj_create(NULL);
    lv_obj_set_style_bg_color(scr_portal, lv_color_black(), 0);
    lv_obj_set_style_bg_opa(scr_portal, LV_OPA_COVER, 0);

    /* --- Franja amarilla superior (`y = 0..15`): Marquesina deslizante --- */
    lv_obj_t *header = lv_obj_create(scr_portal);
    lv_obj_set_size(header, LCD_H_RES, YELLOW_BAR_H);
    lv_obj_align(header, LV_ALIGN_TOP_MID, 0, 0);
    lv_obj_set_style_bg_color(header, lv_color_black(), 0);
    lv_obj_set_style_bg_opa(header, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(header, 0, 0);
    lv_obj_set_style_radius(header, 0, 0);
    lv_obj_set_style_pad_all(header, 0, 0);
    lv_obj_set_scrollable(header, false);

    lbl_marquee = lv_label_create(header);
    lv_obj_set_width(lbl_marquee, LCD_H_RES - 4);
    lv_label_set_long_mode(lbl_marquee, LV_LABEL_LONG_SCROLL_CIRCULAR);
    lv_obj_set_style_text_color(lbl_marquee, lv_color_white(), 0);
    lv_obj_set_style_anim_duration(lbl_marquee, 4500, 0);
    lv_obj_align(lbl_marquee, LV_ALIGN_CENTER, 0, 0);
    refresh_yellow_marquee(NULL);

    /* --- Zona azul (`y = 17..62`): QR estándar (negro sobre blanco) con quiet zone --- */
    qr_code = lv_qrcode_create(scr_portal);
    lv_qrcode_set_size(qr_code, QR_SIZE_PX);
    lv_qrcode_set_dark_color(qr_code, lv_color_black());  /* Módulos oscuros estándar */
    lv_qrcode_set_light_color(qr_code, lv_color_white()); /* Fondo claro estándar */
    lv_obj_set_style_border_color(qr_code, lv_color_white(), 0);
    lv_obj_set_style_border_width(qr_code, 2, 0);         /* Quiet zone obligatoria */
    lv_obj_set_pos(qr_code, (LCD_H_RES - QR_SIZE_PX) / 2, 17);
    update_qr_payload();

    display_unlock();
    ESP_LOGI(TAG, "Pantalla Portal Web (QR 46x46 en zona azul + marquesina) creada");
}

void option_portal_ui_show(void)
{
    if (!display_lock())
        return;
    if (scr_portal)
    {
        refresh_yellow_marquee(NULL);
        lv_screen_load(scr_portal);
    }
    display_unlock();
}

void option_portal_ui_set_ssid(const char *ssid_text)
{
    if (!ssid_text)
        return;

    const char *clean = ssid_text;
    if (strncmp(clean, "Red: ", 5) == 0)
        clean += 5;

    strncpy(current_ssid, clean, sizeof(current_ssid) - 1);
    current_ssid[sizeof(current_ssid) - 1] = '\0';

    if (!display_lock())
        return;

    refresh_yellow_marquee(NULL);
    update_qr_payload();

    display_unlock();
}

void option_portal_ui_set_status(const char *status_text)
{
    if (!display_lock())
        return;

    if (status_text && (strstr(status_text, "conectado") || strstr(status_text, "guardados") || strstr(status_text, "reiniciado")))
    {
        refresh_yellow_marquee(status_text);
    }
    else
    {
        refresh_yellow_marquee(NULL);
    }

    display_unlock();
}
