/**
 * @file eyes_anim_neutral.h
 * @brief 4 variaciones expresivas e independientes para `EYES_STATE_NEUTRAL`:
 *        0. Clásica mirada horizontal con perspectiva 3D + parpadeo.
 *        1. Vibración / escalofrío independiente entre ojo izquierdo y derecho + parpadeo.
 *        2. Mirada diagonal hacia ABAJO (izquierda/derecha) + doble parpadeo.
 *        3. Mirada diagonal hacia ARRIBA (izquierda/derecha) + parpadeo asimétrico.
 */

#pragma once
#include "eyes_anim_common.h"

/** @brief Helper interno para parpadeo natural continuo con ligero desfase orgánico entre ojos. */
static inline void org_neutral_start_blink(uint32_t interval_ms)
{
    lv_anim_t bl;
    lv_anim_init(&bl);
    lv_anim_set_exec_cb(&bl, org_anim_h_cb);
    lv_anim_set_values(&bl, ORG_EYE_H, 3);
    lv_anim_set_duration(&bl, 100);
    lv_anim_set_playback_duration(&bl, 100);
    lv_anim_set_repeat_delay(&bl, interval_ms);
    lv_anim_set_repeat_count(&bl, LV_ANIM_REPEAT_INFINITE);
    lv_anim_set_var(&bl, org_eye_l);
    lv_anim_start(&bl);

    /* El ojo derecho parpadea 35 ms después para darle naturalidad orgánica */
    lv_anim_t br = bl;
    lv_anim_set_delay(&br, 35);
    lv_anim_set_var(&br, org_eye_r);
    lv_anim_start(&br);
}

static inline void org_play_neutral_variant(uint8_t variant, uint32_t *next_ms)
{
    switch (variant)
    {
    case 0: /* 1. CLÁSICA EMO: Mirada horizontal suave con perspectiva 3D + parpadeo */
    {
        org_neutral_start_blink(2600);

        lv_anim_t look;
        lv_anim_init(&look);
        lv_anim_set_values(&look, -9, 9);
        lv_anim_set_duration(&look, 1200);
        lv_anim_set_playback_duration(&look, 1200);
        lv_anim_set_repeat_delay(&look, 850);
        lv_anim_set_path_cb(&look, lv_anim_path_ease_in_out);
        lv_anim_set_repeat_count(&look, LV_ANIM_REPEAT_INFINITE);

        lv_anim_set_var(&look, org_eye_l);
        lv_anim_set_exec_cb(&look, org_anim_xl_cb);
        lv_anim_start(&look);

        /* Ligero desfase de 60 ms entre ojos al girar para que se sientan independientes */
        lv_anim_set_delay(&look, 60);
        lv_anim_set_var(&look, org_eye_r);
        lv_anim_set_exec_cb(&look, org_anim_xr_cb);
        lv_anim_start(&look);

        lv_anim_t persp_l;
        lv_anim_init(&persp_l);
        lv_anim_set_exec_cb(&persp_l, org_anim_w_cb);
        lv_anim_set_values(&persp_l, ORG_EYE_W + 2, ORG_EYE_W - 3);
        lv_anim_set_duration(&persp_l, 1200);
        lv_anim_set_playback_duration(&persp_l, 1200);
        lv_anim_set_repeat_delay(&persp_l, 850);
        lv_anim_set_repeat_count(&persp_l, LV_ANIM_REPEAT_INFINITE);
        lv_anim_set_var(&persp_l, org_eye_l);
        lv_anim_start(&persp_l);

        lv_anim_t persp_r = persp_l;
        lv_anim_set_values(&persp_r, ORG_EYE_W - 3, ORG_EYE_W + 2);
        lv_anim_set_var(&persp_r, org_eye_r);
        lv_anim_start(&persp_r);

        *next_ms = TIME_NEUTRAL_V0_CLASSIC_MS;
        break;
    }

    case 1: /* 2. VIBRACIÓN / ESCALOFRÍO JUGUETÓN INDEPENDIENTE + PARPADEO */
    {
        org_neutral_start_blink(2200);

        /* Ojo izquierdo vibra horizontalmente en ráfagas cortas */
        lv_anim_t vib_l;
        lv_anim_init(&vib_l);
        lv_anim_set_var(&vib_l, org_eye_l);
        lv_anim_set_exec_cb(&vib_l, org_anim_xl_cb);
        lv_anim_set_values(&vib_l, -2, 2);
        lv_anim_set_duration(&vib_l, 65);
        lv_anim_set_playback_duration(&vib_l, 65);
        lv_anim_set_repeat_count(&vib_l, 6);
        lv_anim_start(&vib_l);

        /* Ojo derecho vibra en vertical con desfase para dar libertad individual */
        lv_anim_t vib_r;
        lv_anim_init(&vib_r);
        lv_anim_set_var(&vib_r, org_eye_r);
        lv_anim_set_exec_cb(&vib_r, org_anim_y_cb);
        lv_anim_set_values(&vib_r, -2, 2);
        lv_anim_set_duration(&vib_r, 70);
        lv_anim_set_playback_duration(&vib_r, 70);
        lv_anim_set_delay(&vib_r, 120);
        lv_anim_set_repeat_count(&vib_r, 6);
        lv_anim_start(&vib_r);

        *next_ms = TIME_NEUTRAL_V1_ATTENTIVE_MS;
        break;
    }

    case 2: /* 3. MIRADA DIAGONAL HACIA ABAJO (IZQ O DER) + DOBLE PARPADEO */
    {
        int dir_x = (esp_random() % 2 == 0) ? -9 : 9;
        int dir_y = 5; /* Abajo, manteniendo tamaño completo del ojo */

        lv_anim_t lx;
        lv_anim_init(&lx);
        lv_anim_set_values(&lx, 0, dir_x);
        lv_anim_set_duration(&lx, 360);
        lv_anim_set_playback_delay(&lx, 3600);
        lv_anim_set_playback_duration(&lx, 360);
        lv_anim_set_path_cb(&lx, lv_anim_path_ease_in_out);
        lv_anim_set_var(&lx, org_eye_l);
        lv_anim_set_exec_cb(&lx, org_anim_xl_cb);
        lv_anim_start(&lx);

        lv_anim_set_delay(&lx, 50);
        lv_anim_set_var(&lx, org_eye_r);
        lv_anim_set_exec_cb(&lx, org_anim_xr_cb);
        lv_anim_start(&lx);

        lv_anim_t ly;
        lv_anim_init(&ly);
        lv_anim_set_exec_cb(&ly, org_anim_y_cb);
        lv_anim_set_values(&ly, 0, dir_y);
        lv_anim_set_duration(&ly, 360);
        lv_anim_set_playback_delay(&ly, 3600);
        lv_anim_set_playback_duration(&ly, 360);
        lv_anim_set_var(&ly, org_eye_l);
        lv_anim_start(&ly);

        lv_anim_set_delay(&ly, 50);
        lv_anim_set_var(&ly, org_eye_r);
        lv_anim_start(&ly);

        /* Doble parpadeo rápido estilo Aibi */
        lv_anim_t dbl;
        lv_anim_init(&dbl);
        lv_anim_set_exec_cb(&dbl, org_anim_h_cb);
        lv_anim_set_values(&dbl, ORG_EYE_H, 3);
        lv_anim_set_duration(&dbl, 85);
        lv_anim_set_playback_duration(&dbl, 85);
        lv_anim_set_delay(&dbl, 1300);
        lv_anim_set_repeat_delay(&dbl, 95);
        lv_anim_set_repeat_count(&dbl, 2);
        lv_anim_set_var(&dbl, org_eye_l);
        lv_anim_start(&dbl);
        lv_anim_set_var(&dbl, org_eye_r);
        lv_anim_start(&dbl);

        *next_ms = TIME_NEUTRAL_V2_CURIOUS_MS;
        break;
    }

    default: /* 4. MIRADA DIAGONAL HACIA ARRIBA (IZQ O DER) + PARPADEO NATURAL */
    {
        int dir_x = (esp_random() % 2 == 0) ? -9 : 9;
        int dir_y = -6; /* Arriba, manteniendo tamaño completo del ojo */

        lv_anim_t lx;
        lv_anim_init(&lx);
        lv_anim_set_values(&lx, 0, dir_x);
        lv_anim_set_duration(&lx, 380);
        lv_anim_set_playback_delay(&lx, 3600);
        lv_anim_set_playback_duration(&lx, 380);
        lv_anim_set_path_cb(&lx, lv_anim_path_ease_in_out);
        lv_anim_set_var(&lx, org_eye_l);
        lv_anim_set_exec_cb(&lx, org_anim_xl_cb);
        lv_anim_start(&lx);

        lv_anim_set_delay(&lx, 55);
        lv_anim_set_var(&lx, org_eye_r);
        lv_anim_set_exec_cb(&lx, org_anim_xr_cb);
        lv_anim_start(&lx);

        lv_anim_t ly;
        lv_anim_init(&ly);
        lv_anim_set_exec_cb(&ly, org_anim_y_cb);
        lv_anim_set_values(&ly, 0, dir_y);
        lv_anim_set_duration(&ly, 380);
        lv_anim_set_playback_delay(&ly, 3600);
        lv_anim_set_playback_duration(&ly, 380);
        lv_anim_set_var(&ly, org_eye_l);
        lv_anim_start(&ly);

        lv_anim_set_delay(&ly, 55);
        lv_anim_set_var(&ly, org_eye_r);
        lv_anim_start(&ly);

        org_neutral_start_blink(2300);

        *next_ms = TIME_NEUTRAL_V3_RELAXED_MS;
        break;
    }
    }
}
