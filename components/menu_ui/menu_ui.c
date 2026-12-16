#include "menu_ui.h"
#include "display.h"
#include "esp_log.h"

static const char *TAG = "MENU_UI";

#define LCD_H_RES 128
#define LCD_V_RES 64
#define YELLOW_BAR_H 16

static lv_obj_t *scr_menu = NULL;
static lv_obj_t *label_title = NULL;
static lv_obj_t *icon_objs[MENU_ITEM_COUNT] = {0};
static lv_obj_t *icon_labels[MENU_ITEM_COUNT] = {0};
static int selected = 0;

/* Textos e iconos de cada opción (orden debe coincidir con menu_item_t) */
static const char *items_text[MENU_ITEM_COUNT] = {
    "Ignacio",
    "Musica",
    "Juegos",
    "Estudio",
    "Configuracion",
    "Info",
};

static const char *items_icon[MENU_ITEM_COUNT] = {
    LV_SYMBOL_HOME,     // Robot ignacio
    LV_SYMBOL_AUDIO,    // Música
    LV_SYMBOL_PLAY,     // Juegos
    LV_SYMBOL_EDIT,     // Estudio
    LV_SYMBOL_SETTINGS, // Configuración <-- NUEVO
    LV_SYMBOL_LIST      // Info
};

/**
 * Reposiciona y redimensiona todos los iconos según el índice seleccionado.
 * Crea el efecto de carrusel: el seleccionado al centro y grande, los demás
 * a los lados, más pequeños y con menor opacidad.
 */
static void refresh_carousel(void)
{
    for (int i = 0; i < MENU_ITEM_COUNT; i++)
    {
        if (!icon_objs[i])
            continue;

        int offset = i - selected; // Distancia al elemento seleccionado

        // Posición X: centro es 64. Cada paso son 38 píxeles.
        int x_pos = 64 + (offset * 38);

        // Si está muy lejos, lo ocultamos para no salir de pantalla
        // Si está muy lejos, lo ocultamos para no salir de pantalla
        if (offset < -1 || offset > 1)
        {
            lv_obj_set_hidden(icon_objs[i], true); // <-- Nueva API
            continue;
        }
        else
        {
            lv_obj_set_hidden(icon_objs[i], false); // <-- Nueva API
        }

        // Tamaño y opacidad según si es el seleccionado o vecino
        bool is_sel = (offset == 0);
        int size = is_sel ? 28 : 18; // Icono grande si está seleccionado

        lv_obj_set_size(icon_objs[i], size, size);
        lv_obj_set_pos(icon_objs[i], x_pos - (size / 2), 22 + (is_sel ? 0 : 4));

        // Estilo del contenedor del icono
        lv_obj_set_style_radius(icon_objs[i], 6, 0);
        lv_obj_set_style_bg_color(icon_objs[i], is_sel ? lv_color_white() : lv_color_black(), 0);
        lv_obj_set_style_border_color(icon_objs[i], lv_color_white(), 0);
        lv_obj_set_style_border_width(icon_objs[i], is_sel ? 0 : 1, 0);

        // Color del icono (invertido para que contraste)
        if (icon_labels[i])
        {
            lv_obj_set_style_text_color(icon_labels[i],
                                        is_sel ? lv_color_black() : lv_color_white(), 0);
            lv_obj_center(icon_labels[i]);
        }
    }

    // Actualizar el título en la franja amarilla
    if (label_title)
    {
        lv_label_set_text(label_title, items_text[selected]);
    }
}

/* ============================================================
 * API Pública
 * ============================================================ */

void menu_ui_create(void)
{
    if (!display_lock())
        return;

    scr_menu = lv_obj_create(NULL);
    lv_obj_set_style_bg_color(scr_menu, lv_color_black(), 0);
    lv_obj_set_style_bg_opa(scr_menu, LV_OPA_COVER, 0);

    /* --- Franja amarilla: Título de la opción seleccionada --- */
    lv_obj_t *header = lv_obj_create(scr_menu);
    lv_obj_set_size(header, LCD_H_RES, YELLOW_BAR_H);
    lv_obj_align(header, LV_ALIGN_TOP_MID, 0, 0);
    lv_obj_set_style_bg_color(header, lv_color_black(), 0);
    lv_obj_set_style_bg_opa(header, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(header, 1, 0);
    lv_obj_set_style_border_side(header, LV_BORDER_SIDE_BOTTOM, 0);
    lv_obj_set_style_border_color(header, lv_color_white(), 0);
    lv_obj_set_style_radius(header, 0, 0);
    lv_obj_set_style_pad_all(header, 0, 0);
    lv_obj_set_scrollable(header, false);

    label_title = lv_label_create(header);
    lv_label_set_text(label_title, items_text[0]);
    lv_obj_set_style_text_color(label_title, lv_color_white(), 0);
    lv_obj_center(label_title);

    /* --- Zona azul: Carrusel de iconos --- */
    for (int i = 0; i < MENU_ITEM_COUNT; i++)
    {
        lv_obj_t *icon_cont = lv_obj_create(scr_menu);
        lv_obj_set_style_pad_all(icon_cont, 0, 0);
        lv_obj_set_style_shadow_width(icon_cont, 0, 0);
        lv_obj_set_scrollable(icon_cont, false);

        lv_obj_t *icon_lbl = lv_label_create(icon_cont);
        lv_label_set_text(icon_lbl, items_icon[i]);
        // Usamos una fuente más grande para que el icono se vea bien
        lv_obj_set_style_text_font(icon_lbl, &lv_font_montserrat_14, 0);

        icon_objs[i] = icon_cont;
        icon_labels[i] = icon_lbl;
    }

    selected = 0;
    refresh_carousel();

    display_unlock();
    ESP_LOGI(TAG, "Menú carrusel creado");
}

void menu_ui_show(void)
{
    if (!display_lock())
        return;
    if (scr_menu)
        lv_screen_load(scr_menu);
    display_unlock();
}

void menu_ui_highlight(int index)
{
    if (index < 0 || index >= MENU_ITEM_COUNT)
        return;
    selected = index;

    if (!display_lock())
        return;
    refresh_carousel();
    display_unlock();
}

int menu_ui_get_selected(void)
{
    return selected;
}