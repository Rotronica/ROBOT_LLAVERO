/**
 * @file eyes_anim_curious.h
 * @brief 4 variaciones orgánicas e independientes estilo Emo/Eilik/Aibi para `EYES_STATE_CURIOUS`.
 *
 * RESTRICCIONES VISUALES:
 * - Ninguna variante invade la franja amarilla superior (`y = 0..15`), dejándola 100% libre
 *   para los diálogos de Ignacio (`eyes_ui_say`) y el indicador de radar ESP-NOW.
 * - El signo de interrogación `"?"` se muestra únicamente en el margen derecho de la zona
 *   azul (`x = 112, y = 22`), donde tiene espacio limpio sin deformar la silueta de los ojos.
 *
 * VARIACIONES:
 * - 0: Signo `"?"` rebotando en el margen derecho de la zona azul + mirada de reojo hacia él.
 * - 1: Expresión asimétrica de intriga ("ceja levantada": ojo derecho grande + párpado izq inclinado).
 * - 2: Inspección cercana ("zoom" y convergencia hacia el centro) analizando un objeto.
 * - 3: Escaneo investigador izquierda <-> derecha con desfase independiente entre ambos ojos.
 */

#pragma once
#include "eyes_anim_common.h"

/**
 * @brief Crea la etiqueta `"?"` la primera vez que Ignacio entra en `EYES_STATE_CURIOUS`,
 *        ubicándola siempre dentro del área azul derecha (`x = 112, y = 22`).
 */
static inline void org_curious_ensure_question(void)
{
    lv_obj_t *parent = lv_obj_get_parent(org_eye_l);
    if (!parent || org_question_label)
        return;

    org_question_label = lv_label_create(parent);
    lv_label_set_text(org_question_label, "?");
    lv_obj_set_style_text_color(org_question_label, lv_color_white(), 0);
    lv_obj_set_pos(org_question_label, 112, 22);
    lv_obj_set_hidden(org_question_label, true);
}

/**
 * @brief Ejecuta una de las 4 micro-animaciones del estado `EYES_STATE_CURIOUS`.
 * @param variant Índice de variación (`0..3`).
 * @param next_ms Puntero donde se escribe el tiempo de espera antes del siguiente gesto.
 */
static inline void org_play_curious_variant(uint8_t variant, uint32_t *next_ms)
{
    org_curious_ensure_question();

    /* Asegurar que el signo "?" quede oculto por defecto antes de iniciar cada variante */
    if (org_question_label)
        lv_obj_set_hidden(org_question_label, true);

    switch (variant)
    {
    case 0: /* 1. SIGNO "?" EN EL LADO DERECHO (ZONA AZUL) + MIRADA DE REOJO HACIA ÉL */
    {
        if (org_question_label)
        {
            lv_label_set_text(org_question_label, "?");
            lv_obj_set_hidden(org_question_label, false);
            lv_obj_set_pos(org_question_label, 112, 22);

            /* Rebote vertical suave del signo "?" sin salirse de la zona azul (`y >= 18`) */
            lv_anim_t qy;
            lv_anim_init(&qy);
            lv_anim_set_var(&qy, org_question_label);
            lv_anim_set_exec_cb(&qy, org_anim_raw_y_cb);
            lv_anim_set_values(&qy, 25, 18);
            lv_anim_set_duration(&qy, 320);
            lv_anim_set_playback_duration(&qy, 320);
            lv_anim_set_repeat_count(&qy, 3);
            lv_anim_start(&qy);
        }

        /* Ambos ojos miran hacia la derecha (hacia el signo "?") con ligero desfase */
        lv_anim_t lx;
        lv_anim_init(&lx);
        lv_anim_set_values(&lx, 0, 8);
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
        lv_anim_set_values(&ly, 0, -3);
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

    case 1: /* 2. CEJA LEVANTADA ASIMÉTRICA (100% EN ZONA AZUL, SIN INVADIR FRANJA AMARILLA) */
    {
        /* Ojo derecho se abre más grande (sorpresa/intriga) y el izquierdo se entrecierra un poco */
        lv_anim_t rh;
        lv_anim_init(&rh);
        lv_anim_set_var(&rh, org_eye_r);
        lv_anim_set_exec_cb(&rh, org_anim_h_cb);
        lv_anim_set_values(&rh, ORG_EYE_H, ORG_EYE_H + 5);
        lv_anim_set_duration(&rh, 260);
        lv_anim_set_playback_delay(&rh, 1100);
        lv_anim_set_playback_duration(&rh, 260);
        lv_anim_start(&rh);

        lv_anim_t lh = rh;
        lv_anim_set_var(&lh, org_eye_l);
        lv_anim_set_values(&lh, ORG_EYE_H, ORG_EYE_H - 6);
        lv_anim_start(&lh);

        /* Párpado izquierdo baja ligeramente inclinado imitando ceja fruncida de curiosidad */
        if (org_lid_l)
        {
            lv_obj_set_style_transform_rotation(org_lid_l, 120, 0);
            lv_anim_t lid;
            lv_anim_init(&lid);
            lv_anim_set_var(&lid, org_lid_l);
            lv_anim_set_exec_cb(&lid, org_anim_raw_y_cb);
            lv_anim_set_values(&lid, -ORG_LID_H - 4, -ORG_LID_H + 6);
            lv_anim_set_duration(&lid, 260);
            lv_anim_set_playback_delay(&lid, 1100);
            lv_anim_set_playback_duration(&lid, 260);
            lv_anim_start(&lid);
        }

        *next_ms = TIME_CURIOUS_GESTURE_MS;
        break;
    }

    case 2: /* 3. INSPECCIÓN DE CERCA ("ZOOM" ENFOCANDO UN OBJETO AL FRENTE) */
    {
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
