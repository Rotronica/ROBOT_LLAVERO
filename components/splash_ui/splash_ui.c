#include "splash_ui.h"
#include "display.h"
#include "esp_log.h"
#include "lvgl.h"
#include <string.h>

static const char *TAG = "SPLASH_UI";
static lv_obj_t *scr_splash = NULL;
static lv_obj_t *robot_name_label = NULL;

#define YELLOW_BAR_H 16

// Callback para animar la opacidad
static void anim_opa_cb(void *var, int32_t v)
{
    lv_obj_set_style_opa((lv_obj_t *)var, v, 0);
}

void splash_ui_create(void)
{
    if (!display_lock())
        return;

    scr_splash = lv_obj_create(NULL);
    lv_obj_set_style_bg_color(scr_splash, lv_color_black(), 0);
    lv_obj_set_style_bg_opa(scr_splash, LV_OPA_COVER, 0);

    robot_name_label = lv_label_create(scr_splash);
    lv_label_set_text(robot_name_label, "Ignacio");
    lv_obj_set_style_text_color(robot_name_label, lv_color_white(), 0);
    lv_obj_set_style_text_font(robot_name_label, &lv_font_montserrat_12, 0);
    lv_obj_align(robot_name_label, LV_ALIGN_TOP_MID, 0, 1);

    // --- Contenedor exclusivo para la zona azul ---
    lv_obj_t *container = lv_obj_create(scr_splash);
    lv_obj_set_size(container, 128, 64 - YELLOW_BAR_H);
    lv_obj_align(container, LV_ALIGN_BOTTOM_MID, 0, 0);
    lv_obj_set_style_bg_color(container, lv_color_black(), 0);
    lv_obj_set_style_bg_opa(container, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(container, 0, 0);
    lv_obj_set_style_radius(container, 0, 0);
    lv_obj_set_style_pad_all(container, 0, 0);
    lv_obj_set_scrollable(container, false);

    // --- Título principal ---
    lv_obj_t *title = lv_label_create(container);
    lv_label_set_text(title, "DIABLILLO");
    lv_obj_set_style_text_color(title, lv_color_white(), 0);
    lv_obj_align(title, LV_ALIGN_TOP_MID, 0, 4);
    lv_obj_set_style_opa(title, 0, 0); // Empezar transparente

    // --- Subtítulo ---
    lv_obj_t *subtitle = lv_label_create(container);
    lv_label_set_text(subtitle, "ORURO");
    lv_obj_set_style_text_color(subtitle, lv_color_white(), 0);
    lv_obj_align(subtitle, LV_ALIGN_BOTTOM_MID, 0, -4);
    lv_obj_set_style_opa(subtitle, 0, 0); // Empezar transparente

    // --- Animación del Título (aparece en 800ms) ---
    lv_anim_t anim_title;
    lv_anim_init(&anim_title);
    lv_anim_set_var(&anim_title, title);
    lv_anim_set_exec_cb(&anim_title, anim_opa_cb);
    lv_anim_set_values(&anim_title, 0, 255);
    lv_anim_set_duration(&anim_title, 800);
    lv_anim_set_path_cb(&anim_title, lv_anim_path_ease_in); // Suaviza la entrada
    lv_anim_start(&anim_title);

    // --- Animación del Subtítulo (aparece después de 400ms) ---
    // Usamos un retraso para que no aparezcan los dos a la vez
    lv_anim_t anim_sub;
    lv_anim_init(&anim_sub);
    lv_anim_set_var(&anim_sub, subtitle);
    lv_anim_set_exec_cb(&anim_sub, anim_opa_cb);
    lv_anim_set_values(&anim_sub, 0, 255);
    lv_anim_set_duration(&anim_sub, 800);
    lv_anim_set_delay(&anim_sub, 400); // Empieza 400ms después del título
    lv_anim_set_path_cb(&anim_sub, lv_anim_path_ease_in);
    lv_anim_start(&anim_sub);

    display_unlock();
    ESP_LOGI(TAG, "Splash creado con animación de desvanecimiento");
}

void splash_ui_show(void)
{
    if (!display_lock())
        return;
    if (scr_splash)
        lv_screen_load(scr_splash);
    display_unlock();
}

/** @brief Cambia el nombre del robot mostrado en la banda del splash. */
void splash_ui_set_robot_name(const char *name)
{
    if (!name || !robot_name_label || !display_lock())
        return;
    char ascii_name[32];
    size_t dst = 0;
    for (size_t src = 0; name[src] != '\0' && dst + 1 < sizeof(ascii_name); ++src)
    {
        unsigned char ch = (unsigned char)name[src];
        if (ch >= 0x20 && ch <= 0x7E)
            ascii_name[dst++] = (char)ch;
    }
    ascii_name[dst] = '\0';
    lv_label_set_text(robot_name_label, ascii_name[0] ? ascii_name : "Ignacio");
    display_unlock();
}