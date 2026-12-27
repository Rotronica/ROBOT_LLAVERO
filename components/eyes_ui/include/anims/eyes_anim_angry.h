/**
 * @file eyes_anim_angry.h
 * @brief 4 variaciones bien diferenciadas e independientes para `EYES_STATE_ANGRY`:
 *        0. Símbolo de vena de enojo anime (💢) latiendo en la franja amarilla + ceño vibrante.
 *        1. Mirada fulminante estrecha ("glare") mirando de reojo con desfase entre ojos.
 *        2. Berrinche explosivo con ojos cerrados en "> <" rebotando.
 *        3. Resoplido vertical fuerte + tic nervioso involuntario en un solo ojo.
 */

#pragma once
#include "eyes_anim_common.h"

/** @brief Construye el símbolo de vena de enojo anime (💢, 14x14 px) con 4 arcos opuestos. */
static inline void org_angry_ensure_vein(void)
{
    lv_obj_t *parent = lv_obj_get_parent(org_eye_l);
    if (!parent || org_anger_vein)
        return;

    org_anger_vein = lv_obj_create(parent);
    lv_obj_set_size(org_anger_vein, 14, 14);
    lv_obj_set_style_bg_opa(org_anger_vein, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(org_anger_vein, 0, 0);
    lv_obj_set_style_pad_all(org_anger_vein, 0, 0);
    lv_obj_set_scrollable(org_anger_vein, false);
    lv_obj_set_style_transform_pivot_x(org_anger_vein, 7, 0);
    lv_obj_set_style_transform_pivot_y(org_anger_vein, 7, 0);
    lv_obj_set_pos(org_anger_vein, 16, 1);

    /* 4 curvas en las 4 esquinas formando el símbolo clásico 💢 */
    const lv_align_t aligns[4] = {LV_ALIGN_TOP_LEFT, LV_ALIGN_TOP_RIGHT, LV_ALIGN_BOTTOM_LEFT, LV_ALIGN_BOTTOM_RIGHT};
    const uint16_t start_ang[4] = {0, 90, 270, 180};

    for (int i = 0; i < 4; i++)
    {
        lv_obj_t *arc = lv_arc_create(org_anger_vein);
        lv_obj_set_size(arc, 8, 8);
        lv_arc_set_bg_angles(arc, start_ang[i], start_ang[i] + 90);
        lv_arc_set_angles(arc, start_ang[i], start_ang[i] + 90);
        lv_obj_remove_style(arc, NULL, LV_PART_KNOB);
        lv_obj_set_style_arc_width(arc, 2, LV_PART_INDICATOR);
        lv_obj_set_style_arc_color(arc, lv_color_white(), LV_PART_INDICATOR);
        lv_obj_set_style_arc_opa(arc, LV_OPA_TRANSP, LV_PART_MAIN);
        lv_obj_align(arc, aligns[i], 0, 0);
    }

    lv_obj_set_hidden(org_anger_vein, true);
}

static inline void org_play_angry_variant(uint8_t variant, uint32_t *next_ms)
{
    org_angry_ensure_vein();
    int center_x = -(ORG_LID_W - ORG_EYE_W) / 2;

    lv_obj_set_style_radius(org_eye_l, 5, 0);
    lv_obj_set_style_radius(org_eye_r, 5, 0);
    lv_obj_set_pos(org_lid_l, center_x, -5);
    lv_obj_set_style_transform_rotation(org_lid_l, 230, 0);
    lv_obj_set_pos(org_lid_r, center_x, -5);
    lv_obj_set_style_transform_rotation(org_lid_r, -230, 0);

    switch (variant)
    {
    case 0: /* 1. SÍMBOLO DE VENA ANIME (💢) LATIENDO + CEÑO VIBRANTE */
    {
        if (org_anger_vein)
        {
            lv_obj_set_hidden(org_anger_vein, false);
            lv_obj_set_pos(org_anger_vein, 16, 1);

            /* Latido de rabia del símbolo 💢 */
            lv_anim_t pulse;
            lv_anim_init(&pulse);
            lv_anim_set_var(&pulse, org_anger_vein);
            lv_anim_set_exec_cb(&pulse, org_anim_scale_cb);
            lv_anim_set_values(&pulse, 220, 310);
            lv_anim_set_duration(&pulse, 160);
            lv_anim_set_playback_duration(&pulse, 160);
            lv_anim_set_repeat_count(&pulse, 4);
            lv_anim_start(&pulse);
        }

        /* Temblor rápido independiente entre ojos */
        lv_anim_t sh_l;
        lv_anim_init(&sh_l);
        lv_anim_set_var(&sh_l, org_eye_l);
        lv_anim_set_exec_cb(&sh_l, org_anim_xl_cb);
        lv_anim_set_values(&sh_l, -2, 2);
        lv_anim_set_duration(&sh_l, 65);
        lv_anim_set_playback_duration(&sh_l, 65);
        lv_anim_set_repeat_count(&sh_l, 6);
        lv_anim_start(&sh_l);

        lv_anim_t sh_r = sh_l;
        lv_anim_set_var(&sh_r, org_eye_r);
        lv_anim_set_exec_cb(&sh_r, org_anim_xr_cb);
        lv_anim_set_delay(&sh_r, 35);
        lv_anim_start(&sh_r);

        *next_ms = TIME_ANGRY_GESTURE_MS + 250;
        break;
    }

    case 1: /* 2. MIRADA FULMINANTE ESTRECHA ("GLARE") DE REOJO */
    {
        /* Ojos estrechos y afilados con cejas muy bajas */
        lv_obj_set_height(org_eye_l, 15);
        lv_obj_set_height(org_eye_r, 15);
        lv_obj_set_pos(org_lid_l, center_x, -9);
        lv_obj_set_pos(org_lid_r, center_x, -9);

        int glare_dir = (esp_random() % 2 == 0) ? -7 : 7;
        lv_anim_t gl;
        lv_anim_init(&gl);
        lv_anim_set_values(&gl, 0, glare_dir);
        lv_anim_set_duration(&gl, 280);
        lv_anim_set_playback_delay(&gl, 650);
        lv_anim_set_playback_duration(&gl, 280);
        lv_anim_set_var(&gl, org_eye_l);
        lv_anim_set_exec_cb(&gl, org_anim_xl_cb);
        lv_anim_start(&gl);

        lv_anim_set_delay(&gl, 80);
        lv_anim_set_var(&gl, org_eye_r);
        lv_anim_set_exec_cb(&gl, org_anim_xr_cb);
        lv_anim_start(&gl);

        *next_ms = TIME_ANGRY_GESTURE_MS + 200;
        break;
    }

    case 2: /* 3. BERRINCHE EXPLOSIVO (OJOS APRETADOS EN "> <" REBOTANDO) */
    {
        /* Aplasta los ojos en rendijas inclinadas hacia el centro */
        lv_obj_set_height(org_eye_l, 9);
        lv_obj_set_height(org_eye_r, 9);
        lv_obj_set_pos(org_lid_l, center_x, -11);
        lv_obj_set_style_transform_rotation(org_lid_l, 260, 0);
        lv_obj_set_pos(org_lid_r, center_x, -11);
        lv_obj_set_style_transform_rotation(org_lid_r, -260, 0);

        lv_anim_t tantrum;
        lv_anim_init(&tantrum);
        lv_anim_set_exec_cb(&tantrum, org_anim_y_cb);
        lv_anim_set_values(&tantrum, -3, 4);
        lv_anim_set_duration(&tantrum, 110);
        lv_anim_set_playback_duration(&tantrum, 110);
        lv_anim_set_repeat_count(&tantrum, 4);
        lv_anim_set_var(&tantrum, org_eye_l);
        lv_anim_start(&tantrum);

        lv_anim_set_delay(&tantrum, 55);
        lv_anim_set_var(&tantrum, org_eye_r);
        lv_anim_start(&tantrum);

        *next_ms = TIME_ANGRY_GESTURE_MS;
        break;
    }

    default: /* 4. RESOPLIDO VERTICAL + TIC NERVIOSO EN UN SOLO OJO */
    {
        bool left_tic = (esp_random() % 2 == 0);
        lv_obj_t *tic_eye = left_tic ? org_eye_l : org_eye_r;

        /* Resoplido fuerte hacia abajo */
        lv_anim_t puff;
        lv_anim_init(&puff);
        lv_anim_set_exec_cb(&puff, org_anim_y_cb);
        lv_anim_set_values(&puff, -2, 5);
        lv_anim_set_duration(&puff, 150);
        lv_anim_set_playback_duration(&puff, 220);
        lv_anim_set_var(&puff, org_eye_l);
        lv_anim_start(&puff);
        lv_anim_set_var(&puff, org_eye_r);
        lv_anim_start(&puff);

        /* Tic nervioso involuntario en un solo ojo */
        lv_anim_t tic;
        lv_anim_init(&tic);
        lv_anim_set_var(&tic, tic_eye);
        lv_anim_set_exec_cb(&tic, org_anim_h_cb);
        lv_anim_set_values(&tic, ORG_EYE_H, 6);
        lv_anim_set_duration(&tic, 75);
        lv_anim_set_playback_duration(&tic, 75);
        lv_anim_set_delay(&tic, 380);
        lv_anim_set_repeat_delay(&tic, 90);
        lv_anim_set_repeat_count(&tic, 2);
        lv_anim_start(&tic);

        *next_ms = TIME_ANGRY_GESTURE_MS + 150;
        break;
    }
    }
}
