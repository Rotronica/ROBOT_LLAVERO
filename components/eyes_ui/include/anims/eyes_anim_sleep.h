/**
 * @file eyes_anim_sleep.h
 * @brief 4 variaciones orgánicas e independientes estilo Emo/Eilik/Aibi para `EYES_STATE_SLEEP`:
 *        0. Respiración tranquila desfasada + letra "z" flotando en la franja amarilla.
 *        1. Ronquido profundo con suspiro vertical + "Z" grande.
 *        2. Sueño REM (movimiento rápido independiente bajo los párpados cerrados).
 *        3. Medio dormido (entreabre un solo ojo brevemente y vuelve a cerrar).
 */

#pragma once
#include "eyes_anim_common.h"

/** @brief Crea la etiqueta "z z" 100% dentro del área azul superior izquierda (`y = 18..29`),
 *         lejos de la franja amarilla (`y < 16`) y lejos de la antena de radar (`x > 106`). */
static inline void org_sleep_ensure_zzz(void)
{
    lv_obj_t *parent = lv_obj_get_parent(org_eye_l);
    if (!parent || org_zzz_label)
        return;

    org_zzz_label = lv_label_create(parent);
    lv_label_set_text(org_zzz_label, "z z");
    lv_obj_set_style_text_color(org_zzz_label, lv_color_white(), 0);
    lv_obj_set_pos(org_zzz_label, 14, 21);
    lv_obj_set_hidden(org_zzz_label, true);
}


static inline void org_play_sleep_variant(uint8_t variant, uint32_t *next_ms)
{
    org_sleep_ensure_zzz();

    lv_obj_set_style_radius(org_eye_l, 3, 0);
    lv_obj_set_style_radius(org_eye_r, 3, 0);
    lv_obj_set_height(org_eye_l, 4);
    lv_obj_set_height(org_eye_r, 4);

    switch (variant)
    {
    case 0: /* 1. RESPIRACIÓN TRANQUILA DESFASADA + "z" FLOTANDO */
    {
        lv_anim_t br_l;
        lv_anim_init(&br_l);
        lv_anim_set_var(&br_l, org_eye_l);
        lv_anim_set_exec_cb(&br_l, org_anim_w_cb);
        lv_anim_set_values(&br_l, 20, 26);
        lv_anim_set_duration(&br_l, 1300);
        lv_anim_set_playback_duration(&br_l, 1300);
        lv_anim_set_path_cb(&br_l, lv_anim_path_ease_in_out);
        lv_anim_start(&br_l);

        lv_anim_t br_r = br_l;
        lv_anim_set_var(&br_r, org_eye_r);
        lv_anim_set_delay(&br_r, 150);
        lv_anim_start(&br_r);

                if (org_zzz_label)
        {
            lv_label_set_text(org_zzz_label, "z");
            lv_obj_set_hidden(org_zzz_label, false);
            lv_obj_set_pos(org_zzz_label, 18, 23);

            lv_anim_t zf;
            lv_anim_init(&zf);
            lv_anim_set_var(&zf, org_zzz_label);
            lv_anim_set_exec_cb(&zf, org_anim_raw_y_cb);
            /* Rango 100% dentro del área azul (y = 24 -> 18, nunca cruza y = 16) */
            lv_anim_set_values(&zf, 24, 18);
            lv_anim_set_duration(&zf, 1300);
            lv_anim_set_playback_duration(&zf, 1300);
            lv_anim_start(&zf);
        }


        *next_ms = TIME_SLEEP_GESTURE_MS;
        break;
    }

    case 1: /* 2. RONQUIDO PROFUNDO ("z Z") CON SUSPIRO VERTICAL */
    {
        lv_anim_t sn_l;
        lv_anim_init(&sn_l);
        lv_anim_set_var(&sn_l, org_eye_l);
        lv_anim_set_exec_cb(&sn_l, org_anim_w_cb);
        lv_anim_set_values(&sn_l, 18, 31);
        lv_anim_set_duration(&sn_l, 1450);
        lv_anim_set_playback_duration(&sn_l, 1450);
        lv_anim_set_path_cb(&sn_l, lv_anim_path_ease_in_out);
        lv_anim_start(&sn_l);

        lv_anim_t sn_r = sn_l;
        lv_anim_set_var(&sn_r, org_eye_r);
        lv_anim_set_delay(&sn_r, 120);
        lv_anim_start(&sn_r);

        /* Ligero descenso de suspiro al exhalar */
        lv_anim_t sigh;
        lv_anim_init(&sigh);
        lv_anim_set_exec_cb(&sigh, org_anim_y_cb);
        lv_anim_set_values(&sigh, -1, 3);
        lv_anim_set_duration(&sigh, 1450);
        lv_anim_set_playback_duration(&sigh, 1450);
        lv_anim_set_var(&sigh, org_eye_l);
        lv_anim_start(&sigh);
        lv_anim_set_var(&sigh, org_eye_r);
        lv_anim_start(&sigh);

        if (org_zzz_label)
        {
            lv_label_set_text(org_zzz_label, "z z");
            lv_obj_set_hidden(org_zzz_label, false);
            lv_obj_set_pos(org_zzz_label, 14, 23);

            lv_anim_t zf;
            lv_anim_init(&zf);
            lv_anim_set_var(&zf, org_zzz_label);
            lv_anim_set_exec_cb(&zf, org_anim_raw_y_cb);
            /* Rango 100% dentro del área azul (y = 24 -> 17, margen libre arriba de ojos --) */
            lv_anim_set_values(&zf, 24, 17);
            lv_anim_set_duration(&zf, 1450);
            lv_anim_set_playback_duration(&zf, 1450);
            lv_anim_start(&zf);
        }

        *next_ms = TIME_SLEEP_GESTURE_MS + 200;
        break;
    }

    case 2: /* 3. SUEÑO REM (SOÑANDO: MOVIMIENTO RÁPIDO BAJO PÁRPADOS CERRADOS) */
    {
        lv_obj_set_width(org_eye_l, 22);
        lv_obj_set_width(org_eye_r, 22);

        lv_anim_t rem_l;
        lv_anim_init(&rem_l);
        lv_anim_set_var(&rem_l, org_eye_l);
        lv_anim_set_exec_cb(&rem_l, org_anim_xl_cb);
        lv_anim_set_values(&rem_l, -4, 4);
        lv_anim_set_duration(&rem_l, 160);
        lv_anim_set_playback_duration(&rem_l, 160);
        lv_anim_set_repeat_count(&rem_l, 3);
        lv_anim_start(&rem_l);

        lv_anim_t rem_r = rem_l;
        lv_anim_set_var(&rem_r, org_eye_r);
        lv_anim_set_exec_cb(&rem_r, org_anim_xr_cb);
        lv_anim_set_delay(&rem_r, 80);
        lv_anim_start(&rem_r);

        *next_ms = TIME_SLEEP_GESTURE_MS - 600;
        break;
    }

    default: /* 4. MEDIO DORMIDO (ENTREABRE UN OJO BREVEMENTE Y VUELVE A CERRAR) */
    {
        bool left_peeks = (esp_random() % 2 == 0);
        lv_obj_t *peek_eye = left_peeks ? org_eye_l : org_eye_r;

        lv_obj_set_width(org_eye_l, 23);
        lv_obj_set_width(org_eye_r, 23);

        lv_anim_t peek;
        lv_anim_init(&peek);
        lv_anim_set_var(&peek, peek_eye);
        lv_anim_set_exec_cb(&peek, org_anim_h_cb);
        lv_anim_set_values(&peek, 4, 11);
        lv_anim_set_duration(&peek, 320);
        lv_anim_set_playback_delay(&peek, 500);
        lv_anim_set_playback_duration(&peek, 320);
        lv_anim_set_delay(&peek, 400);
        lv_anim_start(&peek);

        *next_ms = TIME_SLEEP_GESTURE_MS - 400;
        break;
    }
    }
}
