/**
 * @file eyes_encounter_anims.h
 * @brief Animaciones expresivas e independientes para el Modo Encuentro y Banda de Carnaval.
 *
 * Incluye 3 micro-variaciones aleatorias por fase de proximidad (`RADAR`, `ALERT`, `EXCITED`)
 * con desfase independiente entre ojo izquierdo y derecho, más la escena dual de Carnaval
 * (`PARTY`: Diablito bailando + Fuegos artificiales) y el indicador de radar superior.
 */

#pragma once

#include "lvgl.h"
#include "eyes_ui.h"
#include "esp_random.h"

/* Geometría compartida con eyes_ui.c */
#define ENC_EYE_W 26
#define ENC_EYE_H 32
#define ENC_EYE_OFFSET_X 24
#define ENC_EYE_OFFSET_Y 8

/* Variables internas de control de animaciones de encuentro */
static lv_timer_t *enc_phase_timer = NULL;
static lv_obj_t *enc_eye_l = NULL;
static lv_obj_t *enc_eye_r = NULL;
static lv_obj_t *enc_cheek_l = NULL;
static lv_obj_t *enc_cheek_r = NULL;
static lv_obj_t *enc_alert_exclam = NULL;
static eyes_state_t enc_active_phase = EYES_STATE_RADAR;
static uint8_t enc_last_variant = 255;

/* Control de escena dual en PARTY */
static lv_timer_t *enc_party_cycle_timer = NULL;
static lv_obj_t *enc_party_eye_l = NULL;
static lv_obj_t *enc_party_eye_r = NULL;
static lv_obj_t *enc_party_layer = NULL;
static bool enc_party_show_fireworks = false;

/* Callbacks auxiliares de animación LVGL */
static inline void enc_anim_x_l_cb(void *var, int32_t v) { lv_obj_set_x((lv_obj_t *)var, -ENC_EYE_OFFSET_X + v); }
static inline void enc_anim_x_r_cb(void *var, int32_t v) { lv_obj_set_x((lv_obj_t *)var, ENC_EYE_OFFSET_X + v); }
static inline void enc_anim_y_cb(void *var, int32_t v) { lv_obj_set_y((lv_obj_t *)var, ENC_EYE_OFFSET_Y + v); }
static inline void enc_anim_raw_y_cb(void *var, int32_t v) { lv_obj_set_y((lv_obj_t *)var, v); }
static inline void enc_anim_h_cb(void *var, int32_t v) { lv_obj_set_height((lv_obj_t *)var, v); }
static inline void enc_anim_w_cb(void *var, int32_t v) { lv_obj_set_width((lv_obj_t *)var, v); }
static inline void enc_anim_fw_x_cb(void *var, int32_t v) { lv_obj_set_x((lv_obj_t *)var, v); }
static inline void enc_anim_fw_y_cb(void *var, int32_t v) { lv_obj_set_y((lv_obj_t *)var, v); }
static inline void enc_anim_horn_sway_cb(void *var, int32_t v) { lv_obj_set_style_transform_rotation((lv_obj_t *)var, v, 0); }

/** @brief Selecciona una variante aleatoria (0..2) sin repetir la anterior. */
static inline uint8_t enc_pick_variant(void)
{
    uint8_t v = (uint8_t)(esp_random() % 3);
    if (v == enc_last_variant)
        v = (v + 1) % 3;
    enc_last_variant = v;
    return v;
}

/** @brief Crea la etiqueta "!" para la fase `ALERT` la primera vez que se usa. */
static inline void enc_ensure_exclam_label(void)
{
    if (!enc_eye_l || enc_alert_exclam)
        return;
    lv_obj_t *parent = lv_obj_get_parent(enc_eye_l);
    if (!parent)
        return;

    enc_alert_exclam = lv_label_create(parent);
    lv_label_set_text(enc_alert_exclam, "!");
    lv_obj_set_style_text_color(enc_alert_exclam, lv_color_white(), 0);
    lv_obj_set_pos(enc_alert_exclam, 62, 1);
    lv_obj_set_hidden(enc_alert_exclam, true);
}

/** @brief Limpia animaciones de proximidad entre micro-variaciones. */
static inline void enc_reset_proximity_pose(void)
{
    if (!enc_eye_l || !enc_eye_r)
        return;

    lv_anim_del(enc_eye_l, NULL);
    lv_anim_del(enc_eye_r, NULL);
    if (enc_cheek_l) lv_anim_del(enc_cheek_l, NULL);
    if (enc_cheek_r) lv_anim_del(enc_cheek_r, NULL);
    if (enc_alert_exclam)
    {
        lv_anim_del(enc_alert_exclam, NULL);
        lv_obj_set_hidden(enc_alert_exclam, true);
    }

    lv_obj_set_hidden(enc_eye_l, false);
    lv_obj_set_hidden(enc_eye_r, false);
    lv_obj_set_size(enc_eye_l, ENC_EYE_W, ENC_EYE_H);
    lv_obj_set_size(enc_eye_r, ENC_EYE_W, ENC_EYE_H);
    lv_obj_set_style_radius(enc_eye_l, 8, 0);
    lv_obj_set_style_radius(enc_eye_r, 8, 0);
    lv_obj_align(enc_eye_l, LV_ALIGN_CENTER, -ENC_EYE_OFFSET_X, ENC_EYE_OFFSET_Y);
    lv_obj_align(enc_eye_r, LV_ALIGN_CENTER, ENC_EYE_OFFSET_X, ENC_EYE_OFFSET_Y);

    if (enc_cheek_l) lv_obj_set_pos(enc_cheek_l, -4, ENC_EYE_H + 4);
    if (enc_cheek_r) lv_obj_set_pos(enc_cheek_r, -4, ENC_EYE_H + 4);
}

/* ============================================================================
 * 1. RADAR (Fase FAR): 3 VARIACIONES DE RASTREO INDEPENDIENTE
 * ============================================================================ */
static inline void enc_play_radar_variant(uint8_t variant, uint32_t *next_ms)
{
    lv_obj_set_height(enc_eye_l, 15);
    lv_obj_set_height(enc_eye_r, 15);
    lv_obj_set_style_radius(enc_eye_l, 5, 0);
    lv_obj_set_style_radius(enc_eye_r, 5, 0);

    switch (variant)
    {
    case 0: /* Escaneo visor con perspectiva 3D y desfase de 75 ms */
    {
        lv_anim_t scan;
        lv_anim_init(&scan);
        lv_anim_set_values(&scan, -10, 10);
        lv_anim_set_duration(&scan, 650);
        lv_anim_set_playback_duration(&scan, 650);
        lv_anim_set_path_cb(&scan, lv_anim_path_ease_in_out);
        lv_anim_set_repeat_count(&scan, 2);

        lv_anim_set_var(&scan, enc_eye_l);
        lv_anim_set_exec_cb(&scan, enc_anim_x_l_cb);
        lv_anim_start(&scan);

        lv_anim_set_delay(&scan, 75);
        lv_anim_set_var(&scan, enc_eye_r);
        lv_anim_set_exec_cb(&scan, enc_anim_x_r_cb);
        lv_anim_start(&scan);

        lv_anim_t pw;
        lv_anim_init(&pw);
        lv_anim_set_exec_cb(&pw, enc_anim_w_cb);
        lv_anim_set_values(&pw, ENC_EYE_W + 2, ENC_EYE_W - 3);
        lv_anim_set_duration(&pw, 650);
        lv_anim_set_playback_duration(&pw, 650);
        lv_anim_set_repeat_count(&pw, 2);
        lv_anim_set_var(&pw, enc_eye_l);
        lv_anim_start(&pw);

        lv_anim_t pwr = pw;
        lv_anim_set_values(&pwr, ENC_EYE_W - 3, ENC_EYE_W + 2);
        lv_anim_set_var(&pwr, enc_eye_r);
        lv_anim_start(&pwr);

        *next_ms = 2700;
        break;
    }
    case 1: /* Captando señal en diagonal superior + doble parpadeo rápido */
    {
        int dx = (esp_random() % 2 == 0) ? -9 : 9;
        lv_anim_t lx;
        lv_anim_init(&lx);
        lv_anim_set_values(&lx, 0, dx);
        lv_anim_set_duration(&lx, 300);
        lv_anim_set_playback_delay(&lx, 1200);
        lv_anim_set_playback_duration(&lx, 300);
        lv_anim_set_var(&lx, enc_eye_l);
        lv_anim_set_exec_cb(&lx, enc_anim_x_l_cb);
        lv_anim_start(&lx);
        lv_anim_set_delay(&lx, 60);
        lv_anim_set_var(&lx, enc_eye_r);
        lv_anim_set_exec_cb(&lx, enc_anim_x_r_cb);
        lv_anim_start(&lx);

        lv_anim_t ly;
        lv_anim_init(&ly);
        lv_anim_set_exec_cb(&ly, enc_anim_y_cb);
        lv_anim_set_values(&ly, 0, -4);
        lv_anim_set_duration(&ly, 300);
        lv_anim_set_playback_delay(&ly, 1200);
        lv_anim_set_playback_duration(&ly, 300);
        lv_anim_set_var(&ly, enc_eye_l);
        lv_anim_start(&ly);
        lv_anim_set_var(&ly, enc_eye_r);
        lv_anim_start(&ly);

        lv_anim_t bl;
        lv_anim_init(&bl);
        lv_anim_set_exec_cb(&bl, enc_anim_h_cb);
        lv_anim_set_values(&bl, 15, 3);
        lv_anim_set_duration(&bl, 80);
        lv_anim_set_playback_duration(&bl, 80);
        lv_anim_set_delay(&bl, 450);
        lv_anim_set_repeat_delay(&bl, 90);
        lv_anim_set_repeat_count(&bl, 2);
        lv_anim_set_var(&bl, enc_eye_l);
        lv_anim_start(&bl);
        lv_anim_set_var(&bl, enc_eye_r);
        lv_anim_start(&bl);

        *next_ms = 2000;
        break;
    }
    default: /* Barrido en onda vertical/horizontal alternado */
    {
        lv_anim_t sx;
        lv_anim_init(&sx);
        lv_anim_set_values(&sx, -8, 8);
        lv_anim_set_duration(&sx, 500);
        lv_anim_set_playback_duration(&sx, 500);
        lv_anim_set_repeat_count(&sx, 2);
        lv_anim_set_var(&sx, enc_eye_l);
        lv_anim_set_exec_cb(&sx, enc_anim_x_l_cb);
        lv_anim_start(&sx);
        lv_anim_set_var(&sx, enc_eye_r);
        lv_anim_set_exec_cb(&sx, enc_anim_x_r_cb);
        lv_anim_start(&sx);

        lv_anim_t sy;
        lv_anim_init(&sy);
        lv_anim_set_exec_cb(&sy, enc_anim_y_cb);
        lv_anim_set_values(&sy, -3, 3);
        lv_anim_set_duration(&sy, 250);
        lv_anim_set_playback_duration(&sy, 250);
        lv_anim_set_repeat_count(&sy, 4);
        lv_anim_set_var(&sy, enc_eye_l);
        lv_anim_start(&sy);
        lv_anim_set_delay(&sy, 125);
        lv_anim_set_var(&sy, enc_eye_r);
        lv_anim_start(&sy);

        *next_ms = 2100;
        break;
    }
    }
}

/* ============================================================================
 * 2. ALERT (Fase MEDIUM): 3 VARIACIONES DE SORPRESA Y RECONOCIMIENTO
 * ============================================================================ */
static inline void enc_play_alert_variant(uint8_t variant, uint32_t *next_ms)
{
    enc_ensure_exclam_label();
    lv_obj_set_size(enc_eye_l, ENC_EYE_W + 2, ENC_EYE_H + 4);
    lv_obj_set_size(enc_eye_r, ENC_EYE_W + 2, ENC_EYE_H + 4);
    lv_obj_set_style_radius(enc_eye_l, 12, 0);
    lv_obj_set_style_radius(enc_eye_r, 12, 0);

    switch (variant)
    {
    case 0: /* Doble salto de asombro con desfase de 80 ms entre ojos */
    {
        lv_anim_t jl;
        lv_anim_init(&jl);
        lv_anim_set_var(&jl, enc_eye_l);
        lv_anim_set_exec_cb(&jl, enc_anim_y_cb);
        lv_anim_set_values(&jl, 1, -6);
        lv_anim_set_duration(&jl, 150);
        lv_anim_set_playback_duration(&jl, 150);
        lv_anim_set_repeat_count(&jl, 2);
        lv_anim_start(&jl);

        lv_anim_t jr = jl;
        lv_anim_set_var(&jr, enc_eye_r);
        lv_anim_set_delay(&jr, 80);
        lv_anim_start(&jr);

        *next_ms = 1200;
        break;
    }
    case 1: /* Signo "!" rebotando en la franja amarilla + mirada hacia el amigo */
    {
        if (enc_alert_exclam)
        {
            lv_obj_set_hidden(enc_alert_exclam, false);
            lv_anim_t ex;
            lv_anim_init(&ex);
            lv_anim_set_var(&ex, enc_alert_exclam);
            lv_anim_set_exec_cb(&ex, enc_anim_raw_y_cb);
            lv_anim_set_values(&ex, 3, 0);
            lv_anim_set_duration(&ex, 160);
            lv_anim_set_playback_duration(&ex, 160);
            lv_anim_set_repeat_count(&ex, 3);
            lv_anim_start(&ex);
        }

        int side = (esp_random() % 2 == 0) ? -6 : 6;
        lv_anim_t gl;
        lv_anim_init(&gl);
        lv_anim_set_values(&gl, 0, side);
        lv_anim_set_duration(&gl, 240);
        lv_anim_set_playback_delay(&gl, 700);
        lv_anim_set_playback_duration(&gl, 240);
        lv_anim_set_var(&gl, enc_eye_l);
        lv_anim_set_exec_cb(&gl, enc_anim_x_l_cb);
        lv_anim_start(&gl);
        lv_anim_set_delay(&gl, 55);
        lv_anim_set_var(&gl, enc_eye_r);
        lv_anim_set_exec_cb(&gl, enc_anim_x_r_cb);
        lv_anim_start(&gl);

        *next_ms = 1350;
        break;
    }
    default: /* Parpadeo rápido de incredulidad + inclinación entusiasta */
    {
        lv_anim_t bl;
        lv_anim_init(&bl);
        lv_anim_set_exec_cb(&bl, enc_anim_h_cb);
        lv_anim_set_values(&bl, ENC_EYE_H + 4, 4);
        lv_anim_set_duration(&bl, 85);
        lv_anim_set_playback_duration(&bl, 85);
        lv_anim_set_repeat_delay(&bl, 90);
        lv_anim_set_repeat_count(&bl, 2);
        lv_anim_set_var(&bl, enc_eye_l);
        lv_anim_start(&bl);
        lv_anim_set_var(&bl, enc_eye_r);
        lv_anim_start(&bl);

        *next_ms = 1150;
        break;
    }
    }
}

/* ============================================================================
 * 3. EXCITED (Fase NEAR): 3 VARIACIONES DE EUFORIA ANTES DE TOCAR
 * ============================================================================ */
static inline void enc_play_excited_variant(uint8_t variant, uint32_t *next_ms)
{
    lv_obj_set_style_radius(enc_eye_l, ENC_EYE_W / 2, 0);
    lv_obj_set_style_radius(enc_eye_r, ENC_EYE_W / 2, 0);
    if (enc_cheek_l) lv_obj_set_pos(enc_cheek_l, -4, 13);
    if (enc_cheek_r) lv_obj_set_pos(enc_cheek_r, -4, 13);

    switch (variant)
    {
    case 0: /* Rebote eufórico alternado entre ojo izquierdo y derecho */
    {
        lv_anim_t bl;
        lv_anim_init(&bl);
        lv_anim_set_var(&bl, enc_eye_l);
        lv_anim_set_exec_cb(&bl, enc_anim_y_cb);
        lv_anim_set_values(&bl, 3, -6);
        lv_anim_set_duration(&bl, 140);
        lv_anim_set_playback_duration(&bl, 140);
        lv_anim_set_repeat_count(&bl, 4);
        lv_anim_start(&bl);

        lv_anim_t br = bl;
        lv_anim_set_var(&br, enc_eye_r);
        lv_anim_set_delay(&br, 70);
        lv_anim_start(&br);

        *next_ms = 1200;
        break;
    }
    case 1: /* Guiño de emoción "¡Ya casi!" mientras el otro ojo salta */
    {
        bool left_wink = (esp_random() % 2 == 0);
        lv_obj_t *w_eye = left_wink ? enc_eye_l : enc_eye_r;
        lv_obj_t *j_eye = left_wink ? enc_eye_r : enc_eye_l;

        lv_anim_t wk;
        lv_anim_init(&wk);
        lv_anim_set_var(&wk, w_eye);
        lv_anim_set_exec_cb(&wk, enc_anim_h_cb);
        lv_anim_set_values(&wk, ENC_EYE_H, 6);
        lv_anim_set_duration(&wk, 130);
        lv_anim_set_playback_delay(&wk, 400);
        lv_anim_set_playback_duration(&wk, 130);
        lv_anim_start(&wk);

        lv_anim_t jp;
        lv_anim_init(&jp);
        lv_anim_set_var(&jp, j_eye);
        lv_anim_set_exec_cb(&jp, enc_anim_y_cb);
        lv_anim_set_values(&jp, 2, -6);
        lv_anim_set_duration(&jp, 140);
        lv_anim_set_playback_duration(&jp, 140);
        lv_anim_set_repeat_count(&jp, 3);
        lv_anim_start(&jp);

        *next_ms = 1050;
        break;
    }
    default: /* Vaivén lateral de impaciencia alegre */
    {
        lv_anim_t sw;
        lv_anim_init(&sw);
        lv_anim_set_values(&sw, -4, 4);
        lv_anim_set_duration(&sw, 130);
        lv_anim_set_playback_duration(&sw, 130);
        lv_anim_set_repeat_count(&sw, 4);
        lv_anim_set_var(&sw, enc_eye_l);
        lv_anim_set_exec_cb(&sw, enc_anim_x_l_cb);
        lv_anim_start(&sw);

        lv_anim_set_delay(&sw, 45);
        lv_anim_set_var(&sw, enc_eye_r);
        lv_anim_set_exec_cb(&sw, enc_anim_x_r_cb);
        lv_anim_start(&sw);

        *next_ms = 1150;
        break;
    }
    }
}

/* ============================================================================
 * DISPATCHER Y TIMER DE FASES DE PROXIMIDAD (RADAR, ALERT, EXCITED)
 * ============================================================================ */
static inline void enc_dispatch_proximity_gesture(void)
{
    enc_reset_proximity_pose();
    uint8_t v = enc_pick_variant();
    uint32_t next_ms = 1500;

    switch (enc_active_phase)
    {
    case EYES_STATE_RADAR:   enc_play_radar_variant(v, &next_ms);   break;
    case EYES_STATE_ALERT:   enc_play_alert_variant(v, &next_ms);   break;
    case EYES_STATE_EXCITED: enc_play_excited_variant(v, &next_ms); break;
    default: break;
    }

    if (enc_phase_timer)
        lv_timer_set_period(enc_phase_timer, next_ms);
}

static inline void enc_phase_timer_cb(lv_timer_t *t)
{
    (void)t;
    enc_dispatch_proximity_gesture();
}

static inline void enc_start_proximity_loop(eyes_state_t phase, lv_obj_t *eye_l, lv_obj_t *eye_r,
                                            lv_obj_t *cheek_l, lv_obj_t *cheek_r)
{
    enc_active_phase = phase;
    enc_eye_l = eye_l;
    enc_eye_r = eye_r;
    enc_cheek_l = cheek_l;
    enc_cheek_r = cheek_r;
    enc_last_variant = 255;

    enc_dispatch_proximity_gesture();

    if (!enc_phase_timer)
    {
        enc_phase_timer = lv_timer_create(enc_phase_timer_cb, 1500, NULL);
    }
    else
    {
        lv_timer_reset(enc_phase_timer);
        lv_timer_resume(enc_phase_timer);
    }
}

static inline void eyes_encounter_stop(void)
{
    if (enc_phase_timer)
        lv_timer_pause(enc_phase_timer);
    if (enc_party_cycle_timer)
        lv_timer_pause(enc_party_cycle_timer);
    if (enc_alert_exclam)
    {
        lv_anim_del(enc_alert_exclam, NULL);
        lv_obj_set_hidden(enc_alert_exclam, true);
    }
}

/* API pública para fases de proximidad */
static inline void eyes_anim_start_radar(lv_obj_t *eye_l, lv_obj_t *eye_r)
{
    enc_start_proximity_loop(EYES_STATE_RADAR, eye_l, eye_r, NULL, NULL);
}

static inline void eyes_anim_start_alert(lv_obj_t *eye_l, lv_obj_t *eye_r)
{
    enc_start_proximity_loop(EYES_STATE_ALERT, eye_l, eye_r, NULL, NULL);
}

static inline void eyes_anim_start_excited(lv_obj_t *eye_l, lv_obj_t *eye_r, lv_obj_t *cheek_l, lv_obj_t *cheek_r)
{
    enc_start_proximity_loop(EYES_STATE_EXCITED, eye_l, eye_r, cheek_l, cheek_r);
}

/* ============================================================================
 * 4. PARTY / BANDA (Fase FOUND): DIABLITO BAILANDO + FUEGOS ARTIFICIALES
 * ============================================================================ */

static inline void enc_trigger_firework_burst(lv_obj_t *fw, uint32_t delay_ms)
{
    const int dx[8] = {0, 8, 11, 8, 0, -8, -11, -8};
    const int dy[8] = {-11, -8, 0, 8, 11, 8, 0, -8};
    const int cx = 12;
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

static inline void enc_apply_party_subscene(void)
{
    if (!enc_party_layer || !enc_party_eye_l || !enc_party_eye_r)
        return;

    lv_obj_t *horn_l = lv_obj_get_child(enc_party_layer, 0);
    lv_obj_t *horn_r = lv_obj_get_child(enc_party_layer, 1);

    if (!enc_party_show_fireworks)
    {
        lv_obj_set_hidden(enc_party_eye_l, false);
        lv_obj_set_hidden(enc_party_eye_r, false);
        if (horn_l) lv_obj_set_hidden(horn_l, false);
        if (horn_r) lv_obj_set_hidden(horn_r, false);

        for (int f = 0; f < 3; f++)
        {
            lv_obj_t *fw = lv_obj_get_child(enc_party_layer, 2 + f);
            if (fw) lv_obj_set_hidden(fw, true);
        }

        lv_obj_set_style_radius(enc_party_eye_l, ENC_EYE_W / 2, 0);
        lv_obj_set_style_radius(enc_party_eye_r, ENC_EYE_W / 2, 0);
        lv_obj_t *cheek_l = lv_obj_get_child(enc_party_eye_l, 1);
        lv_obj_t *cheek_r = lv_obj_get_child(enc_party_eye_r, 1);
        if (cheek_l && cheek_r)
        {
            lv_obj_set_pos(cheek_l, -4, 13);
            lv_obj_set_pos(cheek_r, -4, 13);
        }

        /* Salto de baile al compás 6/8 con ligero desfase entre ojos */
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

        lv_anim_set_delay(&bounce, 50);
        lv_anim_set_var(&bounce, enc_party_eye_r);
        lv_anim_start(&bounce);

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
    if (!enc_party_layer || lv_obj_is_hidden(enc_party_layer))
        return;

    enc_party_show_fireworks = !enc_party_show_fireworks;
    enc_apply_party_subscene();
}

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

static inline void eyes_anim_start_party(lv_obj_t *eye_l, lv_obj_t *eye_r, lv_obj_t *layer)
{
    enc_party_eye_l = eye_l;
    enc_party_eye_r = eye_r;
    enc_party_layer = layer;
    enc_party_show_fireworks = false;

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

static inline lv_obj_t *eyes_create_radar_badge(lv_obj_t *parent, lv_obj_t **out_arc1, lv_obj_t **out_arc2)
{
    lv_obj_t *badge = lv_obj_create(parent);
    lv_obj_set_size(badge, 18, 14);
    lv_obj_set_style_bg_opa(badge, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(badge, 0, 0);
    lv_obj_set_style_pad_all(badge, 0, 0);
    lv_obj_set_scrollable(badge, false);
    lv_obj_align(badge, LV_ALIGN_TOP_RIGHT, -3, 1);

    lv_obj_t *dot = lv_obj_create(badge);
    lv_obj_set_size(dot, 4, 4);
    lv_obj_set_style_radius(dot, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_color(dot, lv_color_white(), 0);
    lv_obj_set_style_bg_opa(dot, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(dot, 0, 0);
    lv_obj_align(dot, LV_ALIGN_LEFT_MID, 1, 0);

    lv_obj_t *arc1 = lv_arc_create(badge);
    lv_obj_set_size(arc1, 10, 10);
    lv_arc_set_bg_angles(arc1, 315, 45);
    lv_arc_set_angles(arc1, 315, 45);
    lv_obj_remove_style(arc1, NULL, LV_PART_KNOB);
    lv_obj_set_style_arc_width(arc1, 2, LV_PART_INDICATOR);
    lv_obj_set_style_arc_color(arc1, lv_color_white(), LV_PART_INDICATOR);
    lv_obj_set_style_arc_opa(arc1, LV_OPA_TRANSP, LV_PART_MAIN);
    lv_obj_align(arc1, LV_ALIGN_LEFT_MID, 0, 0);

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
