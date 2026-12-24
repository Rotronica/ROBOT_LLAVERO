#pragma once
#include "lvgl.h"

/**
 * @file eyes_encounter_anims.h
 * @brief Animaciones exclusivas para el Modo Encuentro y Modo Banda de Carnaval.
 * Separado de eyes_ui.c para mantener el código modular y fácil de mantener.
 */

/* Geometría compartida con eyes_ui.c */
#define ENC_EYE_W 26
#define ENC_EYE_H 32
#define ENC_EYE_OFFSET_X 24
#define ENC_EYE_OFFSET_Y 8

/**
 * @brief Variables de control para alternar entre Diablito Bailando y Fuegos Artificiales.
 */
static lv_timer_t *enc_party_cycle_timer = NULL;
static lv_obj_t *enc_party_eye_l = NULL;
static lv_obj_t *enc_party_eye_r = NULL;
static lv_obj_t *enc_party_layer = NULL;
static bool enc_party_show_fireworks = false;

static inline void enc_anim_fw_x_cb(void *var, int32_t v) { lv_obj_set_x((lv_obj_t *)var, v); }
static inline void enc_anim_fw_y_cb(void *var, int32_t v) { lv_obj_set_y((lv_obj_t *)var, v); }
static inline void enc_anim_horn_sway_cb(void *var, int32_t v) { lv_obj_set_style_transform_rotation((lv_obj_t *)var, v, 0); }

/* Callbacks auxiliares de animación */
static inline void enc_anim_x_l_cb(void *var, int32_t v) { lv_obj_set_x((lv_obj_t *)var, -ENC_EYE_OFFSET_X + v); }
static inline void enc_anim_x_r_cb(void *var, int32_t v) { lv_obj_set_x((lv_obj_t *)var, ENC_EYE_OFFSET_X + v); }
static inline void enc_anim_y_cb(void *var, int32_t v) { lv_obj_set_y((lv_obj_t *)var, ENC_EYE_OFFSET_Y + v); }
static inline void enc_anim_scale_cb(void *var, int32_t v) { lv_obj_set_style_transform_scale((lv_obj_t *)var, v, 0); }
static inline void enc_anim_rot_cb(void *var, int32_t v) { lv_obj_set_style_transform_rotation((lv_obj_t *)var, v, 0); }





/**
 * 1. RADAR (Fase FAR): Visor estrecho escaneando el entorno de lado a lado.
 */
static inline void eyes_anim_start_radar(lv_obj_t *eye_l, lv_obj_t *eye_r)
{
    lv_obj_set_height(eye_l, 14);
    lv_obj_set_height(eye_r, 14);
    lv_obj_set_style_radius(eye_l, 4, 0);
    lv_obj_set_style_radius(eye_r, 4, 0);

    lv_anim_t scan;
    lv_anim_init(&scan);
    lv_anim_set_values(&scan, -11, 11);
    lv_anim_set_duration(&scan, 650);
    lv_anim_set_playback_duration(&scan, 650);
    lv_anim_set_path_cb(&scan, lv_anim_path_ease_in_out);
    lv_anim_set_repeat_count(&scan, LV_ANIM_REPEAT_INFINITE);

    lv_anim_set_var(&scan, eye_l);
    lv_anim_set_exec_cb(&scan, enc_anim_x_l_cb);
    lv_anim_start(&scan);

    lv_anim_set_var(&scan, eye_r);
    lv_anim_set_exec_cb(&scan, enc_anim_x_r_cb);
    lv_anim_start(&scan);
}

/**
 * 2. ALERT (Fase MEDIUM): Ojos bien abiertos de asombro "¡Ahí está!" con salto.
 */
static inline void eyes_anim_start_alert(lv_obj_t *eye_l, lv_obj_t *eye_r)
{
    lv_obj_set_size(eye_l, ENC_EYE_W + 2, ENC_EYE_H + 4);
    lv_obj_set_size(eye_r, ENC_EYE_W + 2, ENC_EYE_H + 4);
    lv_obj_set_style_radius(eye_l, 12, 0);
    lv_obj_set_style_radius(eye_r, 12, 0);

    lv_anim_t jump;
    lv_anim_init(&jump);
    lv_anim_set_exec_cb(&jump, enc_anim_y_cb);
    lv_anim_set_values(&jump, 0, -6);
    lv_anim_set_duration(&jump, 160);
    lv_anim_set_playback_duration(&jump, 160);
    lv_anim_set_repeat_delay(&jump, 600);
    lv_anim_set_repeat_count(&jump, LV_ANIM_REPEAT_INFINITE);

    lv_anim_set_var(&jump, eye_l);
    lv_anim_start(&jump);
    lv_anim_set_var(&jump, eye_r);
    lv_anim_start(&jump);
}

/**
 * 3. EXCITED (Fase NEAR): Sonrisa radiante con vibración rápida antes de tocar.
 */
static inline void eyes_anim_start_excited(lv_obj_t *eye_l, lv_obj_t *eye_r, lv_obj_t *cheek_l, lv_obj_t *cheek_r)
{
    lv_obj_set_style_radius(eye_l, ENC_EYE_W / 2, 0);
    lv_obj_set_style_radius(eye_r, ENC_EYE_W / 2, 0);
    lv_obj_set_pos(cheek_l, -4, 13);
    lv_obj_set_pos(cheek_r, -4, 13);

    lv_anim_t bounce;
    lv_anim_init(&bounce);
    lv_anim_set_exec_cb(&bounce, enc_anim_y_cb);
    lv_anim_set_values(&bounce, 3, -5);
    lv_anim_set_duration(&bounce, 140);
    lv_anim_set_playback_duration(&bounce, 140);
    lv_anim_set_repeat_count(&bounce, LV_ANIM_REPEAT_INFINITE);

    lv_anim_set_var(&bounce, eye_l);
    lv_anim_start(&bounce);
    lv_anim_set_var(&bounce, eye_r);
    lv_anim_start(&bounce);
}

/**
 * @brief Dispara la explosión radial de uno de los 3 fuegos artificiales en la zona azul.
 * @param fw Contenedor del fuego artificial (18x18 px, con 8 chispas hijas).
 * @param delay_ms Retardo inicial para escalonar los estallidos.
 */
static inline void enc_trigger_firework_burst(lv_obj_t *fw, uint32_t delay_ms)
{
    /* Vectores unitarios aproximados para 8 direcciones (N, NE, E, SE, S, SO, O, NO) */
    const int dx[8] = {0, 8, 11, 8, 0, -8, -11, -8};
    const int dy[8] = {-11, -8, 0, 8, 11, 8, 0, -8};
    const int cx = 12; /* Centro del contenedor 26x26 */
    const int cy = 12;

    for (int i = 0; i < 8; i++)
    {
        lv_obj_t *spark = lv_obj_get_child(fw, i);
        if (!spark)
            continue;

        lv_anim_del(spark, NULL);
        lv_obj_set_pos(spark, cx, cy);

        lv_anim_t ax;
        lv_anim_init(&ax);
        lv_anim_set_var(&ax, spark);
        lv_anim_set_exec_cb(&ax, enc_anim_fw_x_cb);
        lv_anim_set_values(&ax, cx, cx + dx[i]);
        lv_anim_set_duration(&ax, 550);
        lv_anim_set_delay(&ax, delay_ms);
        lv_anim_set_path_cb(&ax, lv_anim_path_ease_out);
        lv_anim_set_repeat_delay(&ax, 250);
        lv_anim_set_repeat_count(&ax, LV_ANIM_REPEAT_INFINITE);
        lv_anim_start(&ax);

        lv_anim_t ay;
        lv_anim_init(&ay);
        lv_anim_set_var(&ay, spark);
        lv_anim_set_exec_cb(&ay, enc_anim_fw_y_cb);
        lv_anim_set_values(&ay, cy, cy + dy[i]);
        lv_anim_set_duration(&ay, 550);
        lv_anim_set_delay(&ay, delay_ms);
        lv_anim_set_path_cb(&ay, lv_anim_path_ease_out);
        lv_anim_set_repeat_delay(&ay, 250);
        lv_anim_set_repeat_count(&ay, LV_ANIM_REPEAT_INFINITE);
        lv_anim_start(&ay);
    }
}

/**
 * @brief Aplica la sub-escena activa de PARTY:
 *        `false` = Diablito feliz con cuernos bailando | `true` = Fuegos artificiales reventando.
 */
static inline void enc_apply_party_subscene(void)
{
    if (!enc_party_layer || !enc_party_eye_l || !enc_party_eye_r)
        return;

    lv_obj_t *horn_l = lv_obj_get_child(enc_party_layer, 0);
    lv_obj_t *horn_r = lv_obj_get_child(enc_party_layer, 1);

    if (!enc_party_show_fireworks)
    {
        /* ESCENA 1: DIABLITO FELIZ CON CUERNOS BAILANDO */
        lv_obj_set_hidden(enc_party_eye_l, false);
        lv_obj_set_hidden(enc_party_eye_r, false);
        if (horn_l) lv_obj_set_hidden(horn_l, false);
        if (horn_r) lv_obj_set_hidden(horn_r, false);

        /* Ocultar los 3 fuegos artificiales */
        for (int f = 0; f < 3; f++)
        {
            lv_obj_t *fw = lv_obj_get_child(enc_party_layer, 2 + f);
            if (fw) lv_obj_set_hidden(fw, true);
        }

        /* Ojos arqueados (^ ^) saltando */
        lv_obj_set_style_radius(enc_party_eye_l, ENC_EYE_W / 2, 0);
        lv_obj_set_style_radius(enc_party_eye_r, ENC_EYE_W / 2, 0);
        lv_obj_t *cheek_l = lv_obj_get_child(enc_party_eye_l, 1);
        lv_obj_t *cheek_r = lv_obj_get_child(enc_party_eye_r, 1);
        if (cheek_l && cheek_r)
        {
            lv_obj_set_pos(cheek_l, -4, 13);
            lv_obj_set_pos(cheek_r, -4, 13);
        }

        lv_anim_del(enc_party_eye_l, NULL);
        lv_anim_del(enc_party_eye_r, NULL);
        lv_anim_t bounce;
        lv_anim_init(&bounce);
        lv_anim_set_exec_cb(&bounce, enc_anim_y_cb);
        lv_anim_set_values(&bounce, 3, -5);
        lv_anim_set_duration(&bounce, 202);
        lv_anim_set_playback_duration(&bounce, 203);
        lv_anim_set_path_cb(&bounce, lv_anim_path_ease_in_out);
        lv_anim_set_repeat_count(&bounce, LV_ANIM_REPEAT_INFINITE);
        lv_anim_set_var(&bounce, enc_party_eye_l);
        lv_anim_start(&bounce);
        lv_anim_set_var(&bounce, enc_party_eye_r);
        lv_anim_start(&bounce);

        /* Balanceo de cuernos */
        if (horn_l && horn_r)
        {
            lv_anim_del(horn_l, NULL);
            lv_anim_del(horn_r, NULL);
            lv_anim_t sway;
            lv_anim_init(&sway);
            lv_anim_set_exec_cb(&sway, enc_anim_horn_sway_cb);
            lv_anim_set_values(&sway, -90, 90);
            lv_anim_set_duration(&sway, 405);
            lv_anim_set_playback_duration(&sway, 405);
            lv_anim_set_path_cb(&sway, lv_anim_path_ease_in_out);
            lv_anim_set_repeat_count(&sway, LV_ANIM_REPEAT_INFINITE);
            lv_anim_set_var(&sway, horn_l);
            lv_anim_start(&sway);
            lv_anim_set_var(&sway, horn_r);
            lv_anim_start(&sway);
        }
    }
    else
    {
        /* ESCENA 2: FUEGOS ARTIFICIALES REVENTANDO EN LA ZONA AZUL */
        lv_obj_set_hidden(enc_party_eye_l, true);
        lv_obj_set_hidden(enc_party_eye_r, true);
        if (horn_l) lv_obj_set_hidden(horn_l, true);
        if (horn_r) lv_obj_set_hidden(horn_r, true);

        const uint32_t delays[3] = {0, 260, 520};
        for (int f = 0; f < 3; f++)
        {
            lv_obj_t *fw = lv_obj_get_child(enc_party_layer, 2 + f);
            if (fw)
            {
                lv_obj_set_hidden(fw, false);
                enc_trigger_firework_burst(fw, delays[f]);
            }
        }
    }
}

static inline void enc_party_cycle_timer_cb(lv_timer_t *t)
{
    (void)t;
    if (!enc_party_layer || lv_obj_has_flag(enc_party_layer, LV_OBJ_FLAG_HIDDEN))
        return;

    enc_party_show_fireworks = !enc_party_show_fireworks;
    enc_apply_party_subscene();
}

/**
 * @brief Construye la capa festiva de Carnaval (`party_shades` reutilizado):
 *        - Hijos 0 y 1: Cuernos afilados de Diablo en la franja amarilla (`y = 1..14`).
 *        - Hijos 2, 3 y 4: Tres fuegos artificiales radiales de 8 chispas en zona azul (`y = 18..62`).
 */
static inline lv_obj_t *eyes_create_party_shades(lv_obj_t *parent)
{
    lv_obj_t *layer = lv_obj_create(parent);
    lv_obj_set_size(layer, 128, 64);
    lv_obj_set_style_bg_opa(layer, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(layer, 0, 0);
    lv_obj_set_style_pad_all(layer, 0, 0);
    lv_obj_set_scrollable(layer, false);
    lv_obj_align(layer, LV_ALIGN_CENTER, 0, 0);

    static const uint16_t horn_l_bitmap[14] = {
        0b00001000000000,
        0b00011000000000,
        0b00111000000000,
        0b01111000000000,
        0b01111100000000,
        0b11111100000000,
        0b11111110000000,
        0b11111111000000,
        0b01111111100000,
        0b01111111110000,
        0b00111111111000,
        0b00011111111100,
        0b00001111111110,
        0b00000111111111
    };

    /* Hijo 0: Cuerno izquierdo */
    lv_obj_t *horn_l = lv_obj_create(layer);
    lv_obj_set_size(horn_l, 14, 14);
    lv_obj_set_style_bg_opa(horn_l, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(horn_l, 0, 0);
    lv_obj_set_style_pad_all(horn_l, 0, 0);
    lv_obj_set_style_transform_pivot_x(horn_l, 10, 0);
    lv_obj_set_style_transform_pivot_y(horn_l, 14, 0);
    lv_obj_set_pos(horn_l, 26, 1);

    for (int y = 0; y < 14; y++)
    {
        int start_x = -1, width = 0;
        for (int x = 0; x < 14; x++)
        {
            if (horn_l_bitmap[y] & (1 << (13 - x)))
            {
                if (start_x == -1) start_x = x;
                width++;
            }
        }
        if (width > 0)
        {
            lv_obj_t *row = lv_obj_create(horn_l);
            lv_obj_set_size(row, width, 1);
            lv_obj_set_style_bg_color(row, lv_color_white(), 0);
            lv_obj_set_style_bg_opa(row, LV_OPA_COVER, 0);
            lv_obj_set_style_border_width(row, 0, 0);
            lv_obj_set_style_radius(row, 0, 0);
            lv_obj_set_pos(row, start_x, y);
        }
    }

    /* Hijo 1: Cuerno derecho */
    lv_obj_t *horn_r = lv_obj_create(layer);
    lv_obj_set_size(horn_r, 14, 14);
    lv_obj_set_style_bg_opa(horn_r, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(horn_r, 0, 0);
    lv_obj_set_style_pad_all(horn_r, 0, 0);
    lv_obj_set_style_transform_pivot_x(horn_r, 4, 0);
    lv_obj_set_style_transform_pivot_y(horn_r, 14, 0);
    lv_obj_set_pos(horn_r, 86, 1);

    for (int y = 0; y < 14; y++)
    {
        int start_x = -1, width = 0;
        for (int x = 0; x < 14; x++)
        {
            if (horn_l_bitmap[y] & (1 << x))
            {
                if (start_x == -1) start_x = x;
                width++;
            }
        }
        if (width > 0)
        {
            lv_obj_t *row = lv_obj_create(horn_r);
            lv_obj_set_size(row, width, 1);
            lv_obj_set_style_bg_color(row, lv_color_white(), 0);
            lv_obj_set_style_bg_opa(row, LV_OPA_COVER, 0);
            lv_obj_set_style_border_width(row, 0, 0);
            lv_obj_set_style_radius(row, 0, 0);
            lv_obj_set_pos(row, start_x, y);
        }
    }

    /* Hijos 2, 3 y 4: Tres fuegos artificiales en la zona azul (y >= 18) */
    const int fw_x[3] = {14, 51, 88};
    const int fw_y[3] = {28, 20, 32};
    for (int f = 0; f < 3; f++)
    {
        lv_obj_t *fw = lv_obj_create(layer);
        lv_obj_set_size(fw, 26, 26);
        lv_obj_set_style_bg_opa(fw, LV_OPA_TRANSP, 0);
        lv_obj_set_style_border_width(fw, 0, 0);
        lv_obj_set_style_pad_all(fw, 0, 0);
        lv_obj_set_scrollable(fw, false);
        lv_obj_set_pos(fw, fw_x[f], fw_y[f]);

        for (int s = 0; s < 8; s++)
        {
            lv_obj_t *spark = lv_obj_create(fw);
            lv_obj_set_size(spark, 2, 2);
            lv_obj_set_style_bg_color(spark, lv_color_white(), 0);
            lv_obj_set_style_bg_opa(spark, LV_OPA_COVER, 0);
            lv_obj_set_style_border_width(spark, 0, 0);
            lv_obj_set_style_radius(spark, LV_RADIUS_CIRCLE, 0);
            lv_obj_set_pos(spark, 12, 12);
        }
        lv_obj_set_hidden(fw, true);
    }

    lv_obj_set_hidden(layer, true);
    return layer;
}

/**
 * 4. PARTY / BANDA (Fase FOUND): Alterna cada 3.24 s (8 pulsos de 405 ms) entre
 *    el Diablito feliz bailando con cuernos y los Fuegos Artificiales estallando.
 */
static inline void eyes_anim_start_party(lv_obj_t *eye_l, lv_obj_t *eye_r, lv_obj_t *layer)
{
    enc_party_eye_l = eye_l;
    enc_party_eye_r = eye_r;
    enc_party_layer = layer;
    enc_party_show_fireworks = false; /* Siempre empieza mostrando al Diablito bailando */

    lv_obj_set_hidden(layer, false);
    enc_apply_party_subscene();

    if (!enc_party_cycle_timer)
    {
        enc_party_cycle_timer = lv_timer_create(enc_party_cycle_timer_cb, 3240, NULL);
    }
    else
    {
        lv_timer_reset(enc_party_cycle_timer);
        lv_timer_resume(enc_party_cycle_timer);
    }
}

/**
 * @brief Crea el ícono compacto de antena/radar (18x14 px) para la franja amarilla superior.
 * @param parent Pantalla padre (`scr_eyes`).
 * @param out_arc1 Puntero donde se guarda la primera onda interna.
 * @param out_arc2 Puntero donde se guarda la segunda onda externa.
 * @return Contenedor raíz del badge de radar.
 */
static inline lv_obj_t *eyes_create_radar_badge(lv_obj_t *parent, lv_obj_t **out_arc1, lv_obj_t **out_arc2)
{
    lv_obj_t *badge = lv_obj_create(parent);
    lv_obj_set_size(badge, 18, 14);
    lv_obj_set_style_bg_opa(badge, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(badge, 0, 0);
    lv_obj_set_style_pad_all(badge, 0, 0);
    lv_obj_set_scrollable(badge, false);
    lv_obj_align(badge, LV_ALIGN_TOP_RIGHT, -3, 1);

    /* Punto base de la antena */
    lv_obj_t *dot = lv_obj_create(badge);
    lv_obj_set_size(dot, 4, 4);
    lv_obj_set_style_radius(dot, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_color(dot, lv_color_white(), 0);
    lv_obj_set_style_bg_opa(dot, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(dot, 0, 0);
    lv_obj_align(dot, LV_ALIGN_LEFT_MID, 1, 0);

    /* Onda interna (arco 1) */
    lv_obj_t *arc1 = lv_arc_create(badge);
    lv_obj_set_size(arc1, 10, 10);
    lv_arc_set_bg_angles(arc1, 315, 45);
    lv_arc_set_angles(arc1, 315, 45);
    lv_obj_remove_style(arc1, NULL, LV_PART_KNOB);
    lv_obj_set_style_arc_width(arc1, 2, LV_PART_INDICATOR);
    lv_obj_set_style_arc_color(arc1, lv_color_white(), LV_PART_INDICATOR);
    lv_obj_set_style_arc_opa(arc1, LV_OPA_TRANSP, LV_PART_MAIN);
    lv_obj_align(arc1, LV_ALIGN_LEFT_MID, 0, 0);

    /* Onda externa (arco 2) */
    lv_obj_t *arc2 = lv_arc_create(badge);
    lv_obj_set_size(arc2, 16, 14);
    lv_arc_set_bg_angles(arc2, 315, 45);
    lv_arc_set_angles(arc2, 315, 45);
    lv_obj_remove_style(arc2, NULL, LV_PART_KNOB);
    lv_obj_set_style_arc_width(arc2, 2, LV_PART_INDICATOR);
    lv_obj_set_style_arc_color(arc2, lv_color_white(), LV_PART_INDICATOR);
    lv_obj_set_style_arc_opa(arc2, LV_OPA_TRANSP, LV_PART_MAIN);
    lv_obj_align(arc2, LV_ALIGN_LEFT_MID, 0, 0);

    lv_obj_set_hidden(badge, true);
    *out_arc1 = arc1;
    *out_arc2 = arc2;
    return badge;
}
