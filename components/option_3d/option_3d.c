#include "option_3d.h"
#include "display.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"
#include <math.h>

static const char *TAG = "OPTION_3D";

// ============================================================
// Definición del modelo 3D (Diablillo de Oruro simplificado)
// ============================================================
typedef struct
{
    float x, y, z;
} vertex_t;

// Vértices del modelo
static const vertex_t model_vertices[] = {
    // 0-3: Base del cuerpo (faldón)
    {-0.4f, -1.0f, 0.3f},
    {0.4f, -1.0f, 0.3f},
    {0.4f, -1.0f, -0.3f},
    {-0.4f, -1.0f, -0.3f},
    // 4-7: Cintura
    {-0.5f, -0.3f, 0.2f},
    {0.5f, -0.3f, 0.2f},
    {0.5f, -0.3f, -0.2f},
    {-0.5f, -0.3f, -0.2f},
    // 8-11: Hombros (donde nace la capa)
    {-0.6f, 0.3f, 0.3f},
    {0.6f, 0.3f, 0.3f},
    {0.6f, 0.3f, -0.3f},
    {-0.6f, 0.3f, -0.3f},
    // 12-15: Cabeza/Máscara (base)
    {-0.3f, 0.3f, 0.2f},
    {0.3f, 0.3f, 0.2f},
    {0.3f, 0.3f, -0.2f},
    {-0.3f, 0.3f, -0.2f},
    // 16-19: Cabeza/Máscara (frente)
    {-0.3f, 0.8f, 0.2f},
    {0.3f, 0.8f, 0.2f},
    {0.3f, 0.8f, -0.2f},
    {-0.3f, 0.8f, -0.2f},
    // 20-21: Cuernos (puntas)
    {-0.4f, 1.2f, 0.0f},
    {0.4f, 1.2f, 0.0f},

    // 22-25: Capa (extremos inferiores)
    {-0.8f, -0.8f, -0.4f},
    {0.8f, -0.8f, -0.4f},
    {0.8f, -0.8f, 0.4f},
    {-0.8f, -0.8f, 0.4f},
};

// Conexiones (aristas) entre vértices
static const int model_edges[][2] = {
    // Cuerpo
    {0, 1},
    {1, 2},
    {2, 3},
    {3, 0},
    {0, 4},
    {1, 5},
    {2, 6},
    {3, 7},
    {4, 5},
    {5, 6},
    {6, 7},
    {7, 4},
    {4, 8},
    {5, 9},
    {6, 10},
    {7, 11},
    {8, 9},
    {9, 10},
    {10, 11},
    {11, 8},

    // Máscara base
    {12, 13},
    {13, 14},
    {14, 15},
    {15, 12},
    {8, 12},
    {9, 13},
    {10, 14},
    {11, 15},

    // Máscara superior
    {16, 17},
    {17, 18},
    {18, 19},
    {19, 16},
    {12, 16},
    {13, 17},
    {14, 18},
    {15, 19},

    // Cuernos
    {16, 20},
    {17, 21},
    {19, 20},
    {18, 21},

    // Capa (colgando de los hombros)
    {8, 22},
    {9, 23},
    {9, 24},
    {8, 25},
    {22, 23},
    {23, 24},
    {24, 25},
    {25, 22}};

#define VERTICES_COUNT (sizeof(model_vertices) / sizeof(model_vertices[0]))
#define EDGES_COUNT (sizeof(model_edges) / sizeof(model_edges[0]))

// ============================================================
// Estado del módulo
// ============================================================
static lv_obj_t *scr_3d = NULL;
static lv_obj_t *lines[EDGES_COUNT] = {0};
static TaskHandle_t render_task_handle = NULL;
static bool is_active = false;

// Puntos temporales para actualizar las líneas
static lv_point_precise_t line_points[EDGES_COUNT][2];

// ============================================================
// Funciones de renderizado
// ============================================================
static void render_frame(float angle_x, float angle_y)
{
    float cx = cosf(angle_x), sx = sinf(angle_x);
    float cy = cosf(angle_y), sy = sinf(angle_y);

    int screen_x[VERTICES_COUNT];
    int screen_y[VERTICES_COUNT];

    // Rotar, proyectar y escalar
    for (int i = 0; i < VERTICES_COUNT; i++)
    {
        float x = model_vertices[i].x;
        float y = model_vertices[i].y;
        float z = model_vertices[i].z;

        // Rotación en Y
        float x1 = x * cy - z * sy;
        float z1 = x * sy + z * cy;

        // Rotación en X
        float y1 = y * cx - z1 * sx;
        float z2 = y * sx + z1 * cx;

        // Proyección en perspectiva simple
        float distance = 3.5f;
        float scale = 35.0f; // Escala para que quepa bien en 128x64

        // Centro de la pantalla es (64, 32). Lo bajamos un poco (y=38) para centrar la figura
        screen_x[i] = (int)((x1 / (z2 + distance)) * scale + 64);
        screen_y[i] = (int)((-y1 / (z2 + distance)) * scale + 38);
    }

    // Actualizar las líneas en LVGL
    if (display_lock())
    {
        for (int i = 0; i < EDGES_COUNT; i++)
        {
            line_points[i][0].x = screen_x[model_edges[i][0]];
            line_points[i][0].y = screen_y[model_edges[i][0]];
            line_points[i][1].x = screen_x[model_edges[i][1]];
            line_points[i][1].y = screen_y[model_edges[i][1]];

            lv_line_set_points(lines[i], line_points[i], 2);
        }
        display_unlock();
    }
}

// Tarea de renderizado continuo
static void task_3d_render(void *arg)
{
    float angle_x = 0.0f;
    float angle_y = 0.0f;

    while (1)
    {
        if (is_active)
        {
            render_frame(angle_x, angle_y);

            // Rotación lenta para que se aprecie el modelo
            angle_x += 0.04f;
            angle_y += 0.02f;
            if (angle_x > 2 * M_PI)
                angle_x -= 2 * M_PI;
            if (angle_y > 2 * M_PI)
                angle_y -= 2 * M_PI;
        }

        // 40 ms = 25 FPS
        vTaskDelay(pdMS_TO_TICKS(40));
    }
}

// ============================================================
// API Pública
// ============================================================

void option_3d_create(void)
{
    if (!display_lock())
        return;

    scr_3d = lv_obj_create(NULL);
    lv_obj_set_style_bg_color(scr_3d, lv_color_black(), 0);
    lv_obj_set_style_bg_opa(scr_3d, LV_OPA_COVER, 0);

    // Crear objetos de línea
    for (int i = 0; i < EDGES_COUNT; i++)
    {
        lines[i] = lv_line_create(scr_3d);
        lv_obj_set_style_line_width(lines[i], 1, 0);
        lv_obj_set_style_line_color(lines[i], lv_color_white(), 0);
        lv_obj_set_style_line_rounded(lines[i], false, 0);
    }

    display_unlock();

    ESP_LOGI(TAG, "Pantalla 3D creada con %d lineas", EDGES_COUNT);

    if (render_task_handle == NULL)
    {
        xTaskCreate(task_3d_render, "render_3d", 4096, NULL, 5, &render_task_handle);
    }
}

void option_3d_show(void)
{
    if (!display_lock())
        return;
    if (scr_3d)
        lv_screen_load(scr_3d);
    display_unlock();
}

void option_3d_set_active(bool active)
{
    is_active = active;
    ESP_LOGI(TAG, "Render 3D %s", active ? "ACTIVO" : "PAUSADO");
}