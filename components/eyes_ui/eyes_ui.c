/**
 * @file eyes_ui.c
 * @brief Gestor principal de la pantalla OLED de ojos de Ignacio (128x64 bicolor).
 *
 * DISTRIBUCIÓN DE ZONAS EN PANTALLA:
 * - Franja amarilla superior (`y = 0..15`): Aloja el indicador animado de radar ESP-NOW
 *   (`radar_badge`, esquina superior derecha) y los cuernos de Diablito en `EYES_STATE_PARTY`.
 * - Área azul inferior (`y = 16..63`): Aloja los ojos blancos recortados (`eye_l`, `eye_r`),
 *   párpados (`lid_l`, `lid_r`), mejillas (`cheek_l`, `cheek_r`), corazones (`heart_l`, `heart_r`)
 *   y los fuegos artificiales de Carnaval.
 */

#include "eyes_ui.h"
#include "eyes_organic_anims.h"
#include "eyes_encounter_anims.h"
#include "display.h"
#include "esp_log.h"
#include "robot_network.h"
#include "robot_settings_nvs.h"

#include <string.h>

static const char *TAG = "EYES_UI";

/* ============================================================================
 * GEOMETRÍA BASE DE PANTALLA (Centrada en zona azul: y = 16..63)
 * ============================================================================ */
#define EYE_W 26        /**< Ancho base de cada ojo en píxeles */
#define EYE_H 32        /**< Alto base de cada ojo en píxeles */
#define EYE_RADIUS 8    /**< Radio de redondeo de esquinas de los ojos */
#define EYE_OFFSET_X 24 /**< Separación horizontal desde el centro de pantalla */
#define EYE_OFFSET_Y 8  /**< Desplazamiento vertical hacia abajo para centrar en zona azul */

#define LID_W (EYE_W + 14) /**< Ancho extra del párpado superior para permitir rotación sin huecos */
#define LID_H 18           /**< Alto del párpado superior recortado */

/* Objetos gráficos principales */
static lv_obj_t *scr_eyes = NULL;    /**< Pantalla raíz LVGL de ojos */
static lv_obj_t *eye_l = NULL;       /**< Contenedor blanco del ojo izquierdo */
static lv_obj_t *eye_r = NULL;       /**< Contenedor blanco del ojo derecho */
static lv_obj_t *lid_l = NULL;       /**< Párpado superior negro del ojo izquierdo */
static lv_obj_t *lid_r = NULL;       /**< Párpado superior negro del ojo derecho */
static lv_obj_t *cheek_l = NULL;     /**< Mejilla inferior negra para formar sonrisas arqueadas */
static lv_obj_t *cheek_r = NULL;     /**< Mejilla inferior negra del ojo derecho */
static lv_obj_t *heart_l = NULL;     /**< Figura compuesta de corazón izquierdo (`EYES_STATE_LOVE`) */
static lv_obj_t *heart_r = NULL;     /**< Figura compuesta de corazón derecho (`EYES_STATE_LOVE`) */
static lv_obj_t *party_layer = NULL; /**< Capa festiva (cuernos en zona amarilla + pirotecnia en azul) */

/* Indicador de radar en la franja amarilla superior */
static lv_obj_t *radar_badge = NULL;        /**< Contenedor del ícono de antena (`18x14 px`) */
static lv_obj_t *radar_arc1 = NULL;         /**< Primera onda concéntrica interna */
static lv_obj_t *radar_arc2 = NULL;         /**< Segunda onda concéntrica externa */
static lv_timer_t *radar_badge_timer = NULL; /**< Temporizador LVGL de animación de escaneo (450 ms) */
static lv_obj_t *lbl_speech   = NULL; /**< Globo de texto de Ignacio en la franja amarilla */
static lv_timer_t *speech_timer = NULL; /**< Temporizador de auto-ocultado del diálogo */
static lv_obj_t *bot_icon     = NULL; /**< Mini ícono de robot (11x11 px) que marca el inicio del diálogo */

static uint8_t radar_anim_step = 0;         /**< Paso actual de expansión de ondas (0..2) */

static eyes_state_t current_state = EYES_STATE_NEUTRAL; /**< Estado emocional activo */

/* ============================================================================
 * REINICIO DE GEOMETRÍA Y DISPATCHER DE ESTADOS
 * ============================================================================ */

/**
 * @brief Detiene animaciones activas y restaura todos los widgets a su pose base neutra.
 * @note Se ejecuta siempre antes de iniciar cualquier nuevo estado emocional.
 */
static void reset_eyes_geometry(void)
{
    eyes_organic_stop();

    lv_anim_del(eye_l, NULL);
    lv_anim_del(eye_r, NULL);
    lv_anim_del(lid_l, NULL);
    lv_anim_del(lid_r, NULL);
    lv_anim_del(cheek_l, NULL);
    lv_anim_del(cheek_r, NULL);
    lv_anim_del(heart_l, NULL);
    lv_anim_del(heart_r, NULL);
    lv_anim_del(party_layer, NULL);

    lv_obj_set_hidden(eye_l, false);
    lv_obj_set_hidden(eye_r, false);
    lv_obj_set_hidden(heart_l, true);
    lv_obj_set_hidden(heart_r, true);
    lv_obj_set_hidden(party_layer, true);

    lv_obj_set_size(eye_l, EYE_W, EYE_H);
    lv_obj_set_size(eye_r, EYE_W, EYE_H);
    lv_obj_set_style_radius(eye_l, EYE_RADIUS, 0);
    lv_obj_set_style_radius(eye_r, EYE_RADIUS, 0);
    lv_obj_align(eye_l, LV_ALIGN_CENTER, -EYE_OFFSET_X, EYE_OFFSET_Y);
    lv_obj_align(eye_r, LV_ALIGN_CENTER, EYE_OFFSET_X, EYE_OFFSET_Y);

    /* Oculta párpados superiores fuera del recorte visible */
    lv_obj_set_style_transform_rotation(lid_l, 0, 0);
    lv_obj_set_style_transform_rotation(lid_r, 0, 0);
    lv_obj_set_pos(lid_l, -(LID_W - EYE_W) / 2, -LID_H - 4);
    lv_obj_set_pos(lid_r, -(LID_W - EYE_W) / 2, -LID_H - 4);

    /* Oculta mejillas inferiores fuera del recorte visible */
    lv_obj_set_pos(cheek_l, -4, EYE_H + 4);
    lv_obj_set_pos(cheek_r, -4, EYE_H + 4);

    eyes_encounter_stop();
}

/**
 * @brief Enruta el estado solicitado hacia el motor orgánico o hacia las animaciones de encuentro.
 * @param state Estado emocional o de proximidad a activar.
 */
static void start_state_anims(eyes_state_t state)
{
    reset_eyes_geometry();

    switch (state)
    {
    /* Estados emocionales base (4 variaciones aleatorias cada uno en `anims/`) */
    case EYES_STATE_NEUTRAL:
    case EYES_STATE_HAPPY:
    case EYES_STATE_SAD:
    case EYES_STATE_ANGRY:
    case EYES_STATE_LOVE:
    case EYES_STATE_DIZZY:
    case EYES_STATE_SLEEP:
    case EYES_STATE_CURIOUS:
        eyes_organic_start(state);
        break;

    /* Estados de proximidad y banda de Carnaval (`eyes_encounter_anims.h`) */
    case EYES_STATE_RADAR:
        eyes_anim_start_radar(eye_l, eye_r);
        break;
    case EYES_STATE_ALERT:
        eyes_anim_start_alert(eye_l, eye_r);
        break;
    case EYES_STATE_EXCITED:
        eyes_anim_start_excited(eye_l, eye_r, cheek_l, cheek_r);
        break;
    case EYES_STATE_PARTY:
        eyes_anim_start_party(eye_l, eye_r, party_layer);
        break;
    default:
        break;
    }
}

static void speech_timeout_cb(lv_timer_t *t)
{
    (void)t;
    if (lbl_speech)
        lv_obj_set_hidden(lbl_speech, true);
    if (bot_icon)
        lv_obj_set_hidden(bot_icon, true);
    if (speech_timer)
        lv_timer_pause(speech_timer);
}
/* ============================================================================
 * CONSTRUCCIÓN DE WIDGETS BASE
 * ============================================================================ */

/**
 * @brief Crea un ojo blanco con recorte interno (`clip_corner`) y sus párpados superior e inferior.
 * @param offset_x Desplazamiento horizontal respecto al centro (`-EYE_OFFSET_X` o `+EYE_OFFSET_X`).
 * @param out_lid Puntero de salida donde se almacena el párpado superior creado.
 * @param out_cheek Puntero de salida donde se almacena la mejilla inferior creada.
 * @return Puntero al objeto raíz del ojo.
 */
static lv_obj_t *create_single_eye(int offset_x, lv_obj_t **out_lid, lv_obj_t **out_cheek)
{
    lv_obj_t *eye = lv_obj_create(scr_eyes);
    lv_obj_set_size(eye, EYE_W, EYE_H);
    lv_obj_set_style_radius(eye, EYE_RADIUS, 0);
    lv_obj_set_style_bg_color(eye, lv_color_white(), 0);
    lv_obj_set_style_bg_opa(eye, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(eye, 0, 0);
    lv_obj_set_style_pad_all(eye, 0, 0);
    lv_obj_set_scrollable(eye, false);
    lv_obj_set_overflow_visible(eye, false);
    lv_obj_set_style_clip_corner(eye, true, 0);
    lv_obj_align(eye, LV_ALIGN_CENTER, offset_x, EYE_OFFSET_Y);

    lv_obj_t *lid = lv_obj_create(eye);
    lv_obj_set_size(lid, LID_W, LID_H);
    lv_obj_set_style_bg_color(lid, lv_color_black(), 0);
    lv_obj_set_style_bg_opa(lid, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(lid, 0, 0);
    lv_obj_set_style_radius(lid, 0, 0);
    lv_obj_set_scrollable(lid, false);
    lv_obj_set_style_transform_pivot_x(lid, LID_W / 2, 0);
    lv_obj_set_style_transform_pivot_y(lid, LID_H / 2, 0);

    lv_obj_t *cheek = lv_obj_create(eye);
    lv_obj_set_size(cheek, EYE_W + 8, EYE_H);
    lv_obj_set_style_bg_color(cheek, lv_color_black(), 0);
    lv_obj_set_style_bg_opa(cheek, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(cheek, 0, 0);
    lv_obj_set_style_radius(cheek, (EYE_W + 8) / 2, 0);
    lv_obj_set_scrollable(cheek, false);

    *out_lid = lid;
    *out_cheek = cheek;
    return eye;
}

/**
 * @brief Construye un ojo en forma de corazón mediante dos lóbulos circulares y un rombo rotado 45°.
 * @param offset_x Desplazamiento horizontal respecto al centro.
 * @return Contenedor raíz del corazón (oculto por defecto).
 */
static lv_obj_t *create_heart_eye(int offset_x)
{
    lv_obj_t *cont = lv_obj_create(scr_eyes);
    lv_obj_set_size(cont, 28, 26);
    lv_obj_set_style_bg_opa(cont, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(cont, 0, 0);
    lv_obj_set_style_pad_all(cont, 0, 0);
    lv_obj_set_scrollable(cont, false);
    lv_obj_set_style_transform_pivot_x(cont, 14, 0);
    lv_obj_set_style_transform_pivot_y(cont, 13, 0);
    lv_obj_align(cont, LV_ALIGN_CENTER, offset_x, EYE_OFFSET_Y);

    lv_obj_t *lobe_l = lv_obj_create(cont);
    lv_obj_set_size(lobe_l, 15, 15);
    lv_obj_set_style_radius(lobe_l, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_color(lobe_l, lv_color_white(), 0);
    lv_obj_set_style_bg_opa(lobe_l, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(lobe_l, 0, 0);
    lv_obj_set_pos(lobe_l, 1, 1);

    lv_obj_t *lobe_r = lv_obj_create(cont);
    lv_obj_set_size(lobe_r, 15, 15);
    lv_obj_set_style_radius(lobe_r, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_color(lobe_r, lv_color_white(), 0);
    lv_obj_set_style_bg_opa(lobe_r, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(lobe_r, 0, 0);
    lv_obj_set_pos(lobe_r, 12, 1);

    lv_obj_t *tip = lv_obj_create(cont);
    lv_obj_set_size(tip, 15, 15);
    lv_obj_set_style_radius(tip, 1, 0);
    lv_obj_set_style_bg_color(tip, lv_color_white(), 0);
    lv_obj_set_style_bg_opa(tip, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(tip, 0, 0);
    lv_obj_set_style_transform_pivot_x(tip, 7, 0);
    lv_obj_set_style_transform_pivot_y(tip, 7, 0);
    lv_obj_set_style_transform_rotation(tip, 450, 0);
    lv_obj_set_pos(tip, 6, 6);

    lv_obj_set_hidden(cont, true);
    return cont;
}

/**
 * @brief Callback periódico (450 ms) que actualiza el ícono de antena en la franja amarilla:
 *        - Oculto si el Modo Encuentro está desactivado.
 *        - Ondas expansivas animadas mientras escanea en solitario (`RSSI < -86 dBm`).
 *        - Ondas fijas encendidas cuando detecta al menos un compañero cercano.
 */
static void radar_badge_timer_cb(lv_timer_t *t)
{
    (void)t;
    if (!radar_badge)
        return;

    if (!robot_settings_nvs_get(SETTINGS_KEY_ENCOUNTER) || !robot_network_is_enabled())
    {
        lv_obj_set_hidden(radar_badge, true);
        radar_anim_step = 0;
        return;
    }

    lv_obj_set_hidden(radar_badge, false);

    if (robot_network_get_best_rssi() >= -86)
    {
        lv_obj_set_hidden(radar_arc1, false);
        lv_obj_set_hidden(radar_arc2, false);
        return;
    }

    radar_anim_step = (radar_anim_step + 1) % 3;
    lv_obj_set_hidden(radar_arc1, radar_anim_step < 1);
    lv_obj_set_hidden(radar_arc2, radar_anim_step < 2);
}

/* ============================================================================
 * API PÚBLICA
 * ============================================================================ */

void eyes_ui_create(void)
{
    if (!display_lock())
        return;

    scr_eyes = lv_obj_create(NULL);
    lv_obj_set_style_bg_color(scr_eyes, lv_color_black(), 0);
    lv_obj_set_style_bg_opa(scr_eyes, LV_OPA_COVER, 0);

    eye_l = create_single_eye(-EYE_OFFSET_X, &lid_l, &cheek_l);
    eye_r = create_single_eye(EYE_OFFSET_X, &lid_r, &cheek_r);
    heart_l = create_heart_eye(-EYE_OFFSET_X);
    heart_r = create_heart_eye(EYE_OFFSET_X);
    party_layer = eyes_create_party_shades(scr_eyes);

    eyes_organic_init(eye_l, eye_r, lid_l, lid_r, cheek_l, cheek_r, heart_l, heart_r);

    radar_badge = eyes_create_radar_badge(scr_eyes, &radar_arc1, &radar_arc2);
    radar_badge_timer = lv_timer_create(radar_badge_timer_cb, 450, NULL);

        /* ========================================================================
     * MINI ÍCONO DE ROBOT NÍTIDO (11x11 px) + CONTENEDOR DE SCROLL HORIZONTAL
     * ======================================================================== */
    bot_icon = lv_obj_create(scr_eyes);
    lv_obj_set_size(bot_icon, 11, 11);
    lv_obj_set_pos(bot_icon, 1, 2);
    lv_obj_set_style_bg_opa(bot_icon, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(bot_icon, 0, 0);
    lv_obj_set_style_pad_all(bot_icon, 0, 0);
    lv_obj_set_scrollable(bot_icon, false);
    lv_obj_set_hidden(bot_icon, true);

    /* Antena central fina (1x2 px) */
    lv_obj_t *ant = lv_obj_create(bot_icon);
    lv_obj_set_size(ant, 1, 2);
    lv_obj_set_pos(ant, 5, 0);
    lv_obj_set_style_bg_color(ant, lv_color_white(), 0);
    lv_obj_set_style_bg_opa(ant, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(ant, 0, 0);
    lv_obj_set_style_pad_all(ant, 0, 0);

    /* Cabeza / visor rectangular (11x8 px, sin padding interno) */
    lv_obj_t *head = lv_obj_create(bot_icon);
    lv_obj_set_size(head, 11, 8);
    lv_obj_set_pos(head, 0, 3);
    lv_obj_set_style_radius(head, 2, 0);
    lv_obj_set_style_bg_color(head, lv_color_white(), 0);
    lv_obj_set_style_bg_opa(head, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(head, 0, 0);
    lv_obj_set_style_pad_all(head, 0, 0);
    lv_obj_set_scrollable(head, false);

    /* Ojo izquierdo negro (2x3 px) */
    lv_obj_t *b_el = lv_obj_create(head);
    lv_obj_set_size(b_el, 2, 3);
    lv_obj_set_pos(b_el, 2, 2);
    lv_obj_set_style_radius(b_el, 0, 0);
    lv_obj_set_style_bg_color(b_el, lv_color_black(), 0);
    lv_obj_set_style_bg_opa(b_el, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(b_el, 0, 0);
    lv_obj_set_style_pad_all(b_el, 0, 0);

    /* Ojo derecho negro (2x3 px) */
    lv_obj_t *b_er = lv_obj_create(head);
    lv_obj_set_size(b_er, 2, 3);
    lv_obj_set_pos(b_er, 7, 2);
    lv_obj_set_style_radius(b_er, 0, 0);
    lv_obj_set_style_bg_color(b_er, lv_color_black(), 0);
    lv_obj_set_style_bg_opa(b_er, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(b_er, 0, 0);
    lv_obj_set_style_pad_all(b_er, 0, 0);

    /* Ventana de recorte estricta en la franja amarilla (x=15..106, y=0..15) */
    lv_obj_t *speech_box = lv_obj_create(scr_eyes);
    lv_obj_set_size(speech_box, 91, 15);
    lv_obj_set_pos(speech_box, 15, 0);
    lv_obj_set_style_bg_opa(speech_box, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(speech_box, 0, 0);
    lv_obj_set_style_pad_all(speech_box, 0, 0);
    lv_obj_set_scrollable(speech_box, false);
    lv_obj_set_overflow_visible(speech_box, false);
    lv_obj_set_style_clip_corner(speech_box, true, 0);

    /* Etiqueta con altura libre (LV_SIZE_CONTENT) para forzar scroll HORIZONTAL puro */
    lbl_speech = lv_label_create(speech_box);
    lv_obj_set_width(lbl_speech, 91);
    lv_obj_set_pos(lbl_speech, 0, 1);
    lv_label_set_long_mode(lbl_speech, LV_LABEL_LONG_SCROLL_CIRCULAR);
    lv_obj_set_style_text_font(lbl_speech, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(lbl_speech, lv_color_white(), 0);
    lv_obj_set_style_anim_duration(lbl_speech, 5200, 0);
    lv_obj_set_hidden(lbl_speech, true);

    speech_timer = lv_timer_create(speech_timeout_cb, 3000, NULL);
    lv_timer_pause(speech_timer);

    start_state_anims(current_state);
    display_unlock();
    ESP_LOGI(TAG, "Pantalla de ojos creada");
}


void eyes_ui_show(void)
{
    if (!display_lock())
        return;
    if (scr_eyes)
        lv_screen_load(scr_eyes);
    display_unlock();
}

void eyes_ui_set_state(eyes_state_t state)
{
    if (state >= EYES_STATE_COUNT || state == current_state)
        return;

    current_state = state;
    if (!display_lock())
        return;
    start_state_anims(state);
    display_unlock();
    ESP_LOGI(TAG, "Estado de ojos -> %d", (int)state);
}

eyes_state_t eyes_ui_get_state(void)
{
    return current_state;
}

void eyes_ui_say(const char *text, uint32_t duration_ms)
{
    if (!text || !lbl_speech)
        return;
    if (!display_lock())
        return;

    size_t text_len = strlen(text);
    uint32_t scroll_ms = 2800U + (uint32_t)text_len * 130U;
    if (scroll_ms < 4200U)
        scroll_ms = 4200U;
    else if (scroll_ms > 10000U)
        scroll_ms = 10000U;

    lv_label_set_text(lbl_speech, text);
    lv_obj_set_style_anim_duration(lbl_speech, scroll_ms, 0);
    lv_obj_set_hidden(lbl_speech, false);
    if (bot_icon)
        lv_obj_set_hidden(bot_icon, false);

    if (speech_timer)
    {
        if (duration_ms > 0)
        {
            if (text_len > 15U && duration_ms < scroll_ms + 1000U)
                duration_ms = scroll_ms + 1000U;
            lv_timer_set_period(speech_timer, duration_ms);
            lv_timer_reset(speech_timer);
            lv_timer_resume(speech_timer);
        }
        else
        {
            lv_timer_pause(speech_timer);
        }
    }

    display_unlock();
}

void eyes_ui_clear_speech(void)
{
    if (!lbl_speech)
        return;
    if (!display_lock())
        return;

    lv_obj_set_hidden(lbl_speech, true);
    if (bot_icon)
        lv_obj_set_hidden(bot_icon, true);
    if (speech_timer)
        lv_timer_pause(speech_timer);

    display_unlock();
}

static bool is_drowsy_mode = false;
static lv_timer_t *drowsy_enforce_timer = NULL;

static void drowsy_enforce_cb(lv_timer_t *t)
{
    (void)t;
    if (!is_drowsy_mode || !lid_l || !lid_r)
        return;

    /* Mantiene ambos párpados caídos (ojos chinos) incluso después de un parpadeo */
    lv_obj_set_style_transform_rotation(lid_l, 0, 0);
    lv_obj_set_style_transform_rotation(lid_r, 0, 0);
    lv_obj_set_pos(lid_l, -(LID_W - EYE_W) / 2, -2);
    lv_obj_set_pos(lid_r, -(LID_W - EYE_W) / 2, -2);
}

void eyes_ui_set_drowsy(bool drowsy)
{
    is_drowsy_mode = drowsy;
    if (!lid_l || !lid_r)
        return;
    if (!display_lock())
        return;

    if (!drowsy_enforce_timer)
    {
        drowsy_enforce_timer = lv_timer_create(drowsy_enforce_cb, 200, NULL);
    }

    if (drowsy)
    {
        drowsy_enforce_cb(NULL);
        lv_timer_resume(drowsy_enforce_timer);
    }
    else
    {
        lv_timer_pause(drowsy_enforce_timer);
        lv_obj_set_pos(lid_l, -(LID_W - EYE_W) / 2, -LID_H - 4);
        lv_obj_set_pos(lid_r, -(LID_W - EYE_W) / 2, -LID_H - 4);
    }

    display_unlock();
}



