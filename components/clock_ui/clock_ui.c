/**
 * @file clock_ui.c
 * @brief Implementación visual de la pantalla de Reloj Digital en OLED bicolor (128x64).
 */

#include "clock_ui.h"
#include "robot_time.h"
#include "display.h"
#include "lvgl.h"
#include "esp_log.h"
#include <stdio.h>

static const char *TAG = "CLOCK_UI";

#define LCD_H_RES    128
#define YELLOW_BAR_H 16

static lv_obj_t *scr_clock   = NULL;
static lv_obj_t *lbl_date    = NULL;
static lv_obj_t *lbl_time    = NULL;
static lv_timer_t *clk_timer = NULL;

/** @brief Actualiza las etiquetas de fecha y hora leyendo `robot_time_get_local()`. */
static void refresh_clock_labels(void)
{
    if (!lbl_date || !lbl_time)
        return;

    struct tm ti;
    bool synced = robot_time_get_local(&ti);

    char date_buf[32];
    char time_buf[16];

    if (synced)
    {
        snprintf(date_buf, sizeof(date_buf), "%02d/%02d/%04d  NTP",
                 ti.tm_mday, ti.tm_mon + 1, ti.tm_year + 1900);
        snprintf(time_buf, sizeof(time_buf), "%02d:%02d:%02d",
                 ti.tm_hour, ti.tm_min, ti.tm_sec);
    }
    else
    {
        snprintf(date_buf, sizeof(date_buf), "RELOJ  SIN SYNC");
        snprintf(time_buf, sizeof(time_buf), "--:--:--");
    }

    lv_label_set_text(lbl_date, date_buf);
    lv_label_set_text(lbl_time, time_buf);
}

static void clock_timer_cb(lv_timer_t *t)
{
    (void)t;
    refresh_clock_labels();
}

/* ============================================================================
 * API PÚBLICA
 * ============================================================================ */

void clock_ui_create(void)
{
    if (!display_lock())
        return;

    scr_clock = lv_obj_create(NULL);
    lv_obj_set_style_bg_color(scr_clock, lv_color_black(), 0);
    lv_obj_set_style_bg_opa(scr_clock, LV_OPA_COVER, 0);

    /* Franja amarilla superior: Fecha y estado de sincronización */
    lv_obj_t *header = lv_obj_create(scr_clock);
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

    lbl_date = lv_label_create(header);
    lv_obj_set_style_text_color(lbl_date, lv_color_white(), 0);
    lv_obj_center(lbl_date);

    /* Área azul inferior: Hora digital */
    lbl_time = lv_label_create(scr_clock);
    lv_obj_set_style_text_color(lbl_time, lv_color_white(), 0);
    lv_obj_set_style_text_font(lbl_time, &lv_font_montserrat_28, 0);
    lv_obj_align(lbl_time, LV_ALIGN_CENTER, 0, 8);

    refresh_clock_labels();

    clk_timer = lv_timer_create(clock_timer_cb, 1000, NULL);
    lv_timer_pause(clk_timer);

    display_unlock();
    ESP_LOGI(TAG, "Pantalla de Reloj Digital creada");
}

void clock_ui_show(void)
{
    if (!display_lock())
        return;
    refresh_clock_labels();
    if (scr_clock)
        lv_screen_load(scr_clock);
    if (clk_timer)
    {
        lv_timer_reset(clk_timer);
        lv_timer_resume(clk_timer);
    }
    display_unlock();
}

void clock_ui_hide(void)
{
    if (!display_lock())
        return;
    if (clk_timer)
        lv_timer_pause(clk_timer);
    display_unlock();
}
