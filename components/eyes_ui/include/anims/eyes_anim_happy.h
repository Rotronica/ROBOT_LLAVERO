/**
 * @file eyes_anim_happy.h
 * @brief 4 variaciones orgánicas e independientes estilo Emo/Eilik/Aibi para `EYES_STATE_HAPPY`:
 *        0. Salto alternado con desfase entre ojo izquierdo y derecho.
 *        1. Guiño cómplice izquierdo mientras el ojo derecho salta y brilla.
 *        2. Guiño cómplice derecho mientras el ojo izquierdo salta y brilla.
 *        3. Risita ("giggle") con sonrisa arqueada amplia y vaivén independiente.
 */

#pragma once
#include "eyes_anim_common.h"

static inline void org_play_happy_variant(uint8_t variant, uint32_t *next_ms)
{
    /* Forma base de sonrisa arqueada suave */
    lv_obj_set_style_radius(org_eye_l, ORG_EYE_W / 2, 0);
    lv_obj_set_style_radius(org_eye_r, ORG_EYE_W / 2, 0);
    lv_obj_set_pos(org_cheek_l, -4, 14);
    lv_obj_set_pos(org_cheek_r, -4, 14);

    switch (variant)
    {
    case 0: /* 1. SALTO ALTERNADO ESTILO EILIK (desfase 90 ms entre ojos + sonrisa dinámica) */
    {
        lv_anim_t bl;
        lv_anim_init(&bl);
        lv_anim_set_var(&bl, org_eye_l);
        lv_anim_set_exec_cb(&bl, org_anim_y_cb);
        lv_anim_set_values(&bl, 3, -6);
        lv_anim_set_duration(&bl, 190);
        lv_anim_set_playback_duration(&bl, 190);
        lv_anim_set_path_cb(&bl, lv_anim_path_ease_in_out);
        lv_anim_set_repeat_count(&bl, 3);
        lv_anim_start(&bl);

        /* Ojo derecho salta 90 ms desfasado para dar ritmo vivo */
        lv_anim_t br = bl;
        lv_anim_set_var(&br, org_eye_r);
        lv_anim_set_delay(&br, 90);
        lv_anim_start(&br);

        /* La mejilla sube ligeramente en cada salto para acentuar el arco ^ ^ */
        lv_anim_t ch;
        lv_anim_init(&ch);
        lv_anim_set_exec_cb(&ch, org_anim_raw_y_cb);
        lv_anim_set_values(&ch, 16, 11);
        lv_anim_set_duration(&ch, 190);
        lv_anim_set_playback_duration(&ch, 190);
        lv_anim_set_repeat_count(&ch, 3);
        lv_anim_set_var(&ch, org_cheek_l);
        lv_anim_start(&ch);
        lv_anim_set_var(&ch, org_cheek_r);
        lv_anim_start(&ch);

        *next_ms = TIME_HAPPY_V0_BOUNCE_MS;
        break;
    }

    case 1: /* 2. GUIÑO CÓMPLICE IZQUIERDO + SALTO ALEGRE DERECHO */
    {
        /* Ojo izquierdo se cierra en arco feliz */
        lv_obj_set_pos(org_cheek_l, -4, 10);
        lv_anim_t wl;
        lv_anim_init(&wl);
        lv_anim_set_var(&wl, org_eye_l);
        lv_anim_set_exec_cb(&wl, org_anim_h_cb);
        lv_anim_set_values(&wl, ORG_EYE_H, 6);
        lv_anim_set_duration(&wl, 150);
        lv_anim_set_playback_delay(&wl, 450);
        lv_anim_set_playback_duration(&wl, 150);
        lv_anim_start(&wl);

        /* Ojo derecho se abre más brillante y da un saltito hacia arriba */
        lv_obj_set_pos(org_cheek_r, -4, 18);
        lv_obj_set_height(org_eye_r, ORG_EYE_H + 3);
        lv_anim_t jump_r;
        lv_anim_init(&jump_r);
        lv_anim_set_var(&jump_r, org_eye_r);
        lv_anim_set_exec_cb(&jump_r, org_anim_y_cb);
        lv_anim_set_values(&jump_r, 0, -5);
        lv_anim_set_duration(&jump_r, 170);
        lv_anim_set_playback_duration(&jump_r, 170);
        lv_anim_set_repeat_count(&jump_r, 2);
        lv_anim_start(&jump_r);

        *next_ms = TIME_HAPPY_V1_WINK_L_MS;
        break;
    }

    case 2: /* 3. GUIÑO CÓMPLICE DERECHO + SALTO ALEGRE IZQUIERDO */
    {
        /* Ojo derecho se cierra en arco feliz */
        lv_obj_set_pos(org_cheek_r, -4, 10);
        lv_anim_t wr;
        lv_anim_init(&wr);
        lv_anim_set_var(&wr, org_eye_r);
        lv_anim_set_exec_cb(&wr, org_anim_h_cb);
        lv_anim_set_values(&wr, ORG_EYE_H, 6);
        lv_anim_set_duration(&wr, 150);
        lv_anim_set_playback_delay(&wr, 450);
        lv_anim_set_playback_duration(&wr, 150);
        lv_anim_start(&wr);

        /* Ojo izquierdo se abre más brillante y da un saltito hacia arriba */
        lv_obj_set_pos(org_cheek_l, -4, 18);
        lv_obj_set_height(org_eye_l, ORG_EYE_H + 3);
        lv_anim_t jump_l;
        lv_anim_init(&jump_l);
        lv_anim_set_var(&jump_l, org_eye_l);
        lv_anim_set_exec_cb(&jump_l, org_anim_y_cb);
        lv_anim_set_values(&jump_l, 0, -5);
        lv_anim_set_duration(&jump_l, 170);
        lv_anim_set_playback_duration(&jump_l, 170);
        lv_anim_set_repeat_count(&jump_l, 2);
        lv_anim_start(&jump_l);

        *next_ms = TIME_HAPPY_V2_WINK_R_MS;
        break;
    }

    default: /* 4. RISITA ("GIGGLE") ESTILO AIBI: Arcos pronunciados + vaivén y rebote */
    {
        lv_obj_set_pos(org_cheek_l, -4, 11);
        lv_obj_set_pos(org_cheek_r, -4, 11);

        /* Vaivén lateral alegre */
        lv_anim_t sway;
        lv_anim_init(&sway);
        lv_anim_set_values(&sway, -4, 4);
        lv_anim_set_duration(&sway, 160);
        lv_anim_set_playback_duration(&sway, 160);
        lv_anim_set_path_cb(&sway, lv_anim_path_ease_in_out);
        lv_anim_set_repeat_count(&sway, 3);
        lv_anim_set_var(&sway, org_eye_l);
        lv_anim_set_exec_cb(&sway, org_anim_xl_cb);
        lv_anim_start(&sway);

        lv_anim_set_delay(&sway, 40);
        lv_anim_set_var(&sway, org_eye_r);
        lv_anim_set_exec_cb(&sway, org_anim_xr_cb);
        lv_anim_start(&sway);

        /* Micro-rebote rápido de risa */
        lv_anim_t giggle;
        lv_anim_init(&giggle);
        lv_anim_set_exec_cb(&giggle, org_anim_y_cb);
        lv_anim_set_values(&giggle, 1, -3);
        lv_anim_set_duration(&giggle, 110);
        lv_anim_set_playback_duration(&giggle, 110);
        lv_anim_set_repeat_count(&giggle, 4);
        lv_anim_set_var(&giggle, org_eye_l);
        lv_anim_start(&giggle);
        lv_anim_set_var(&giggle, org_eye_r);
        lv_anim_start(&giggle);

        *next_ms = TIME_HAPPY_V3_SWAY_MS;
        break;
    }
    }
}
