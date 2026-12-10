#include <stdio.h>
#include "display.h"
#include "driver/i2c_master.h"
#include "esp_lcd_panel_io.h"
#include "esp_lcd_panel_ops.h"
#include "esp_lcd_panel_vendor.h"
#include "esp_lvgl_port.h"
#include "lvgl.h"
#include "esp_log.h"

static const char *TAG = "DISPLAY";

/* ============================================================
 * Configuración de hardware
 * Si cambias de placa o de pantalla, solo tocas este bloque.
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
 * 1. Bus I2C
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
 * 2. Panel SSD1306
 * ============================================================ */
static void init_panel_ssd1306(void)
{
    esp_lcd_panel_io_i2c_config_t io_cfg = {
        .dev_addr = OLED_ADDR,
        .scl_speed_hz = 400000,
        .control_phase_bytes = 1,
        .lcd_cmd_bits = 8,
        .lcd_param_bits = 8,
        .dc_bit_offset = 6,
    };
    ESP_ERROR_CHECK(esp_lcd_new_panel_io_i2c(i2c_bus, &io_cfg, &io_handle));

    esp_lcd_panel_dev_config_t panel_cfg = {
        .bits_per_pixel = 1,
        .reset_gpio_num = -1,
    };
    ESP_ERROR_CHECK(esp_lcd_new_panel_ssd1306(io_handle, &panel_cfg, &panel_handle));
    ESP_ERROR_CHECK(esp_lcd_panel_reset(panel_handle));
    ESP_ERROR_CHECK(esp_lcd_panel_init(panel_handle));
    ESP_ERROR_CHECK(esp_lcd_panel_invert_color(panel_handle, true));
    ESP_ERROR_CHECK(esp_lcd_panel_disp_on_off(panel_handle, true));
}

/* ============================================================
 * 3. Puerto LVGL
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
    init_panel_ssd1306();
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