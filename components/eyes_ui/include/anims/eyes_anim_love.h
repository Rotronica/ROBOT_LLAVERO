/**
 * @file eyes_anim_love.h
 * @brief 4 variaciones expresivas e independientes estilo Emo/Eilik/Aibi para `EYES_STATE_LOVE`:
 *        0. Corazones con doble latido (lub-dub) desfasados entre izquierda y derecha.
 *        1. Ojos de ternura ("Puppy Eyes") grandes con corazones flotando arriba.
 *        2. Guiño enamorado asimétrico (un corazón latiendo + un ojo guiñando feliz).
 *        3. Mirada dulce derretida ("aww") con balanceo suave independiente.
 */

#pragma once
#include "eyes_anim_common.h"

static inline void org_play_love_variant(uint8_t variant, uint32_t *next_ms)
{
    switch (variant)
    {
    case 0: /* 1. CORAZONES CON DOBLE LATIDO (LUB-DUB) DESFASADOS */
    {
        lv_obj_set_hidden(org_eye_l, true);
        lv_obj_set_hidden(org_eye_r, true);
        lv_obj_set_hidden(org_heart_l, false);
        lv_obj_set_hidden(org_heart_r, false);

        lv_anim_t bl;
        lv_anim_init(&bl);
        lv_anim_set_var(&bl, org_heart_l);
        lv_anim_set_exec_cb(&bl, org_anim_scale_cb);
        lv_anim_set_values(&bl, 225, 305);
        lv_anim_set_duration(&bl, 150);
        lv_anim_set_playback_duration(&bl, 150);
        lv_anim_set_repeat_delay(&bl, 70);
        lv_anim_set_repeat_count(&bl, 2);
        lv_anim_start(&bl);

        /* Corazón derecho late 95 ms después para darle movimiento orgánico */
        lv_anim_t br = bl;
        lv_anim_set_var(&br, org_heart_r);
        lv_anim_set_delay(&br, 95);
        lv_anim_start(&br);

        *next_ms = TIME_LOVE_GESTURE_MS;
        break;
    }

    case 1: /* 2. OJOS DE TERNURA ("PUPPY EYES") + CORAZONES FLOTANDO ARRIBA */
    {
        /* Mostrar ojos blancos grandes mirando tiernamente hacia arriba */
        lv_obj_set_hidden(org_eye_l, false);
        lv_obj_set_hidden(org_eye_r, false);
        lv_obj_set_size(org_eye_l, ORG_EYE_W + 2, ORG_EYE_H + 3);
        lv_obj_set_size(org_eye_r, ORG_EYE_W + 2, ORG_EYE_H + 3);
        lv_obj_set_style_radius(org_eye_l, 12, 0);
        lv_obj_set_style_radius(org_eye_r, 12, 0);
        lv_obj_set_pos(org_cheek_l, -4, 21);
        lv_obj_set_pos(org_cheek_r, -4, 21);

        /* Pequeño vaivén dulce de los ojos */
        lv_anim_t sway;
        lv_anim_init(&sway);
        lv_anim_set_values(&sway, -2, 2);
        lv_anim_set_duration(&sway, 350);
        lv_anim_set_playback_duration(&sway, 350);
        lv_anim_set_repeat_count(&sway, 2);
        lv_anim_set_var(&sway, org_eye_l);
        lv_anim_set_exec_cb(&sway, org_anim_xl_cb);
        lv_anim_start(&sway);
        lv_anim_set_delay(&sway, 60);
        lv_anim_set_var(&sway, org_eye_r);
        lv_anim_set_exec_cb(&sway, org_anim_xr_cb);
        lv_anim_start(&sway);

        /* Corazones pequeños flotando en las esquinas superiores */
        lv_obj_set_hidden(org_heart_l, false);
        lv_obj_set_hidden(org_heart_r, false);
        lv_obj_set_style_transform_scale(org_heart_l, 145, 0);
        lv_obj_set_style_transform_scale(org_heart_r, 145, 0);
        lv_obj_align(org_heart_l, LV_ALIGN_CENTER, -ORG_EYE_OFFSET_X - 18, ORG_EYE_OFFSET_Y - 12);
        lv_obj_align(org_heart_r, LV_ALIGN_CENTER, ORG_EYE_OFFSET_X + 18, ORG_EYE_OFFSET_Y - 12);

        lv_anim_t fl;
        lv_anim_init(&fl);
        lv_anim_set_exec_cb(&fl, org_anim_y_cb);
        lv_anim_set_values(&fl, -10, -16);
        lv_anim_set_duration(&fl, 400);
        lv_anim_set_playback_duration(&fl, 400);
        lv_anim_set_var(&fl, org_heart_l);
        lv_anim_start(&fl);

        lv_anim_t fr = fl;
        lv_anim_set_delay(&fr, 180);
        lv_anim_set_var(&fr, org_heart_r);
        lv_anim_start(&fr);

        *next_ms = TIME_LOVE_GESTURE_MS + 350;
        break;
    }

    case 2: /* 3. GUIÑO ENAMORADO ASIMÉTRICO (Un corazón latiendo + un ojo guiñando feliz) */
    {
        bool left_heart = (esp_random() % 2 == 0);
        lv_obj_t *active_heart = left_heart ? org_heart_l : org_heart_r;
        lv_obj_t *hidden_heart = left_heart ? org_heart_r : org_heart_l;
        lv_obj_t *wink_eye     = left_heart ? org_eye_r   : org_eye_l;
        lv_obj_t *hidden_eye   = left_heart ? org_eye_l   : org_eye_r;
        lv_obj_t *wink_cheek   = left_heart ? org_cheek_r : org_cheek_l;

        lv_obj_set_hidden(hidden_eye, true);
        lv_obj_set_hidden(hidden_heart, true);
        lv_obj_set_hidden(active_heart, false);
        lv_obj_set_hidden(wink_eye, false);

        /* Corazón late con entusiasmo */
        lv_anim_t hb;
        lv_anim_init(&hb);
        lv_anim_set_var(&hb, active_heart);
        lv_anim_set_exec_cb(&hb, org_anim_scale_cb);
        lv_anim_set_values(&hb, 230, 310);
        lv_anim_set_duration(&hb, 190);
        lv_anim_set_playback_duration(&hb, 190);
        lv_anim_set_repeat_count(&hb, 2);
        lv_anim_start(&hb);

        /* El otro ojo hace un guiño arqueado tierno */
        lv_obj_set_style_radius(wink_eye, ORG_EYE_W / 2, 0);
        lv_obj_set_pos(wink_cheek, -4, 11);
        lv_anim_t wk;
        lv_anim_init(&wk);
        lv_anim_set_var(&wk, wink_eye);
        lv_anim_set_exec_cb(&wk, org_anim_h_cb);
        lv_anim_set_values(&wk, ORG_EYE_H, 7);
        lv_anim_set_duration(&wk, 160);
        lv_anim_set_playback_delay(&wk, 550);
        lv_anim_set_playback_duration(&wk, 160);
        lv_anim_start(&wk);

        *next_ms = TIME_LOVE_GESTURE_MS + 200;
        break;
    }

    default: /* 4. MIRADA DERRETIDA DE CARIÑO ("AWW" ESTILO AIBI) */
    {
        lv_obj_set_hidden(org_eye_l, false);
        lv_obj_set_hidden(org_eye_r, false);
        lv_obj_set_hidden(org_heart_l, true);
        lv_obj_set_hidden(org_heart_r, true);

        /* Ojos redondeados entrecerrados desde abajo en expresión de puro cariño */
        lv_obj_set_size(org_eye_l, ORG_EYE_W + 2, 24);
        lv_obj_set_size(org_eye_r, ORG_EYE_W + 2, 24);
        lv_obj_set_style_radius(org_eye_l, 12, 0);
        lv_obj_set_style_radius(org_eye_r, 12, 0);
        lv_obj_set_pos(org_cheek_l, -4, 13);
        lv_obj_set_pos(org_cheek_r, -4, 13);

        /* Balanceo lateral lento y acurrucado */
        lv_anim_t cuddle_x;
        lv_anim_init(&cuddle_x);
        lv_anim_set_values(&cuddle_x, -4, 4);
        lv_anim_set_duration(&cuddle_x, 380);
        lv_anim_set_playback_duration(&cuddle_x, 380);
        lv_anim_set_path_cb(&cuddle_x, lv_anim_path_ease_in_out);
        lv_anim_set_repeat_count(&cuddle_x, 2);
        lv_anim_set_var(&cuddle_x, org_eye_l);
        lv_anim_set_exec_cb(&cuddle_x, org_anim_xl_cb);
        lv_anim_start(&cuddle_x);

        lv_anim_set_delay(&cuddle_x, 70);
        lv_anim_set_var(&cuddle_x, org_eye_r);
        lv_anim_set_exec_cb(&cuddle_x, org_anim_xr_cb);
        lv_anim_start(&cuddle_x);

        /* Ligero descenso acurrucado */
        lv_anim_t dip;
        lv_anim_init(&dip);
        lv_anim_set_exec_cb(&dip, org_anim_y_cb);
        lv_anim_set_values(&dip, 0, 4);
        lv_anim_set_duration(&dip, 450);
        lv_anim_set_playback_delay(&dip, 300);
        lv_anim_set_playback_duration(&dip, 450);
        lv_anim_set_var(&dip, org_eye_l);
        lv_anim_start(&dip);
        lv_anim_set_var(&dip, org_eye_r);
        lv_anim_start(&dip);

        *next_ms = TIME_LOVE_GESTURE_MS + 300;
        break;
    }
    }
}
