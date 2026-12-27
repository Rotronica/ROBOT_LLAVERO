/**
 * @file eyes_anim_dizzy.h
 * @brief 4 variaciones orgánicas e independientes estilo Emo/Eilik/Aibi para `EYES_STATE_DIZZY`:
 *        0. Espirales giratorias opuestas (😵‍💫) con ligero vaivén.
 *        1. Pulsación asimétrica de tamaño + desfase vertical alternado.
 *        2. Órbita circular independiente (vértigo en X e Y desfasados).
 *        3. Ojos bizcos tambaleándose con parpadeo aturdido.
 */

#pragma once
#include "eyes_anim_common.h"

/** @brief Helper que construye una espiral de 3 arcos concéntricos dentro de un contenedor 26x26. */
static inline lv_obj_t *org_dizzy_build_spiral_obj(lv_obj_t *parent, int offset_x)
{
    lv_obj_t *cont = lv_obj_create(parent);
    lv_obj_set_size(cont, 26, 26);
    lv_obj_set_style_bg_opa(cont, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(cont, 0, 0);
    lv_obj_set_style_pad_all(cont, 0, 0);
    lv_obj_set_scrollable(cont, false);
    lv_obj_set_style_transform_pivot_x(cont, 13, 0);
    lv_obj_set_style_transform_pivot_y(cont, 13, 0);
    lv_obj_align(cont, LV_ALIGN_CENTER, offset_x, ORG_EYE_OFFSET_Y);

    const int sizes[3] = {24, 15, 7};
    const uint16_t start_ang[3] = {0, 120, 240};
    for (int i = 0; i < 3; i++)
    {
        lv_obj_t *arc = lv_arc_create(cont);
        lv_obj_set_size(arc, sizes[i], sizes[i]);
        lv_arc_set_bg_angles(arc, start_ang[i], start_ang[i] + 270);
        lv_arc_set_angles(arc, start_ang[i], start_ang[i] + 270);
        lv_obj_remove_style(arc, NULL, LV_PART_KNOB);
        lv_obj_set_style_arc_width(arc, 2, LV_PART_INDICATOR);
        lv_obj_set_style_arc_color(arc, lv_color_white(), LV_PART_INDICATOR);
        lv_obj_set_style_arc_opa(arc, LV_OPA_TRANSP, LV_PART_MAIN);
        lv_obj_align(arc, LV_ALIGN_CENTER, 0, 0);
    }

    lv_obj_set_hidden(cont, true);
    return cont;
}

/** @brief Crea ambos ojos en espiral la primera vez que Ignacio entra en `DIZZY`. */
static inline void org_dizzy_ensure_spirals(void)
{
    lv_obj_t *parent = lv_obj_get_parent(org_eye_l);
    if (!parent)
        return;

    if (!org_spiral_l)
        org_spiral_l = org_dizzy_build_spiral_obj(parent, -ORG_EYE_OFFSET_X);
    if (!org_spiral_r)
        org_spiral_r = org_dizzy_build_spiral_obj(parent, ORG_EYE_OFFSET_X);
}

static inline void org_play_dizzy_variant(uint8_t variant, uint32_t *next_ms)
{
    lv_obj_set_style_radius(org_eye_l, ORG_EYE_W / 2, 0);
    lv_obj_set_style_radius(org_eye_r, ORG_EYE_W / 2, 0);

    switch (variant)
    {
    case 0: /* 1. ESPIRALES GIRATORIAS OPUESTAS (😵‍💫) */
    {
        org_dizzy_ensure_spirals();
        if (org_spiral_l && org_spiral_r)
        {
            lv_obj_set_hidden(org_eye_l, true);
            lv_obj_set_hidden(org_eye_r, true);
            lv_obj_set_hidden(org_spiral_l, false);
            lv_obj_set_hidden(org_spiral_r, false);

            /* Espiral izquierda gira en sentido horario (0 -> 360°) */
            lv_anim_t rot_l;
            lv_anim_init(&rot_l);
            lv_anim_set_var(&rot_l, org_spiral_l);
            lv_anim_set_exec_cb(&rot_l, org_anim_rot_cb);
            lv_anim_set_values(&rot_l, 0, 3600);
            lv_anim_set_duration(&rot_l, 900);
            lv_anim_set_repeat_count(&rot_l, 2);
            lv_anim_start(&rot_l);

            /* Espiral derecha gira en sentido antihorario (360° -> 0) */
            lv_anim_t rot_r = rot_l;
            lv_anim_set_var(&rot_r, org_spiral_r);
            lv_anim_set_values(&rot_r, 3600, 0);
            lv_anim_start(&rot_r);

            /* Ligero tambaleo vertical desfasado */
            lv_anim_t bob;
            lv_anim_init(&bob);
            lv_anim_set_exec_cb(&bob, org_anim_y_cb);
            lv_anim_set_values(&bob, -2, 3);
            lv_anim_set_duration(&bob, 220);
            lv_anim_set_playback_duration(&bob, 220);
            lv_anim_set_repeat_count(&bob, 3);
            lv_anim_set_var(&bob, org_spiral_l);
            lv_anim_start(&bob);
            lv_anim_set_delay(&bob, 110);
            lv_anim_set_var(&bob, org_spiral_r);
            lv_anim_start(&bob);
        }
        *next_ms = TIME_DIZZY_GESTURE_MS + 650;
        break;
    }

    case 1: /* 2. PULSACIÓN ASIMÉTRICA DE TAMAÑO + DESFASE VERTICAL */
    {
        lv_anim_t pl;
        lv_anim_init(&pl);
        lv_anim_set_var(&pl, org_eye_l);
        lv_anim_set_exec_cb(&pl, org_anim_h_cb);
        lv_anim_set_values(&pl, 10, 32);
        lv_anim_set_duration(&pl, 240);
        lv_anim_set_playback_duration(&pl, 240);
        lv_anim_set_repeat_count(&pl, 2);
        lv_anim_start(&pl);

        lv_anim_t pr = pl;
        lv_anim_set_var(&pr, org_eye_r);
        lv_anim_set_values(&pr, 32, 10);
        lv_anim_start(&pr);

        /* Mientras uno crece, baja; mientras el otro se encoge, sube */
        lv_anim_t yl;
        lv_anim_init(&yl);
        lv_anim_set_var(&yl, org_eye_l);
        lv_anim_set_exec_cb(&yl, org_anim_y_cb);
        lv_anim_set_values(&yl, -4, 4);
        lv_anim_set_duration(&yl, 240);
        lv_anim_set_playback_duration(&yl, 240);
        lv_anim_set_repeat_count(&yl, 2);
        lv_anim_start(&yl);

        lv_anim_t yr = yl;
        lv_anim_set_var(&yr, org_eye_r);
        lv_anim_set_values(&yr, 4, -4);
        lv_anim_start(&yr);

        *next_ms = TIME_DIZZY_GESTURE_MS;
        break;
    }

    case 2: /* 3. ÓRBITA CIRCULAR INDEPENDIENTE (VÉRTIGO EN X + Y) */
    {
        lv_obj_set_size(org_eye_l, 22, 22);
        lv_obj_set_size(org_eye_r, 22, 22);

        lv_anim_t ox_l;
        lv_anim_init(&ox_l);
        lv_anim_set_var(&ox_l, org_eye_l);
        lv_anim_set_exec_cb(&ox_l, org_anim_xl_cb);
        lv_anim_set_values(&ox_l, -5, 5);
        lv_anim_set_duration(&ox_l, 220);
        lv_anim_set_playback_duration(&ox_l, 220);
        lv_anim_set_path_cb(&ox_l, lv_anim_path_ease_in_out);
        lv_anim_set_repeat_count(&ox_l, 3);
        lv_anim_start(&ox_l);

        lv_anim_t oy_l = ox_l;
        lv_anim_set_exec_cb(&oy_l, org_anim_y_cb);
        lv_anim_set_values(&oy_l, -4, 4);
        lv_anim_set_delay(&oy_l, 110); /* Desfase 90° para trayectoria circular */
        lv_anim_start(&oy_l);

        lv_anim_t ox_r = ox_l;
        lv_anim_set_var(&ox_r, org_eye_r);
        lv_anim_set_exec_cb(&ox_r, org_anim_xr_cb);
        lv_anim_set_values(&ox_r, 5, -5);
        lv_anim_start(&ox_r);

        lv_anim_t oy_r = oy_l;
        lv_anim_set_var(&oy_r, org_eye_r);
        lv_anim_set_values(&oy_r, 4, -4);
        lv_anim_start(&oy_r);

        *next_ms = TIME_DIZZY_GESTURE_MS + 250;
        break;
    }

    default: /* 4. OJOS BIZCOS TAMBALEÁNDOSE CON PARPADEO ATURDIDO */
    {
        lv_obj_set_size(org_eye_l, 18, 18);
        lv_obj_set_size(org_eye_r, 18, 18);

        lv_anim_t bl;
        lv_anim_init(&bl);
        lv_anim_set_var(&bl, org_eye_l);
        lv_anim_set_exec_cb(&bl, org_anim_xl_cb);
        lv_anim_set_values(&bl, 4, 8);
        lv_anim_set_duration(&bl, 260);
        lv_anim_set_playback_duration(&bl, 260);
        lv_anim_set_repeat_count(&bl, 2);
        lv_anim_start(&bl);

        lv_anim_t br = bl;
        lv_anim_set_var(&br, org_eye_r);
        lv_anim_set_exec_cb(&br, org_anim_xr_cb);
        lv_anim_set_values(&br, -4, -8);
        lv_anim_start(&br);

        *next_ms = TIME_DIZZY_GESTURE_MS;
        break;
    }
    }
}
