/**
 * @file eyes_anim_common.h
 * @brief Geometría compartida, callbacks de animación LVGL y helpers base para los
 *        8 módulos individuales de expresiones emocionales (`anims/eyes_anim_*.h`).
 */

#pragma once

#include "lvgl.h"
#include "eyes_ui.h"
#include "esp_random.h"

/* Dimensiones y desplazamientos compartidos con `eyes_ui.c` */
#define ORG_EYE_W 26        /**< Ancho base del ojo en píxeles */
#define ORG_EYE_H 32        /**< Alto base del ojo en píxeles */
#define ORG_EYE_OFFSET_X 24 /**< Separación horizontal desde el centro */
#define ORG_EYE_OFFSET_Y 8  /**< Desplazamiento vertical hacia la zona azul */
#define ORG_LID_W (ORG_EYE_W + 14)
#define ORG_LID_H 18

/* ============================================================================
 * CONFIGURACIÓN DE TIEMPOS POR VARIANTE (ms) - AJUSTA AQUÍ EL EQUILIBRIO NATURAL
 * ============================================================================ */

/* Estado NEUTRAL (cuánto tiempo mantiene cada gesto antes de cambiar al siguiente) */
#define TIME_NEUTRAL_V0_CLASSIC_MS  10000 /**< Variante 0: Clásica mirada lado a lado + parpadeo */
#define TIME_NEUTRAL_V1_ATTENTIVE_MS 2000 /**< Variante 1: Mirada atenta al frente con parpadeo */
#define TIME_NEUTRAL_V2_CURIOUS_MS  6000 /**< Variante 2: Mirada lateral + doble parpadeo */
#define TIME_NEUTRAL_V3_RELAXED_MS  6000 /**< Variante 3: Ojos entrecerrados relajados */



/* Estado HAPPY */
#define TIME_HAPPY_V0_BOUNCE_MS     1500 /**< Variante 0: Doble salto alegre */
#define TIME_HAPPY_V1_WINK_L_MS     1200 /**< Variante 1: Guiño izquierdo */
#define TIME_HAPPY_V2_WINK_R_MS     1200 /**< Variante 2: Guiño derecho */
#define TIME_HAPPY_V3_SWAY_MS       1500 /**< Variante 3: Sonrisa amplia con balanceo */

/* Estado SAD */
#define TIME_SAD_V0_SIGH_MS         2500 /**< Variante 0: Suspiro profundo */
#define TIME_SAD_V1_LOOK_DOWN_MS    2400 /**< Variante 1: Mirada cabizbaja lateral */
#define TIME_SAD_V2_POUT_MS         2000 /**< Variante 2: Puchero tembloroso */
#define TIME_SAD_V3_HEAVY_BLINK_MS  2200 /**< Variante 3: Parpadeo lento y pesado */

/* Otros estados (ANGRY, LOVE, DIZZY, SLEEP, CURIOUS) */
#define TIME_ANGRY_GESTURE_MS       1200 /**< Duración promedio de cada gesto de enfado */
#define TIME_LOVE_GESTURE_MS        1100 /**< Duración promedio de cada latido de corazón */
#define TIME_DIZZY_GESTURE_MS       1100 /**< Duración promedio de cada gesto de mareo */
#define TIME_SLEEP_GESTURE_MS       3000 /**< Duración promedio de cada ciclo de respiración dormido */
#define TIME_CURIOUS_GESTURE_MS     2000 /**< Duración promedio de cada gesto curioso */


/* Punteros de contexto visual enlazados mediante `eyes_organic_init()` */
static lv_obj_t *org_eye_l = NULL;
static lv_obj_t *org_eye_r = NULL;
static lv_obj_t *org_lid_l = NULL;
static lv_obj_t *org_lid_r = NULL;
static lv_obj_t *org_cheek_l = NULL;
static lv_obj_t *org_cheek_r = NULL;
static lv_obj_t *org_heart_l = NULL;
static lv_obj_t *org_heart_r = NULL;

static lv_obj_t *org_tear_l = NULL;
static lv_obj_t *org_tear_r = NULL;

static lv_obj_t *org_zzz_label = NULL;

static lv_obj_t *org_spiral_l = NULL;
static lv_obj_t *org_spiral_r = NULL;

static lv_obj_t *org_question_label = NULL;

static lv_obj_t *org_anger_vein = NULL;

static lv_timer_t *org_behavior_timer = NULL;            /**< Timer LVGL de disparo de variaciones */
static eyes_state_t org_active_state = EYES_STATE_NEUTRAL; /**< Emoción base actualmente en curso */
static uint8_t org_last_variant = 255;                   /**< Última variante ejecutada (evita repetición) */

/* Callbacks estándar LVGL para interpolación de propiedades */
static inline void org_anim_h_cb(void *var, int32_t v) { lv_obj_set_height((lv_obj_t *)var, v); }
static inline void org_anim_w_cb(void *var, int32_t v) { lv_obj_set_width((lv_obj_t *)var, v); }
static inline void org_anim_xl_cb(void *var, int32_t v) { lv_obj_set_x((lv_obj_t *)var, -ORG_EYE_OFFSET_X + v); }
static inline void org_anim_xr_cb(void *var, int32_t v) { lv_obj_set_x((lv_obj_t *)var, ORG_EYE_OFFSET_X + v); }
static inline void org_anim_y_cb(void *var, int32_t v) { lv_obj_set_y((lv_obj_t *)var, ORG_EYE_OFFSET_Y + v); }
static inline void org_anim_raw_y_cb(void *var, int32_t v) { lv_obj_set_y((lv_obj_t *)var, v); }
static inline void org_anim_scale_cb(void *var, int32_t v) { lv_obj_set_style_transform_scale((lv_obj_t *)var, v, 0); }
static inline void org_anim_rot_cb(void *var, int32_t v) { lv_obj_set_style_transform_rotation((lv_obj_t *)var, v, 0); }
/**
 * @brief Selecciona un índice pseudoaleatorio (0..3) distinto al inmediatamente anterior.
 * @return Índice de variación (`0`, `1`, `2` o `3`).
 */
static inline uint8_t org_pick_variant(void)
{
    uint8_t v = (uint8_t)(esp_random() % 4);
    if (v == org_last_variant)
        v = (v + 1) % 4;
    org_last_variant = v;
    return v;
}

/**
 * @brief Cancela animaciones en curso y restablece los widgets a su geometría base
 *        antes de iniciar la siguiente variación aleatoria.
 */
static inline void org_restore_pose(void)
{
    lv_anim_del(org_eye_l, NULL);
    lv_anim_del(org_eye_r, NULL);
    lv_anim_del(org_lid_l, NULL);
    lv_anim_del(org_lid_r, NULL);
    lv_anim_del(org_cheek_l, NULL);
    lv_anim_del(org_cheek_r, NULL);
    lv_anim_del(org_heart_l, NULL);
    lv_anim_del(org_heart_r, NULL);
    if (org_tear_l) { lv_anim_del(org_tear_l, NULL); lv_obj_set_hidden(org_tear_l, true); }
    if (org_tear_r) { lv_anim_del(org_tear_r, NULL); lv_obj_set_hidden(org_tear_r, true); }
    if (org_zzz_label) { lv_anim_del(org_zzz_label, NULL); lv_obj_set_hidden(org_zzz_label, true); }
    if (org_spiral_l) { lv_anim_del(org_spiral_l, NULL); lv_obj_set_hidden(org_spiral_l, true); }
    if (org_spiral_r) { lv_anim_del(org_spiral_r, NULL); lv_obj_set_hidden(org_spiral_r, true); }
    if (org_question_label) { lv_anim_del(org_question_label, NULL); lv_obj_set_hidden(org_question_label, true); }
    if (org_anger_vein) { lv_anim_del(org_anger_vein, NULL); lv_obj_set_hidden(org_anger_vein, true); }
    
    int center_lid_x = -(ORG_LID_W - ORG_EYE_W) / 2;

    if (org_active_state == EYES_STATE_LOVE)
    {
        lv_obj_set_hidden(org_eye_l, true);
        lv_obj_set_hidden(org_eye_r, true);
        lv_obj_set_hidden(org_heart_l, false);
        lv_obj_set_hidden(org_heart_r, false);
        lv_obj_set_style_transform_scale(org_heart_l, 256, 0);
        lv_obj_set_style_transform_scale(org_heart_r, 256, 0);
        lv_obj_align(org_heart_l, LV_ALIGN_CENTER, -ORG_EYE_OFFSET_X, ORG_EYE_OFFSET_Y);
        lv_obj_align(org_heart_r, LV_ALIGN_CENTER, ORG_EYE_OFFSET_X, ORG_EYE_OFFSET_Y);
        return;
    }

    lv_obj_set_hidden(org_eye_l, false);
    lv_obj_set_hidden(org_eye_r, false);
    lv_obj_set_hidden(org_heart_l, true);
    lv_obj_set_hidden(org_heart_r, true);

    lv_obj_set_size(org_eye_l, ORG_EYE_W, ORG_EYE_H);
    lv_obj_set_size(org_eye_r, ORG_EYE_W, ORG_EYE_H);
    lv_obj_set_style_radius(org_eye_l, 8, 0);
    lv_obj_set_style_radius(org_eye_r, 8, 0);
    lv_obj_align(org_eye_l, LV_ALIGN_CENTER, -ORG_EYE_OFFSET_X, ORG_EYE_OFFSET_Y);
    lv_obj_align(org_eye_r, LV_ALIGN_CENTER, ORG_EYE_OFFSET_X, ORG_EYE_OFFSET_Y);

    lv_obj_set_style_transform_rotation(org_lid_l, 0, 0);
    lv_obj_set_style_transform_rotation(org_lid_r, 0, 0);
    lv_obj_set_pos(org_lid_l, center_lid_x, -ORG_LID_H - 4);
    lv_obj_set_pos(org_lid_r, center_lid_x, -ORG_LID_H - 4);
    lv_obj_set_pos(org_cheek_l, -4, ORG_EYE_H + 4);
    lv_obj_set_pos(org_cheek_r, -4, ORG_EYE_H + 4);
}
