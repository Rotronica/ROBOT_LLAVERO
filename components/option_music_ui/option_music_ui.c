#include "option_music_ui.h"
#include "display.h"
#include "esp_log.h"
#include "lvgl.h"

static const char *TAG = "MUSIC_UI";

#define LCD_H_RES 128
#define LCD_V_RES 64
#define YELLOW_BAR_H 16
#define EQ_BAR_COUNT 10

static lv_obj_t *scr_music = NULL;
static lv_obj_t *label_title = NULL;
static lv_obj_t *eq_bars[EQ_BAR_COUNT] = {0};
static lv_obj_t *groove_1 = NULL;
static lv_obj_t *groove_2 = NULL;
static lv_obj_t *progress_bar = NULL;
static lv_obj_t *label_play = NULL;

/* ============================================================
 * Callbacks de animación
 * ============================================================ */
static void anim_marquee_cb(void *var, int32_t v)
{
    lv_obj_set_x((lv_obj_t *)var, v);
}

/* Solo modifica altura y posición Y, respetando la X original de cada barra */
static void anim_bar_cb(void *var, int32_t v)
{
    lv_obj_t *bar = (lv_obj_t *)var;
    lv_obj_set_height(bar, v);
    lv_obj_set_y(bar, 22 - v); // Base fija en y = 22 dentro del área azul
}

/* Gira los surcos del vinilo sin consumir CPU en transformaciones de matriz */
static void anim_disc_spin_cb(void *var, int32_t v)
{
    lv_arc_set_rotation(groove_1, v);
    lv_arc_set_rotation(groove_2, v + 180);
}

static void start_title_marquee(void)
{
    if (!label_title)
        return;
    lv_anim_del(label_title, NULL);

    lv_obj_update_layout(label_title);
    int32_t text_w = lv_obj_get_width(label_title);

    lv_anim_t marquee;
    lv_anim_init(&marquee);
    lv_anim_set_var(&marquee, label_title);
    lv_anim_set_exec_cb(&marquee, anim_marquee_cb);
    lv_anim_set_values(&marquee, LCD_H_RES, -text_w);
    lv_anim_set_duration(&marquee, 5500);
    lv_anim_set_repeat_count(&marquee, LV_ANIM_REPEAT_INFINITE);
    lv_anim_start(&marquee);
}

/* ============================================================
 * Creación de interfaz
 * ============================================================ */
void option_music_ui_create(void)
{
    if (!display_lock())
        return;

    scr_music = lv_obj_create(NULL);
    lv_obj_set_style_bg_color(scr_music, lv_color_black(), 0);
    lv_obj_set_style_bg_opa(scr_music, LV_OPA_COVER, 0);
    lv_obj_set_scrollbar_mode(scr_music, LV_SCROLLBAR_MODE_OFF);

    /* ============================================================
     * 1. FRANJA AMARILLA (y = 0..15) -> Solo nombre de la canción
     * ============================================================ */
    lv_obj_t *header = lv_obj_create(scr_music);
    lv_obj_set_size(header, LCD_H_RES, YELLOW_BAR_H);
    lv_obj_set_pos(header, 0, 0);
    lv_obj_set_style_bg_color(header, lv_color_black(), 0);
    lv_obj_set_style_bg_opa(header, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(header, 1, 0);
    lv_obj_set_style_border_side(header, LV_BORDER_SIDE_BOTTOM, 0);
    lv_obj_set_style_border_color(header, lv_color_white(), 0);
    lv_obj_set_style_radius(header, 0, 0);
    lv_obj_set_style_pad_all(header, 0, 0);
    lv_obj_set_scrollable(header, false);

    label_title = lv_label_create(header);
    lv_label_set_text(label_title, "DIABLADA DE ORURO");
    lv_obj_set_style_text_color(label_title, lv_color_white(), 0);
    lv_obj_align(label_title, LV_ALIGN_LEFT_MID, 4, -1);
    start_title_marquee();

    /* ============================================================
     * 2. ZONA AZUL (y = 16..63, alto = 48px)
     * ============================================================ */
    lv_obj_t *body = lv_obj_create(scr_music);
    lv_obj_set_size(body, LCD_H_RES, LCD_V_RES - YELLOW_BAR_H);
    lv_obj_set_pos(body, 0, YELLOW_BAR_H);
    lv_obj_set_style_bg_color(body, lv_color_black(), 0);
    lv_obj_set_style_bg_opa(body, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(body, 0, 0);
    lv_obj_set_style_radius(body, 0, 0);
    lv_obj_set_style_pad_all(body, 0, 0);
    lv_obj_set_scrollable(body, false);

    /* --- IZQUIERDA: Carátula blanca + Disco de vinilo (42x42 px) --- */
    lv_obj_t *album_card = lv_obj_create(body);
    lv_obj_set_size(album_card, 42, 42);
    lv_obj_set_pos(album_card, 4, 3);
    lv_obj_set_style_bg_color(album_card, lv_color_white(), 0);
    lv_obj_set_style_bg_opa(album_card, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(album_card, 4, 0);
    lv_obj_set_style_border_width(album_card, 0, 0);
    lv_obj_set_style_pad_all(album_card, 0, 0);
    lv_obj_set_scrollable(album_card, false);

    // Disco negro interior
    lv_obj_t *disc = lv_obj_create(album_card);
    lv_obj_set_size(disc, 32, 32);
    lv_obj_center(disc);
    lv_obj_set_style_radius(disc, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_color(disc, lv_color_black(), 0);
    lv_obj_set_style_bg_opa(disc, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(disc, 0, 0);
    lv_obj_set_style_pad_all(disc, 0, 0);
    lv_obj_set_scrollable(disc, false);

    // Surco blanco 1 (Arco superior)
    groove_1 = lv_arc_create(disc);
    lv_obj_set_size(groove_1, 24, 24);
    lv_obj_center(groove_1);
    lv_arc_set_bg_angles(groove_1, 0, 0);
    lv_arc_set_angles(groove_1, 200, 290);
    lv_obj_remove_style(groove_1, NULL, LV_PART_KNOB);
    lv_obj_set_style_arc_color(groove_1, lv_color_white(), LV_PART_INDICATOR);
    lv_obj_set_style_arc_width(groove_1, 2, LV_PART_INDICATOR);

    // Surco blanco 2 (Arco inferior opuesto)
    groove_2 = lv_arc_create(disc);
    lv_obj_set_size(groove_2, 18, 18);
    lv_obj_center(groove_2);
    lv_arc_set_bg_angles(groove_2, 0, 0);
    lv_arc_set_angles(groove_2, 20, 110);
    lv_obj_remove_style(groove_2, NULL, LV_PART_KNOB);
    lv_obj_set_style_arc_color(groove_2, lv_color_white(), LV_PART_INDICATOR);
    lv_obj_set_style_arc_width(groove_2, 2, LV_PART_INDICATOR);

    // Etiqueta central blanca + agujero negro
    lv_obj_t *center_lbl = lv_obj_create(disc);
    lv_obj_set_size(center_lbl, 10, 10);
    lv_obj_center(center_lbl);
    lv_obj_set_style_radius(center_lbl, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_color(center_lbl, lv_color_white(), 0);
    lv_obj_set_style_border_width(center_lbl, 0, 0);

    lv_obj_t *hole = lv_obj_create(center_lbl);
    lv_obj_set_size(hole, 4, 4);
    lv_obj_center(hole);
    lv_obj_set_style_radius(hole, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_color(hole, lv_color_black(), 0);
    lv_obj_set_style_border_width(hole, 0, 0);

    // Animación de giro continuo del vinilo
    lv_anim_t spin_anim;
    lv_anim_init(&spin_anim);
    lv_anim_set_var(&spin_anim, groove_1);
    lv_anim_set_exec_cb(&spin_anim, anim_disc_spin_cb);
    lv_anim_set_values(&spin_anim, 0, 360);
    lv_anim_set_duration(&spin_anim, 2500);
    lv_anim_set_repeat_count(&spin_anim, LV_ANIM_REPEAT_INFINITE);
    lv_anim_start(&spin_anim);

    /* --- DERECHA SUPERIOR: Ecualizador de 10 barras (x = 54..122, y = 3..22) --- */
    const uint8_t init_h[EQ_BAR_COUNT] = {6, 10, 15, 18, 12, 19, 14, 9, 13, 7};
    for (int i = 0; i < EQ_BAR_COUNT; i++)
    {
        eq_bars[i] = lv_obj_create(body);
        lv_obj_set_size(eq_bars[i], 5, init_h[i]);
        lv_obj_set_pos(eq_bars[i], 54 + (i * 7), 22 - init_h[i]);
        lv_obj_set_style_bg_color(eq_bars[i], lv_color_white(), 0);
        lv_obj_set_style_bg_opa(eq_bars[i], LV_OPA_COVER, 0);
        lv_obj_set_style_border_width(eq_bars[i], 0, 0);
        lv_obj_set_style_radius(eq_bars[i], 0, 0);

        lv_anim_t eq_anim;
        lv_anim_init(&eq_anim);
        lv_anim_set_var(&eq_anim, eq_bars[i]);
        lv_anim_set_exec_cb(&eq_anim, anim_bar_cb);
        lv_anim_set_values(&eq_anim, 3, 19);
        lv_anim_set_duration(&eq_anim, 180 + ((i % 4) * 55));
        lv_anim_set_playback_duration(&eq_anim, 180 + ((i % 4) * 55));
        lv_anim_set_repeat_count(&eq_anim, LV_ANIM_REPEAT_INFINITE);
        lv_anim_start(&eq_anim);
    }

    /* --- DERECHA MEDIO: Barra de progreso (x = 54..122, y = 25) --- */
    progress_bar = lv_bar_create(body);
    lv_obj_set_size(progress_bar, 69, 3);
    lv_obj_set_pos(progress_bar, 54, 25);
    lv_bar_set_range(progress_bar, 0, 100);
    lv_bar_set_value(progress_bar, 45, LV_ANIM_OFF);
    lv_obj_set_style_bg_color(progress_bar, lv_color_black(), LV_PART_MAIN);
    lv_obj_set_style_border_color(progress_bar, lv_color_white(), LV_PART_MAIN);
    lv_obj_set_style_border_width(progress_bar, 1, LV_PART_MAIN);
    lv_obj_set_style_radius(progress_bar, 0, LV_PART_MAIN);
    lv_obj_set_style_bg_color(progress_bar, lv_color_white(), LV_PART_INDICATOR);
    lv_obj_set_style_radius(progress_bar, 0, LV_PART_INDICATOR);

    /* --- DERECHA INFERIOR: Controles Prev / Play-Pause / Next (y = 30..46) --- */
    // Botón Anterior
    lv_obj_t *btn_prev = lv_obj_create(body);
    lv_obj_set_size(btn_prev, 13, 13);
    lv_obj_set_pos(btn_prev, 61, 32);
    lv_obj_set_style_radius(btn_prev, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_color(btn_prev, lv_color_black(), 0);
    lv_obj_set_style_border_color(btn_prev, lv_color_white(), 0);
    lv_obj_set_style_border_width(btn_prev, 1, 0);
    lv_obj_set_style_pad_all(btn_prev, 0, 0);
    lv_obj_set_scrollable(btn_prev, false);

    lv_obj_t *lbl_prev = lv_label_create(btn_prev);
    lv_label_set_text(lbl_prev, LV_SYMBOL_PREV);
    lv_obj_set_style_text_color(lbl_prev, lv_color_white(), 0);
    lv_obj_center(lbl_prev);

    // Botón Central Play/Pause (más grande, estilo referencia)
    lv_obj_t *btn_play = lv_obj_create(body);
    lv_obj_set_size(btn_play, 17, 17);
    lv_obj_set_pos(btn_play, 80, 30);
    lv_obj_set_style_radius(btn_play, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_color(btn_play, lv_color_white(), 0);
    lv_obj_set_style_border_width(btn_play, 0, 0);
    lv_obj_set_style_pad_all(btn_play, 0, 0);
    lv_obj_set_scrollable(btn_play, false);

    label_play = lv_label_create(btn_play);
    lv_label_set_text(label_play, LV_SYMBOL_PAUSE);
    lv_obj_set_style_text_color(label_play, lv_color_black(), 0);
    lv_obj_center(label_play);

    // Botón Siguiente
    lv_obj_t *btn_next = lv_obj_create(body);
    lv_obj_set_size(btn_next, 13, 13);
    lv_obj_set_pos(btn_next, 103, 32);
    lv_obj_set_style_radius(btn_next, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_color(btn_next, lv_color_black(), 0);
    lv_obj_set_style_border_color(btn_next, lv_color_white(), 0);
    lv_obj_set_style_border_width(btn_next, 1, 0);
    lv_obj_set_style_pad_all(btn_next, 0, 0);
    lv_obj_set_scrollable(btn_next, false);
    lv_obj_t *lbl_next = lv_label_create(btn_next);
    lv_label_set_text(lbl_next, LV_SYMBOL_NEXT);
    lv_obj_set_style_text_color(lbl_next, lv_color_white(), 0);
    lv_obj_center(lbl_next);
    display_unlock();
    ESP_LOGI(TAG, "Reproductor UI estilo referencia creado");
}
/* ============================================================
• Funciones de control desde tu tarea de audio (buzzer)
• ============================================================ */
void option_music_ui_show(void)
{
    if (!display_lock())
        return;
    if (scr_music)
        lv_screen_load(scr_music);
    display_unlock();
}
void option_music_ui_set_title(const char *title)
{
    if (!display_lock())
        return;
    if (label_title)
    {
        lv_label_set_text(label_title, title);
        start_title_marquee();
    }
    display_unlock();
}
void option_music_ui_set_progress(uint8_t percent)
{
    if (!display_lock())
        return;
    if (progress_bar)
    {
        if (percent > 100)
            percent = 100;
        lv_bar_set_value(progress_bar, percent, LV_ANIM_OFF);
    }
    display_unlock();
}
void option_music_ui_set_playing(bool playing)
{
    if (!display_lock())
        return;
    if (label_play)
    {
        lv_label_set_text(label_play, playing ? LV_SYMBOL_PAUSE : LV_SYMBOL_PLAY);
    }
    display_unlock();
}