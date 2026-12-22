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

/* Callbacks auxiliares de animación */
static inline void enc_anim_x_l_cb(void *var, int32_t v) { lv_obj_set_x((lv_obj_t *)var, -ENC_EYE_OFFSET_X + v); }
static inline void enc_anim_x_r_cb(void *var, int32_t v) { lv_obj_set_x((lv_obj_t *)var, ENC_EYE_OFFSET_X + v); }
static inline void enc_anim_y_cb(void *var, int32_t v) { lv_obj_set_y((lv_obj_t *)var, ENC_EYE_OFFSET_Y + v); }
static inline void enc_anim_scale_cb(void *var, int32_t v) { lv_obj_set_style_transform_scale((lv_obj_t *)var, v, 0); }
static inline void enc_anim_rot_cb(void *var, int32_t v) { lv_obj_set_style_transform_rotation((lv_obj_t *)var, v, 0); }

/**
 * @brief Construye un ojo en forma de Estrella / Destello de Carnaval (2 haces cruzados + rombo).
 */
static inline lv_obj_t *eyes_create_star_eye(lv_obj_t *parent, int offset_x)
{
    lv_obj_t *cont = lv_obj_create(parent);
    lv_obj_set_size(cont, 30, 30);
    lv_obj_set_style_bg_opa(cont, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(cont, 0, 0);
    lv_obj_set_style_pad_all(cont, 0, 0);
    lv_obj_set_scrollable(cont, false);
    lv_obj_set_style_transform_pivot_x(cont, 15, 0);
    lv_obj_set_style_transform_pivot_y(cont, 15, 0);
    lv_obj_align(cont, LV_ALIGN_CENTER, offset_x, ENC_EYE_OFFSET_Y);

    /* Haz vertical alargado */
    lv_obj_t *v_beam = lv_obj_create(cont);
    lv_obj_set_size(v_beam, 10, 26);
    lv_obj_set_style_radius(v_beam, 5, 0);
    lv_obj_set_style_bg_color(v_beam, lv_color_white(), 0);
    lv_obj_set_style_bg_opa(v_beam, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(v_beam, 0, 0);
    lv_obj_align(v_beam, LV_ALIGN_CENTER, 0, 0);

    /* Haz horizontal alargado */
    lv_obj_t *h_beam = lv_obj_create(cont);
    lv_obj_set_size(h_beam, 26, 10);
    lv_obj_set_style_radius(h_beam, 5, 0);
    lv_obj_set_style_bg_color(h_beam, lv_color_white(), 0);
    lv_obj_set_style_bg_opa(h_beam, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(h_beam, 0, 0);
    lv_obj_align(h_beam, LV_ALIGN_CENTER, 0, 0);

    /* Núcleo central brillante rotado 45° */
    lv_obj_t *core = lv_obj_create(cont);
    lv_obj_set_size(core, 14, 14);
    lv_obj_set_style_radius(core, 2, 0);
    lv_obj_set_style_bg_color(core, lv_color_white(), 0);
    lv_obj_set_style_bg_opa(core, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(core, 0, 0);
    lv_obj_set_style_transform_pivot_x(core, 7, 0);
    lv_obj_set_style_transform_pivot_y(core, 7, 0);
    lv_obj_set_style_transform_rotation(core, 450, 0);
    lv_obj_align(core, LV_ALIGN_CENTER, 0, 0);

    lv_obj_set_hidden(cont, true);
    return cont;
}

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
 * 4. PARTY / BANDA (Fase FOUND): Estrellas de Carnaval latiendo y bailando al compás 6/8 (405 ms).
 */
static inline void eyes_anim_start_party(lv_obj_t *eye_l, lv_obj_t *eye_r, lv_obj_t *star_l, lv_obj_t *star_r)
{
    lv_obj_set_hidden(eye_l, true);
    lv_obj_set_hidden(eye_r, true);
    lv_obj_set_hidden(star_l, false);
    lv_obj_set_hidden(star_r, false);

    /* Pulso sincronizado con el tiempo fuerte de la Diablada (202 ms ida + 203 ms vuelta = 405 ms) */
    lv_anim_t pulse;
    lv_anim_init(&pulse);
    lv_anim_set_exec_cb(&pulse, enc_anim_scale_cb);
    lv_anim_set_values(&pulse, 220, 310);
    lv_anim_set_duration(&pulse, 202);
    lv_anim_set_playback_duration(&pulse, 203);
    lv_anim_set_path_cb(&pulse, lv_anim_path_ease_out);
    lv_anim_set_repeat_count(&pulse, LV_ANIM_REPEAT_INFINITE);

    lv_anim_set_var(&pulse, star_l);
    lv_anim_start(&pulse);
    lv_anim_set_var(&pulse, star_r);
    lv_anim_start(&pulse);

    /* Balanceo festivo (inclinación -15° a +15°) */
    lv_anim_t tilt;
    lv_anim_init(&tilt);
    lv_anim_set_exec_cb(&tilt, enc_anim_rot_cb);
    lv_anim_set_values(&tilt, -150, 150);
    lv_anim_set_duration(&tilt, 405);
    lv_anim_set_playback_duration(&tilt, 405);
    lv_anim_set_repeat_count(&tilt, LV_ANIM_REPEAT_INFINITE);

    lv_anim_set_var(&tilt, star_l);
    lv_anim_start(&tilt);
    lv_anim_set_var(&tilt, star_r);
    lv_anim_start(&tilt);
}
