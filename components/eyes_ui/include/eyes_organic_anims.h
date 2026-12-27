/**
 * @file eyes_organic_anims.h
 * @brief Orquestador del motor de micro-gestos orgánicos de Ignacio.
 *
 * ARQUITECTURA:
 * Conecta los 8 módulos independientes ubicados en `anims/eyes_anim_*.h` y gestiona un
 * temporizador LVGL (`org_behavior_timer`) con intervalo dinámico (`900 ms` a `3100 ms`)
 * que selecciona al azar una de las 4 variaciones disponibles para cada emoción sin repetir
 * dos veces seguidas el mismo gesto.
 */

#pragma once

#include "anims/eyes_anim_common.h"
#include "anims/eyes_anim_neutral.h"
#include "anims/eyes_anim_happy.h"
#include "anims/eyes_anim_sad.h"
#include "anims/eyes_anim_angry.h"
#include "anims/eyes_anim_love.h"
#include "anims/eyes_anim_dizzy.h"
#include "anims/eyes_anim_sleep.h"
#include "anims/eyes_anim_curious.h"

/**
 * @brief Restaura la pose base, elige un micro-gesto aleatorio (0..3) para el estado activo
 *        y reprograma el periodo del temporizador hasta la siguiente variación.
 */
static inline void org_dispatch_next_gesture(void)
{
    org_restore_pose();
    uint8_t v = org_pick_variant();
    uint32_t next_ms = 1800;

    switch (org_active_state)
    {
    case EYES_STATE_NEUTRAL: org_play_neutral_variant(v, &next_ms); break;
    case EYES_STATE_HAPPY:   org_play_happy_variant(v, &next_ms);   break;
    case EYES_STATE_SAD:     org_play_sad_variant(v, &next_ms);     break;
    case EYES_STATE_ANGRY:   org_play_angry_variant(v, &next_ms);   break;
    case EYES_STATE_LOVE:    org_play_love_variant(v, &next_ms);    break;
    case EYES_STATE_DIZZY:   org_play_dizzy_variant(v, &next_ms);   break;
    case EYES_STATE_SLEEP:   org_play_sleep_variant(v, &next_ms);   break;
    case EYES_STATE_CURIOUS: org_play_curious_variant(v, &next_ms); break;
    default: break;
    }

    if (org_behavior_timer)
        lv_timer_set_period(org_behavior_timer, next_ms);
}

/**
 * @brief Callback del temporizador LVGL que dispara el siguiente micro-gesto aleatorio.
 */
static inline void org_behavior_timer_cb(lv_timer_t *t)
{
    (void)t;
    org_dispatch_next_gesture();
}

/**
 * @brief Vincula los objetos LVGL creados en `eyes_ui.c` con el motor de gestos orgánicos.
 * @param el Ojo izquierdo.
 * @param er Ojo derecho.
 * @param ll Párpado superior izquierdo.
 * @param lr Párpado superior derecho.
 * @param cl Mejilla inferior izquierda.
 * @param cr Mejilla inferior derecha.
 * @param hl Corazón izquierdo.
 * @param hr Corazón derecho.
 */
static inline void eyes_organic_init(lv_obj_t *el, lv_obj_t *er, lv_obj_t *ll, lv_obj_t *lr,
                                     lv_obj_t *cl, lv_obj_t *cr, lv_obj_t *hl, lv_obj_t *hr)
{
    org_eye_l = el; org_eye_r = er; org_lid_l = ll; org_lid_r = lr;
    org_cheek_l = cl; org_cheek_r = cr; org_heart_l = hl; org_heart_r = hr;

    if (!org_behavior_timer)
    {
        org_behavior_timer = lv_timer_create(org_behavior_timer_cb, 1500, NULL);
        lv_timer_pause(org_behavior_timer);
    }
}

/**
 * @brief Inicia la ejecución de micro-gestos aleatorios para una emoción base.
 * @param state Estado emocional a animar (`NEUTRAL`, `HAPPY`, `SAD`, `ANGRY`, `LOVE`, `DIZZY`, `SLEEP` o `CURIOUS`).
 */
static inline void eyes_organic_start(eyes_state_t state)
{
    org_active_state = state;
    org_last_variant = 255;
    org_dispatch_next_gesture();
    if (org_behavior_timer)
    {
        lv_timer_reset(org_behavior_timer);
        lv_timer_resume(org_behavior_timer);
    }
}

/**
 * @brief Pausa el temporizador de gestos orgánicos (usado al cambiar a estados de Encuentro/Banda).
 */
static inline void eyes_organic_stop(void)
{
    if (org_behavior_timer)
        lv_timer_pause(org_behavior_timer);
}
