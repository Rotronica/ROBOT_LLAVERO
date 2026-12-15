#include <stdio.h>
#include "display.h"
#include "driver/i2c_master.h"
#include "esp_lcd_panel_io.h"
#include "esp_lcd_panel_ops.h"
#include "esp_lcd_panel_vendor.h"
#include "esp_lvgl_port.h"
#include "lvgl.h"
#include "esp_log.h"
#include "esp_err.h"

/* ============================================================
 * SELECTOR DE PANTALLA
 * ============================================================
 * Descomenta UNA de las dos líneas según la pantalla que uses:
 *
 * - USE_SSD1306: Para pantallas OLED de 0.96" (128x64) con SSD1306.
 * - USE_SH1106:  Para pantallas OLED de 1.3" (128x64) con SH1106.
 *
 * La conexión física (SDA=5, SCL=6, dirección 0x3C) es la misma
 * para ambas pantallas.
 * ============================================================ */
#define USE_SSD1306
// #define USE_SH1106

/* ============================================================
 * INCLUDES CONDICIONALES DEL DRIVER SH1106
 * ============================================================
 * El driver SH1106 expone su cabecera como "esp_lcd_panel_sh1106.h".
 * Solo se incluye si USE_SH1106 está definido, para no romper
 * la compilación cuando se usa SSD1306.
 * ============================================================ */
#if defined(USE_SH1106)
#include "esp_lcd_panel_sh1106.h"
#endif

static const char *TAG = "DISPLAY";
/* ============================================================
 * Configuración de hardware (común para ambas pantallas)
 * ============================================================ */
#define I2C_SDA_PIN 5
#define I2C_SCL_PIN 6
#define OLED_ADDR 0x3C
#define LCD_H_RES 128
#define LCD_V_RES 64

/* Handles privados: no se exponen fuera de este archivo. */
static i2c_master_bus_handle_t i2c_bus = NULL;
static esp_lcd_panel_io_handle_t io_handle = NULL;
static esp_lcd_panel_handle_t panel_handle = NULL;
static lv_disp_t *disp_handle = NULL;

/* ============================================================
 * 1. Bus I2C (común para ambas pantallas)
 * ============================================================ */
static void init_bus_i2c(void)
{
    i2c_master_bus_config_t bus_cfg = {
        .clk_source = I2C_CLK_SRC_DEFAULT,
        .i2c_port = I2C_NUM_0,
        .sda_io_num = I2C_SDA_PIN,
        .scl_io_num = I2C_SCL_PIN,
        .glitch_ignore_cnt = 7,
        .flags.enable_internal_pullup = true,
    };
    ESP_ERROR_CHECK(i2c_new_master_bus(&bus_cfg, &i2c_bus));
}

/* ============================================================
 * 2. Panel OLED (SSD1306 o SH1106 según configuración)
 * ============================================================ */
static void init_panel_oled(void)
{
    /* --- Configuración del Panel IO (común para ambos) --- */
    esp_lcd_panel_io_i2c_config_t io_cfg = {
        .dev_addr = OLED_ADDR,
        .scl_speed_hz = 400000,
        .control_phase_bytes = 1,
        .lcd_cmd_bits = 8,
        .lcd_param_bits = 8,
        .dc_bit_offset = 6,
    };
    ESP_ERROR_CHECK(esp_lcd_new_panel_io_i2c(i2c_bus, &io_cfg, &io_handle));

    /* --- Creación del panel según el controlador seleccionado --- */
#if defined(USE_SSD1306)
    ESP_LOGI(TAG, "Inicializando panel SSD1306");
    esp_lcd_panel_dev_config_t panel_cfg = {
        .bits_per_pixel = 1,
        .reset_gpio_num = -1,
    };
    ESP_ERROR_CHECK(esp_lcd_new_panel_ssd1306(io_handle, &panel_cfg, &panel_handle));

#elif defined(USE_SH1106)
    ESP_LOGI(TAG, "Inicializando panel SH1106");

    esp_lcd_panel_sh1106_config_t sh1106_cfg = {
        .height = LCD_V_RES,
    };

    esp_lcd_panel_dev_config_t sh1106_panel_cfg = {
        .bits_per_pixel = 1,
        .reset_gpio_num = -1,
        .vendor_config = &sh1106_cfg,
    };

    ESP_ERROR_CHECK(esp_lcd_new_panel_sh1106(io_handle, &sh1106_panel_cfg, &panel_handle));

#else
#error "Debes definir USE_SSD1306 o USE_SH1106 en display.c"
#endif

    /* --- Inicialización del panel (común para ambos) --- */
    ESP_ERROR_CHECK(esp_lcd_panel_reset(panel_handle));
    ESP_ERROR_CHECK(esp_lcd_panel_init(panel_handle));
    ESP_ERROR_CHECK(esp_lcd_panel_invert_color(panel_handle, true));
    ESP_ERROR_CHECK(esp_lcd_panel_disp_on_off(panel_handle, true));
}

/* ============================================================
 * 3. Puerto LVGL (común para ambas pantallas)
 * ============================================================ */
static void init_lvgl(void)
{
    const lvgl_port_cfg_t lvgl_cfg = ESP_LVGL_PORT_INIT_CONFIG();
    ESP_ERROR_CHECK(lvgl_port_init(&lvgl_cfg));

    const lvgl_port_display_cfg_t disp_cfg = {
        .io_handle = io_handle,
        .panel_handle = panel_handle,
        .buffer_size = LCD_H_RES * LCD_V_RES,
        .double_buffer = false,
        .hres = LCD_H_RES,
        .vres = LCD_V_RES,
        .monochrome = true,
        .color_format = LV_COLOR_FORMAT_RGB565,
        .rotation = {
            .swap_xy = false,
            .mirror_x = true,
            .mirror_y = true,
        },
    };
    disp_handle = lvgl_port_add_disp(&disp_cfg);
}

/* ============================================================
 * API pública
 * ============================================================ */

void display_init(void)
{
    init_bus_i2c();
    init_panel_oled();
    init_lvgl();
    /* NOTA: la creación de pantallas (ojos/menú) NO se hace aquí.
     * Cada módulo de UI se crea desde app_fsm_init(). */
}

bool display_lock(void)
{
    return lvgl_port_lock(0);
}

void display_unlock(void)
{
    lvgl_port_unlock();
}

void display_sleep(void)
{
    if (panel_handle != NULL)
    {
        ESP_LOGI(TAG, "Apagando pantalla OLED");
        esp_lcd_panel_disp_on_off(panel_handle, false);
    }
}

void display_wake(void)
{
    if (panel_handle != NULL)
    {
        ESP_LOGI(TAG, "Encendiendo pantalla OLED");
        esp_lcd_panel_disp_on_off(panel_handle, true);
    }
}