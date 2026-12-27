/**
 * @file eyes_anim_sad.h
 * @brief 4 variaciones expresivas e independientes estilo Emo/Eilik para `EYES_STATE_SAD`:
 *        0. Suspiro profundo asimétrico con desfase entre ojos.
 *        1. Mirada cabizbaja lateral buscando atención.
 *        2. Llanto real con lágrimas cayendo desde ambos ojos (😢).
 *        3. Puchero tembloroso con parpadeo lento y pesado.
 */

#pragma once
#include "eyes_anim_common.h"

/** @brief Crea las dos gotas de lágrima la primera vez que Ignacio llora. */
static inline void org_sad_ensure_tears(void)
{
    lv_obj_t *parent = lv_obj_get_parent(org_eye_l);
    if (!parent)
        return;

    if (!org_tear_l)
    {
        org_tear_l = lv_obj_create(parent);
        lv_obj_set_size(org_tear_l, 3, 5);
        lv_obj_set_style_bg_color(org_tear_l, lv_color_white(), 0);
        lv_obj_set_style_bg_opa(org_tear_l, LV_OPA_COVER, 0);
        lv_obj_set_style_border_width(org_tear_l, 0, 0);
        lv_obj_set_style_radius(org_tear_l, LV_RADIUS_CIRCLE, 0);
        lv_obj_set_hidden(org_tear_l, true);
    }

    if (!org_tear_r)
    {
        org_tear_r = lv_obj_create(parent);
        lv_obj_set_size(org_tear_r, 3, 5);
        lv_obj_set_style_bg_color(org_tear_r, lv_color_white(), 0);
        lv_obj_set_style_bg_opa(org_tear_r, LV_OPA_COVER, 0);
        lv_obj_set_style_border_width(org_tear_r, 0, 0);
        lv_obj_set_style_radius(org_tear_r, LV_RADIUS_CIRCLE, 0);
        lv_obj_set_hidden(org_tear_r, true);
    }
}

static inline void org_play_sad_variant(uint8_t variant, uint32_t *next_ms)
{
    int center_x = -(ORG_LID_W - ORG_EYE_W) / 2;
    lv_obj_set_height(org_eye_l, 27);
    lv_obj_set_height(org_eye_r, 27);
    lv_obj_set_pos(org_lid_l, center_x, -6);
    lv_obj_set_style_transform_rotation(org_lid_l, -230, 0);
    lv_obj_set_pos(org_lid_r, center_x, -6);
    lv_obj_set_style_transform_rotation(org_lid_r, 230, 0);

    switch (variant)
    {
    case 0: /* 1. SUSPIRO PROFUNDO ASIMÉTRICO (desfase de 140 ms entre ojos) */
    {
        lv_anim_t dl;
        lv_anim_init(&dl);
        lv_anim_set_var(&dl, org_eye_l);
        lv_anim_set_exec_cb(&dl, org_anim_y_cb);
        lv_anim_set_values(&dl, 0, 6);
        lv_anim_set_duration(&dl, 700);
        lv_anim_set_playback_delay(&dl, 450);
        lv_anim_set_playback_duration(&dl, 700);
        lv_anim_set_path_cb(&dl, lv_anim_path_ease_in_out);
        lv_anim_start(&dl);

        lv_anim_t dr = dl;
        lv_anim_set_var(&dr, org_eye_r);
        lv_anim_set_delay(&dr, 140);
        lv_anim_start(&dr);

        /* Encogimiento suave durante el suspiro */
        lv_anim_t sh;
        lv_anim_init(&sh);
        lv_anim_set_exec_cb(&sh, org_anim_h_cb);
        lv_anim_set_values(&sh, 27, 21);
        lv_anim_set_duration(&sh, 700);
        lv_anim_set_playback_delay(&sh, 450);
        lv_anim_set_playback_duration(&sh, 700);
        lv_anim_set_var(&sh, org_eye_l);
        lv_anim_start(&sh);
        lv_anim_set_var(&sh, org_eye_r);
        lv_anim_start(&sh);

        *next_ms = TIME_SAD_V0_SIGH_MS;
        break;
    }

    case 1: /* 2. MIRADA CABIZBAJA LATERAL BUSCANDO CARIÑO */
    {
        lv_obj_set_y(org_eye_l, ORG_EYE_OFFSET_Y + 3);
        lv_obj_set_y(org_eye_r, ORG_EYE_OFFSET_Y + 3);

        lv_anim_t l;
        lv_anim_init(&l);
        lv_anim_set_values(&l, -6, 6);
        lv_anim_set_duration(&l, 850);
        lv_anim_set_playback_duration(&l, 850);
        lv_anim_set_path_cb(&l, lv_anim_path_ease_in_out);
        lv_anim_set_var(&l, org_eye_l);
        lv_anim_set_exec_cb(&l, org_anim_xl_cb);
        lv_anim_start(&l);

        lv_anim_set_delay(&l, 90);
        lv_anim_set_var(&l, org_eye_r);
        lv_anim_set_exec_cb(&l, org_anim_xr_cb);
        lv_anim_start(&l);

        *next_ms = TIME_SAD_V1_LOOK_DOWN_MS;
        break;
    }

    case 2: /* 3. LLANTO REAL CON LÁGRIMAS CAYENDO (😢) */
    {
        org_sad_ensure_tears();

        /* Ojos entrecerrados por el llanto con sollozo vertical */
        lv_obj_set_height(org_eye_l, 22);
        lv_obj_set_height(org_eye_r, 22);
        lv_obj_set_pos(org_lid_l, center_x, -4);
        lv_obj_set_pos(org_lid_r, center_x, -4);

        lv_anim_t sob;
        lv_anim_init(&sob);
        lv_anim_set_exec_cb(&sob, org_anim_y_cb);
        lv_anim_set_values(&sob, 1, -2);
        lv_anim_set_duration(&sob, 160);
        lv_anim_set_playback_duration(&sob, 160);
        lv_anim_set_repeat_count(&sob, 5);
        lv_anim_set_var(&sob, org_eye_l);
        lv_anim_start(&sob);
        lv_anim_set_var(&sob, org_eye_r);
        lv_anim_start(&sob);

        /* Lágrimas cayendo alternadamente desde cada ojo (y = 48 -> 63) */
        if (org_tear_l && org_tear_r)
        {
            lv_obj_set_hidden(org_tear_l, false);
            lv_obj_set_hidden(org_tear_r, false);
            lv_obj_set_pos(org_tear_l, 32, 48);
            lv_obj_set_pos(org_tear_r, 92, 48);

            lv_anim_t tl;
            lv_anim_init(&tl);
            lv_anim_set_var(&tl, org_tear_l);
            lv_anim_set_exec_cb(&tl, org_anim_raw_y_cb);
            lv_anim_set_values(&tl, 48, 63);
            lv_anim_set_duration(&tl, 650);
            lv_anim_set_path_cb(&tl, lv_anim_path_ease_in);
            lv_anim_set_repeat_count(&tl, 3);
            lv_anim_start(&tl);

            lv_anim_t tr = tl;
            lv_anim_set_var(&tr, org_tear_r);
            lv_anim_set_delay(&tr, 320);
            lv_anim_start(&tr);
        }

        *next_ms = TIME_SAD_V2_POUT_MS;
        break;
    }

    default: /* 4. PUCHERO TEMBLOROSO + PARPADEO LENTO Y PESADO */
    {
        lv_anim_t t;
        lv_anim_init(&t);
        lv_anim_set_values(&t, -1, 1);
        lv_anim_set_duration(&t, 85);
        lv_anim_set_playback_duration(&t, 85);
        lv_anim_set_repeat_count(&t, 4);
        lv_anim_set_var(&t, org_eye_l);
        lv_anim_set_exec_cb(&t, org_anim_xl_cb);
        lv_anim_start(&t);
        lv_anim_set_var(&t, org_eye_r);
        lv_anim_set_exec_cb(&t, org_anim_xr_cb);
        lv_anim_start(&t);

        lv_anim_t b;
        lv_anim_init(&b);
        lv_anim_set_exec_cb(&b, org_anim_h_cb);
        lv_anim_set_values(&b, 27, 4);
        lv_anim_set_duration(&b, 380);
        lv_anim_set_playback_delay(&b, 300);
        lv_anim_set_playback_duration(&b, 380);
        lv_anim_set_delay(&b, 450);
        lv_anim_set_var(&b, org_eye_l);
        lv_anim_start(&b);
        lv_anim_set_var(&b, org_eye_r);
        lv_anim_start(&b);

        *next_ms = TIME_SAD_V3_HEAVY_BLINK_MS;
        break;
    }
    }
}
