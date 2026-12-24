#include "eyes_ui.h"
#include "eyes_encounter_anims.h"
#include "display.h"
#include "esp_log.h"
#include "robot_network.h"
#include "robot_settings_nvs.h"

static const char *TAG = "EYES_UI";

/* ============================================================
 * Geometría de los ojos (centrada en zona azul: y = 16..63)
 * ============================================================ */
#define EYE_W 26
#define EYE_H 32
#define EYE_RADIUS 8
#define EYE_OFFSET_X 24
#define EYE_OFFSET_Y 8

#define LID_W (EYE_W + 14)
#define LID_H 18

/* Objetos gráficos */
static lv_obj_t *scr_eyes = NULL;
static lv_obj_t *eye_l = NULL;
static lv_obj_t *eye_r = NULL;
static lv_obj_t *lid_l = NULL;
static lv_obj_t *lid_r = NULL;
static lv_obj_t *cheek_l = NULL;
static lv_obj_t *cheek_r = NULL;
static lv_obj_t *heart_l = NULL;
static lv_obj_t *heart_r = NULL;
static lv_obj_t *party_shades = NULL;


static eyes_state_t current_state = EYES_STATE_NEUTRAL;

/* Variables para crear el icono de escaneo*/
static lv_obj_t *radar_badge = NULL;
static lv_obj_t *radar_arc1 = NULL;
static lv_obj_t *radar_arc2 = NULL;
static lv_timer_t *radar_badge_timer = NULL;
static uint8_t radar_anim_step = 0;

/* ============================================================
 * Callbacks de animación base
 * ============================================================ */
static void anim_height_cb(void *var, int32_t v)
{
    lv_obj_set_height((lv_obj_t *)var, v);
}

static void anim_width_cb(void *var, int32_t v)
{
    lv_obj_set_width((lv_obj_t *)var, v);
}

static void anim_x_left_cb(void *var, int32_t v)
{
    lv_obj_set_x((lv_obj_t *)var, -EYE_OFFSET_X + v);
}

static void anim_x_right_cb(void *var, int32_t v)
{
    lv_obj_set_x((lv_obj_t *)var, EYE_OFFSET_X + v);
}

static void anim_y_cb(void *var, int32_t v)
{
    lv_obj_set_y((lv_obj_t *)var, EYE_OFFSET_Y + v);
}

static void anim_scale_cb(void *var, int32_t v)
{
    lv_obj_set_style_transform_scale((lv_obj_t *)var, v, 0);
}

/* ============================================================
 * Resetear geometría base antes de aplicar un nuevo estado
 * ============================================================ */
static void reset_eyes_geometry(void)
{
    lv_anim_del(eye_l, NULL);
    lv_anim_del(eye_r, NULL);
    lv_anim_del(lid_l, NULL);
    lv_anim_del(lid_r, NULL);
    lv_anim_del(cheek_l, NULL);
    lv_anim_del(cheek_r, NULL);
    lv_anim_del(heart_l, NULL);
    lv_anim_del(heart_r, NULL);
    lv_anim_del(party_shades, NULL);

    /* Mostrar ojos blancos normales y ocultar corazones y estrellas */
    lv_obj_set_hidden(eye_l, false);
    lv_obj_set_hidden(eye_r, false);
    lv_obj_set_hidden(heart_l, true);
    lv_obj_set_hidden(heart_r, true);
    lv_obj_set_hidden(party_shades, true);


    lv_obj_set_size(eye_l, EYE_W, EYE_H);
    lv_obj_set_size(eye_r, EYE_W, EYE_H);
    lv_obj_set_style_radius(eye_l, EYE_RADIUS, 0);
    lv_obj_set_style_radius(eye_r, EYE_RADIUS, 0);
    lv_obj_align(eye_l, LV_ALIGN_CENTER, -EYE_OFFSET_X, EYE_OFFSET_Y);
    lv_obj_align(eye_r, LV_ALIGN_CENTER, EYE_OFFSET_X, EYE_OFFSET_Y);

    /* Esconder párpados superiores centrados fuera del área visible */
    lv_obj_set_style_transform_rotation(lid_l, 0, 0);
    lv_obj_set_style_transform_rotation(lid_r, 0, 0);
    lv_obj_set_pos(lid_l, -(LID_W - EYE_W) / 2, -LID_H - 4);
    lv_obj_set_pos(lid_r, -(LID_W - EYE_W) / 2, -LID_H - 4);

    /* Esconder párpados inferiores */
    lv_obj_set_pos(cheek_l, -4, EYE_H + 4);
    lv_obj_set_pos(cheek_r, -4, EYE_H + 4);

    // para detener el alternador cuando salga del estado PARTY:
        if (enc_party_cycle_timer)
        lv_timer_pause(enc_party_cycle_timer);

}

/* ============================================================
 * Animaciones individuales por emoción (Modo Mascota)
 * ============================================================ */

static void start_neutral_anims(void)
{
    lv_anim_t blink;
    lv_anim_init(&blink);
    lv_anim_set_exec_cb(&blink, anim_height_cb);
    lv_anim_set_values(&blink, EYE_H, 3);
    lv_anim_set_duration(&blink, 110);
    lv_anim_set_playback_duration(&blink, 110);
    lv_anim_set_repeat_delay(&blink, 2800);
    lv_anim_set_repeat_count(&blink, LV_ANIM_REPEAT_INFINITE);
    lv_anim_set_var(&blink, eye_l);
    lv_anim_start(&blink);
    lv_anim_set_var(&blink, eye_r);
    lv_anim_start(&blink);

    lv_anim_t look;
    lv_anim_init(&look);
    lv_anim_set_values(&look, -9, 9);
    lv_anim_set_duration(&look, 1200);
    lv_anim_set_playback_duration(&look, 1200);
    lv_anim_set_repeat_delay(&look, 900);
    lv_anim_set_path_cb(&look, lv_anim_path_ease_in_out);
    lv_anim_set_repeat_count(&look, LV_ANIM_REPEAT_INFINITE);

    lv_anim_set_var(&look, eye_l);
    lv_anim_set_exec_cb(&look, anim_x_left_cb);
    lv_anim_start(&look);

    lv_anim_set_var(&look, eye_r);
    lv_anim_set_exec_cb(&look, anim_x_right_cb);
    lv_anim_start(&look);
}

static void start_happy_anims(void)
{
    lv_obj_set_style_radius(eye_l, EYE_W / 2, 0);
    lv_obj_set_style_radius(eye_r, EYE_W / 2, 0);

    lv_obj_set_pos(cheek_l, -4, 15);
    lv_obj_set_pos(cheek_r, -4, 15);

    lv_anim_t bounce;
    lv_anim_init(&bounce);
    lv_anim_set_exec_cb(&bounce, anim_y_cb);
    lv_anim_set_values(&bounce, 2, -4);
    lv_anim_set_duration(&bounce, 260);
    lv_anim_set_playback_duration(&bounce, 260);
    lv_anim_set_path_cb(&bounce, lv_anim_path_ease_in_out);
    lv_anim_set_repeat_count(&bounce, LV_ANIM_REPEAT_INFINITE);

    lv_anim_set_var(&bounce, eye_l);
    lv_anim_start(&bounce);
    lv_anim_set_var(&bounce, eye_r);
    lv_anim_start(&bounce);
}

static void start_angry_anims(void)
{
    lv_obj_set_style_radius(eye_l, 5, 0);
    lv_obj_set_style_radius(eye_r, 5, 0);

    int center_x = -(LID_W - EYE_W) / 2;
    lv_obj_set_pos(lid_l, center_x, -5);
    lv_obj_set_style_transform_rotation(lid_l, 230, 0);

    lv_obj_set_pos(lid_r, center_x, -5);
    lv_obj_set_style_transform_rotation(lid_r, -230, 0);

    lv_anim_t shake;
    lv_anim_init(&shake);
    lv_anim_set_values(&shake, -2, 2);
    lv_anim_set_duration(&shake, 75);
    lv_anim_set_playback_duration(&shake, 75);
    lv_anim_set_repeat_count(&shake, LV_ANIM_REPEAT_INFINITE);

    lv_anim_set_var(&shake, eye_l);
    lv_anim_set_exec_cb(&shake, anim_x_left_cb);
    lv_anim_start(&shake);

    lv_anim_set_var(&shake, eye_r);
    lv_anim_set_exec_cb(&shake, anim_x_right_cb);
    lv_anim_start(&shake);
}

static void start_sad_anims(void)
{
    lv_obj_set_height(eye_l, 28);
    lv_obj_set_height(eye_r, 28);

    int center_x = -(LID_W - EYE_W) / 2;
    lv_obj_set_pos(lid_l, center_x, -6);
    lv_obj_set_style_transform_rotation(lid_l, -230, 0);

    lv_obj_set_pos(lid_r, center_x, -6);
    lv_obj_set_style_transform_rotation(lid_r, 230, 0);

    lv_anim_t droop;
    lv_anim_init(&droop);
    lv_anim_set_exec_cb(&droop, anim_y_cb);
    lv_anim_set_values(&droop, 0, 4);
    lv_anim_set_duration(&droop, 1100);
    lv_anim_set_playback_duration(&droop, 1100);
    lv_anim_set_path_cb(&droop, lv_anim_path_ease_in_out);
    lv_anim_set_repeat_count(&droop, LV_ANIM_REPEAT_INFINITE);

    lv_anim_set_var(&droop, eye_l);
    lv_anim_start(&droop);
    lv_anim_set_var(&droop, eye_r);
    lv_anim_start(&droop);
}

static void start_dizzy_anims(void)
{
    lv_obj_set_style_radius(eye_l, EYE_W / 2, 0);
    lv_obj_set_style_radius(eye_r, EYE_W / 2, 0);

    lv_anim_t pulse_l;
    lv_anim_init(&pulse_l);
    lv_anim_set_exec_cb(&pulse_l, anim_height_cb);
    lv_anim_set_values(&pulse_l, 12, 32);
    lv_anim_set_duration(&pulse_l, 320);
    lv_anim_set_playback_duration(&pulse_l, 320);
    lv_anim_set_repeat_count(&pulse_l, LV_ANIM_REPEAT_INFINITE);
    lv_anim_set_var(&pulse_l, eye_l);
    lv_anim_start(&pulse_l);

    lv_anim_t pulse_r;
    lv_anim_init(&pulse_r);
    lv_anim_set_exec_cb(&pulse_r, anim_height_cb);
    lv_anim_set_values(&pulse_r, 32, 12);
    lv_anim_set_duration(&pulse_r, 320);
    lv_anim_set_playback_duration(&pulse_r, 320);
    lv_anim_set_repeat_count(&pulse_r, LV_ANIM_REPEAT_INFINITE);
    lv_anim_set_var(&pulse_r, eye_r);
    lv_anim_start(&pulse_r);

    lv_anim_t sway;
    lv_anim_init(&sway);
    lv_anim_set_values(&sway, -6, 6);
    lv_anim_set_duration(&sway, 250);
    lv_anim_set_playback_duration(&sway, 250);
    lv_anim_set_repeat_count(&sway, LV_ANIM_REPEAT_INFINITE);

    lv_anim_set_var(&sway, eye_l);
    lv_anim_set_exec_cb(&sway, anim_x_left_cb);
    lv_anim_start(&sway);

    lv_anim_set_var(&sway, eye_r);
    lv_anim_set_exec_cb(&sway, anim_x_right_cb);
    lv_anim_start(&sway);
}

static void start_sleep_anims(void)
{
    lv_obj_set_style_radius(eye_l, 3, 0);
    lv_obj_set_style_radius(eye_r, 3, 0);
    lv_obj_set_height(eye_l, 4);
    lv_obj_set_height(eye_r, 4);

    lv_anim_t breathe;
    lv_anim_init(&breathe);
    lv_anim_set_exec_cb(&breathe, anim_width_cb);
    lv_anim_set_values(&breathe, 20, 28);
    lv_anim_set_duration(&breathe, 1500);
    lv_anim_set_playback_duration(&breathe, 1500);
    lv_anim_set_path_cb(&breathe, lv_anim_path_ease_in_out);
    lv_anim_set_repeat_count(&breathe, LV_ANIM_REPEAT_INFINITE);

    lv_anim_set_var(&breathe, eye_l);
    lv_anim_start(&breathe);
    lv_anim_set_var(&breathe, eye_r);
    lv_anim_start(&breathe);
}

static void start_love_anims(void)
{
    lv_obj_set_hidden(eye_l, true);
    lv_obj_set_hidden(eye_r, true);
    lv_obj_set_hidden(heart_l, false);
    lv_obj_set_hidden(heart_r, false);

    lv_anim_t beat;
    lv_anim_init(&beat);
    lv_anim_set_exec_cb(&beat, anim_scale_cb);
    lv_anim_set_values(&beat, 230, 295);
    lv_anim_set_duration(&beat, 220);
    lv_anim_set_playback_duration(&beat, 220);
    lv_anim_set_repeat_delay(&beat, 350);
    lv_anim_set_path_cb(&beat, lv_anim_path_ease_out);
    lv_anim_set_repeat_count(&beat, LV_ANIM_REPEAT_INFINITE);
    lv_anim_set_var(&beat, heart_l);
    lv_anim_start(&beat);
    lv_anim_set_var(&beat, heart_r);
    lv_anim_start(&beat);
}

static void start_curious_anims(void)
{
    lv_obj_set_height(eye_l, EYE_H);
    lv_obj_set_height(eye_r, EYE_H);

    lv_anim_t scan;
    lv_anim_init(&scan);
    lv_anim_set_values(&scan, -8, 8);
    lv_anim_set_duration(&scan, 1600);
    lv_anim_set_playback_duration(&scan, 1600);
    lv_anim_set_path_cb(&scan, lv_anim_path_ease_in_out);
    lv_anim_set_repeat_count(&scan, LV_ANIM_REPEAT_INFINITE);

    lv_anim_set_var(&scan, eye_l);
    lv_anim_set_exec_cb(&scan, anim_x_left_cb);
    lv_anim_start(&scan);

    lv_anim_set_var(&scan, eye_r);
    lv_anim_set_exec_cb(&scan, anim_x_right_cb);
    lv_anim_start(&scan);
}

static void start_state_anims(eyes_state_t state)
{
    reset_eyes_geometry();
    switch (state)
    {
    case EYES_STATE_NEUTRAL:
        start_neutral_anims();
        break;
    case EYES_STATE_HAPPY:
        start_happy_anims();
        break;
    case EYES_STATE_SAD:
        start_sad_anims();
        break;
    case EYES_STATE_ANGRY:
        start_angry_anims();
        break;
    case EYES_STATE_DIZZY:
        start_dizzy_anims();
        break;
    case EYES_STATE_SLEEP:
        start_sleep_anims();
        break;
    case EYES_STATE_LOVE:
        start_love_anims();
        break;
    case EYES_STATE_CURIOUS:
        start_curious_anims();
        break;
    /* Nuevos estados exclusivos de Modo Encuentro / Banda de Carnaval */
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
        eyes_anim_start_party(eye_l, eye_r, party_shades);
        break;
    default:
        break;
    }
}

/* Helper para crear cada ojo con sus párpados recortados */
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

/* Helper para construir un corazón compuesto por 2 círculos + rombo */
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
 * @brief Actualiza cada 450 ms el ícono de escaneo de la franja amarilla superior.
 */
static void radar_badge_timer_cb(lv_timer_t *t)
{
    (void)t;
    if (!radar_badge)
        return;

    /* Ocultar si el Modo Encuentro está apagado */
    if (!robot_settings_nvs_get(SETTINGS_KEY_ENCOUNTER) || !robot_network_is_enabled())
    {
        lv_obj_set_hidden(radar_badge, true);
        radar_anim_step = 0;
        return;
    }

    lv_obj_set_hidden(radar_badge, false);

    /* Si ya detectó un compañero (>= -86 dBm), deja ambas ondas fijas */
    if (robot_network_get_best_rssi() >= -86)
    {
        lv_obj_set_hidden(radar_arc1, false);
        lv_obj_set_hidden(radar_arc2, false);
        return;
    }

    /* Mientras escanea en solitario, anima las ondas expansivas (0 -> 1 -> 2) */
    radar_anim_step = (radar_anim_step + 1) % 3;
    lv_obj_set_hidden(radar_arc1, radar_anim_step < 1);
    lv_obj_set_hidden(radar_arc2, radar_anim_step < 2);
}


/* ============================================================
 * API pública
 * ============================================================ */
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
    party_shades = eyes_create_party_shades(scr_eyes);

    //Creando e inicializando el icono de radar
    radar_badge = eyes_create_radar_badge(scr_eyes, &radar_arc1, &radar_arc2);
    radar_badge_timer = lv_timer_create(radar_badge_timer_cb, 450, NULL);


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
    if (state >= EYES_STATE_COUNT)
        return;
    if (state == current_state)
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
