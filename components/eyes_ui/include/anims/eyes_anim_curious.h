/**
 * @file eyes_anim_curious.h
 * @brief 4 variaciones orgánicas e independientes estilo Emo/Eilik/Aibi para `EYES_STATE_CURIOUS`:
 *        0. Signo de interrogación "?" flotando a un lado mientras los ojos lo miran de reojo.
 *        1. Doble interrogación "¿?" en la franja amarilla + ojos abiertos con doble parpadeo.
 *        2. Inspección cercana ("zoom" hacia el centro) analizando un objeto.
 *        3. Escaneo investigador rápido izquierda -> derecha con desfase independiente.
 */

#pragma once
#include "eyes_anim_common.h"

/** @brief Crea la etiqueta "?" / "¿?" la primera vez que Ignacio entra en `CURIOUS`. */
static inline void org_curious_ensure_question(void)
{
    lv_obj_t *parent = lv_obj_get_parent(org_eye_l);
    if (!parent || org_question_label)
        return;

    org_question_label = lv_label_create(parent);
    lv_label_set_text(org_question_label, "?");
    lv_obj_set_style_text_color(org_question_label, lv_color_white(), 0);
    lv_obj_set_pos(org_question_label, 100, 18);
    lv_obj_set_hidden(org_question_label, true);
}

static inline void org_play_curious_variant(uint8_t variant, uint32_t *next_ms)
{
    org_curious_ensure_question();

    switch (variant)
    {
    case 0: /* 1. SIGNO "?" FLOTANDO A UN LADO + MIRADA DE REOJO HACIA EL SIGNO */
    {
        bool on_right = (esp_random() % 2 == 0);
        int look_dir = on_right ? 8 : -8;

        if (org_question_label)
        {
            lv_label_set_text(org_question_label, "?");
            lv_obj_set_hidden(org_question_label, false);
            lv_obj_set_pos(org_question_label, on_right ? 110 : 10, 22);

            /* Rebote vertical del signo "?" */
            lv_anim_t qy;
            lv_anim_init(&qy);
            lv_anim_set_var(&qy, org_question_label);
            lv_anim_set_exec_cb(&qy, org_anim_raw_y_cb);
            lv_anim_set_values(&qy, 24, 17);
            lv_anim_set_duration(&qy, 320);
            lv_anim_set_playback_duration(&qy, 320);
            lv_anim_set_repeat_count(&qy, 3);
            lv_anim_start(&qy);
        }

        /* Ambos ojos miran hacia arriba y hacia el signo "?" con ligero desfase */
        lv_anim_t lx;
        lv_anim_init(&lx);
        lv_anim_set_values(&lx, 0, look_dir);
        lv_anim_set_duration(&lx, 300);
        lv_anim_set_playback_delay(&lx, 1200);
        lv_anim_set_playback_duration(&lx, 300);
        lv_anim_set_var(&lx, org_eye_l);
        lv_anim_set_exec_cb(&lx, org_anim_xl_cb);
        lv_anim_start(&lx);

        lv_anim_set_delay(&lx, 65);
        lv_anim_set_var(&lx, org_eye_r);
        lv_anim_set_exec_cb(&lx, org_anim_xr_cb);
        lv_anim_start(&lx);

        lv_anim_t ly;
        lv_anim_init(&ly);
        lv_anim_set_exec_cb(&ly, org_anim_y_cb);
        lv_anim_set_values(&ly, 0, -4);
        lv_anim_set_duration(&ly, 300);
        lv_anim_set_playback_delay(&ly, 1200);
        lv_anim_set_playback_duration(&ly, 300);
        lv_anim_set_var(&ly, org_eye_l);
        lv_anim_start(&ly);
        lv_anim_set_var(&ly, org_eye_r);
        lv_anim_start(&ly);

        *next_ms = TIME_CURIOUS_GESTURE_MS + 100;
        break;
    }

    case 1: /* 2. DOBLE INTERROGACIÓN "¿?" ARRIBA + OJOS GRANDES CON DOBLE PARPADEO */
    {
        if (org_question_label)
        {
            lv_label_set_text(org_question_label, "??");
            lv_obj_set_hidden(org_question_label, false);
            lv_obj_set_pos(org_question_label, 56, 2);

            lv_anim_t qy;
            lv_anim_init(&qy);
            lv_anim_set_var(&qy, org_question_label);
            lv_anim_set_exec_cb(&qy, org_anim_raw_y_cb);
            lv_anim_set_values(&qy, 3, 0);
            lv_anim_set_duration(&qy, 250);
            lv_anim_set_playback_duration(&qy, 250);
            lv_anim_set_repeat_count(&qy, 3);
            lv_anim_start(&qy);
        }

        /* Ojos bien abiertos de intriga */
        lv_obj_set_size(org_eye_l, ORG_EYE_W + 2, ORG_EYE_H + 4);
        lv_obj_set_size(org_eye_r, ORG_EYE_W + 2, ORG_EYE_H + 4);

        lv_anim_t dbl;
        lv_anim_init(&dbl);
        lv_anim_set_exec_cb(&dbl, org_anim_h_cb);
        lv_anim_set_values(&dbl, ORG_EYE_H + 4, 3);
        lv_anim_set_duration(&dbl, 85);
        lv_anim_set_playback_duration(&dbl, 85);
        lv_anim_set_delay(&dbl, 450);
        lv_anim_set_repeat_delay(&dbl, 95);
        lv_anim_set_repeat_count(&dbl, 2);
        lv_anim_set_var(&dbl, org_eye_l);
        lv_anim_start(&dbl);
        lv_anim_set_var(&dbl, org_eye_r);
        lv_anim_start(&dbl);

        *next_ms = TIME_CURIOUS_GESTURE_MS;
        break;
    }

    case 2: /* 3. INSPECCIÓN DE CERCA ("ZOOM" ENFOCANDO UN OBJETO AL FRENTE) */
    {
        /* Ambos ojos crecen y convergen ligeramente hacia el centro como enfocando */
        lv_anim_t zh;
        lv_anim_init(&zh);
        lv_anim_set_exec_cb(&zh, org_anim_h_cb);
        lv_anim_set_values(&zh, ORG_EYE_H, 36);
        lv_anim_set_duration(&zh, 350);
        lv_anim_set_playback_delay(&zh, 900);
        lv_anim_set_playback_duration(&zh, 350);
        lv_anim_set_var(&zh, org_eye_l);
        lv_anim_start(&zh);
        lv_anim_set_var(&zh, org_eye_r);
        lv_anim_start(&zh);

        lv_anim_t zw = zh;
        lv_anim_set_exec_cb(&zw, org_anim_w_cb);
        lv_anim_set_values(&zw, ORG_EYE_W, 29);
        lv_anim_set_var(&zw, org_eye_l);
        lv_anim_start(&zw);
        lv_anim_set_var(&zw, org_eye_r);
        lv_anim_start(&zw);

        /* Convergencia suave hacia el centro */
        lv_anim_t cl;
        lv_anim_init(&cl);
        lv_anim_set_var(&cl, org_eye_l);
        lv_anim_set_exec_cb(&cl, org_anim_xl_cb);
        lv_anim_set_values(&cl, 0, 3);
        lv_anim_set_duration(&cl, 350);
        lv_anim_set_playback_delay(&cl, 900);
        lv_anim_set_playback_duration(&cl, 350);
        lv_anim_start(&cl);

        lv_anim_t cr = cl;
        lv_anim_set_var(&cr, org_eye_r);
        lv_anim_set_exec_cb(&cr, org_anim_xr_cb);
        lv_anim_set_values(&cr, 0, -3);
        lv_anim_start(&cr);

        *next_ms = TIME_CURIOUS_GESTURE_MS;
        break;
    }

    default: /* 4. ESCANEO INVESTIGADOR RÁPIDO CON DESFASE INDEPENDIENTE */
    {
        lv_anim_t sc_l;
        lv_anim_init(&sc_l);
        lv_anim_set_var(&sc_l, org_eye_l);
        lv_anim_set_exec_cb(&sc_l, org_anim_xl_cb);
        lv_anim_set_values(&sc_l, -8, 8);
        lv_anim_set_duration(&sc_l, 550);
        lv_anim_set_playback_duration(&sc_l, 550);
        lv_anim_set_path_cb(&sc_l, lv_anim_path_ease_in_out);
        lv_anim_set_repeat_count(&sc_l, 2);
        lv_anim_start(&sc_l);

        lv_anim_t sc_r = sc_l;
        lv_anim_set_var(&sc_r, org_eye_r);
        lv_anim_set_exec_cb(&sc_r, org_anim_xr_cb);
        lv_anim_set_delay(&sc_r, 80);
        lv_anim_start(&sc_r);

        *next_ms = TIME_CURIOUS_GESTURE_MS + 250;
        break;
    }
    }
}
