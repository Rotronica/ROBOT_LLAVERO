#include <stdint.h>
#include "robot_life.h"
#include "eyes_ui.h"
#include "robot_sleep.h"
#include "app_fsm.h"     // Para app_fsm_force_eyes_state()
#include "robot_audio.h" // Para reproducir efectos de sonido
#include "robot_network.h"
#include "robot_settings_nvs.h"

#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/timers.h"

static const char *TAG = "ROBOT_LIFE";

/* ============================================================
 * CONFIGURACIÓN DE TIEMPOS (MODO TAMAGOTCHI)
 * ============================================================
 * Todos los tiempos están en milisegundos (ms).
 *
 * - TIME_TO_SAD_MS: Tiempo de inactividad antes de ponerse triste.
 *   (Para pruebas: 15000 = 15s. Para producción: 900000 = 15 min).
 * - TIME_TO_SLEEP_MS: Tiempo extra que pasa triste antes de dormirse solo.
 * - HAPPY_HOLD_MS: Duración del estado HAPPY/LOVE antes de volver a NEUTRAL.
 * - CARESS_LOVE_THRESHOLD: Toques necesarios para activar estado LOVE.
 * - CARESS_SLEEP_THRESHOLD: Toques para ordenar dormir manualmente.
 * - WAKEUP_DEBOUNCE_MS: Tiempo de bloqueo de entrada al despertar.
 * - SLEEP_VISUAL_DELAY_MS: Tiempo que se muestra la animación de dormir
 *   antes de apagar la pantalla y entrar en Light Sleep.
 * ============================================================ */
#define TIME_TO_SAD_MS 15000
#define TIME_TO_SLEEP_MS 15000
#define HAPPY_HOLD_MS 3000
#define CARESS_LOVE_THRESHOLD 4 // se Le acaricia 3 veces y en la cuarta caricia se pone feliz extasiado
#define CARESS_SLEEP_THRESHOLD 5
#define WAKEUP_DEBOUNCE_MS 500
#define SLEEP_VISUAL_DELAY_MS 3000

/* ============================================================
 * ESTADO INTERNO DEL MÓDULO
 * ============================================================
 * - caress_count: Contador de toques consecutivos.
 * - is_asleep: Bandera para ignorar eventos mientras duerme.
 * - ignore_input: Bandera para ignorar toques al despertar.
 * - is_paused: Bandera para pausar la lógica (ej. al estar en menú).
 * ============================================================ */
static uint8_t caress_count = 0;
static bool is_asleep = false;
static bool ignore_input = false;
static bool is_paused = false;

/* Manejadores de los timers de software de FreeRTOS */
static TimerHandle_t tamagotchi_timer = NULL;
static TimerHandle_t caress_timer = NULL;
static TimerHandle_t wakeup_debounce_timer = NULL;
static TimerHandle_t sleep_delay_timer = NULL;

/* Prototipo de la función interna que inicia la secuencia de sueño */
static void enter_sleep_sequence(void);

/* Función definida en main.c para bloquear el botón durante el despertar */
extern void main_set_waking_up(bool waking_up);

/* ============================================================
 * CALLBACKS DE TIMERS AUXILIARES
 * ============================================================ */

/**
 * @brief Callback que se ejecuta tras el tiempo de debounce al despertar.
 * Vuelve a habilitar la aceptación de toques.
 */
static void wakeup_debounce_cb(TimerHandle_t xTimer)
{
    ignore_input = false;
    ESP_LOGI(TAG, "Debounce terminado. Aceptando toques.");
}

/**
 * @brief Callback que se ejecuta después de que la animación de dormir
 * se haya mostrado en pantalla. Inicia el apagado y el Light Sleep.
 */
static void sleep_delay_cb(TimerHandle_t xTimer)
{
    ESP_LOGI(TAG, "Animación de sueño terminada. Apagando y durmiendo...");
    enter_sleep_sequence();
}

/* ============================================================
 * CALLBACKS DE TIMERS PRINCIPALES
 * ============================================================ */

/**
 * @brief Timer de inactividad (Tamagotchi).
 *
 * - Si el robot está NEUTRAL/FELIZ y pasa el tiempo, se pone TRISTE.
 * - Si ya está TRISTE y pasa el tiempo extra, se duerme automáticamente.
 */
static void tamagotchi_timer_cb(TimerHandle_t xTimer)
{
    if (is_asleep || is_paused)
        return;

    if (eyes_ui_get_state() == EYES_STATE_SAD)
    {
        ESP_LOGI(TAG, "Mucho tiempo sin cariño. Durmiendo automáticamente...");
        eyes_ui_set_state(EYES_STATE_SLEEP);

        // Sonido de ronquido al dormirse
        robot_audio_play_effect(EFFECT_SLEEP);

        is_asleep = true;
        if (sleep_delay_timer)
            xTimerStart(sleep_delay_timer, 0);
    }
    else
    {
        ESP_LOGI(TAG, "Nadie me acaricia. Me pongo triste.");
        eyes_ui_set_state(EYES_STATE_SAD);

        // Sonido de llanto al ponerse triste
        robot_audio_play_effect(EFFECT_CRY);

        // Reconfigurar timer para el tiempo extra de sueño
        xTimerChangePeriod(tamagotchi_timer, pdMS_TO_TICKS(TIME_TO_SLEEP_MS), 0);
        xTimerReset(tamagotchi_timer, 0);
    }
}

/**
 * @brief Timer que devuelve al estado NEUTRAL tras una caricia.
 * Se ejecuta después de HAPPY_HOLD_MS sin nuevas caricias.
 */
static void caress_timeout_cb(TimerHandle_t xTimer)
{
    caress_count = 0;
    if (!is_asleep && !is_paused)
    {
        if (eyes_ui_get_state() != EYES_STATE_SAD)
        {
            eyes_ui_set_state(EYES_STATE_NEUTRAL);
            robot_audio_play_effect(EFFECT_NEUTRAL);
        }
    }
}

/**
 * @brief Reinicia el timer de inactividad a su valor inicial.
 */
static void reset_tamagotchi_timer(void)
{
    if (tamagotchi_timer != NULL)
    {
        xTimerChangePeriod(tamagotchi_timer, pdMS_TO_TICKS(TIME_TO_SAD_MS), 0);
        xTimerReset(tamagotchi_timer, 0);
    }
}

/* ============================================================
 * CALLBACK DE PROXIMIDAD (Modo Encuentro)
 * ============================================================ */
static void on_proximity_change(proximity_phase_t phase)
{
    if (is_asleep || is_paused)
        return;
    if (!robot_settings_nvs_get(SETTINGS_KEY_ENCOUNTER))
        return;

    switch (phase)
    {
    case PROXIMITY_PHASE_SOLO:
        eyes_ui_set_state(EYES_STATE_NEUTRAL);
        break;
    case PROXIMITY_PHASE_FAR:
        eyes_ui_set_state(EYES_STATE_CURIOUS);
        robot_audio_play_effect(EFFECT_HAPPY_1);
        break;
    case PROXIMITY_PHASE_MEDIUM:
        eyes_ui_set_state(EYES_STATE_HAPPY);
        robot_audio_play_effect(EFFECT_HAPPY_2);
        break;
    case PROXIMITY_PHASE_NEAR:
        eyes_ui_set_state(EYES_STATE_DIZZY);
        robot_audio_play_effect(EFFECT_DIZZY);
        break;
    case PROXIMITY_PHASE_FOUND:
        eyes_ui_set_state(EYES_STATE_LOVE);
        robot_audio_play_effect(EFFECT_LOVE);
        robot_audio_play_diablada(0);
        break;
    }
}

/* ============================================================
 * SECUENCIA DE SUEÑO
 * ============================================================ */

/**
 * @brief Inicia el proceso completo de dormir y despertar.
 *
 * Secuencia:
 * 1. Bloquea el botón para evitar eventos falsos.
 * 2. Duerme (robot_sleep_enter bloquea hasta despertar).
 * 3. Al despertar, fuerza estado a ojos y reproduce sonido.
 * 4. Desbloquea el botón tras un delay.
 * 5. Restaura los timers y el estado de vida.
 */
static void enter_sleep_sequence(void)
{
    ESP_LOGI(TAG, "Iniciando secuencia de sueño...");

    // 1. Bloquear botón ANTES de dormir
    main_set_waking_up(true);

    // 2. Dormir (bloquea hasta que se pulse el botón)
    robot_sleep_enter(NULL);

    // 3. Al despertar, forzar estado a ojos
    ESP_LOGI(TAG, "Despertando, forzando estado a OJOS");
    app_fsm_force_eyes_state();

    // --- SONIDO AL DESPERTAR ---
    robot_audio_play_effect(EFFECT_WAKEUP);

    // 4. Desbloquear botón tras un breve delay para estabilizar
    vTaskDelay(pdMS_TO_TICKS(500));
    main_set_waking_up(false);

    // 5. Restaurar estado de vida
    is_asleep = false;
    caress_count = 0;
    eyes_ui_set_state(EYES_STATE_NEUTRAL);
    ignore_input = true;
    if (wakeup_debounce_timer)
        xTimerStart(wakeup_debounce_timer, 0);
    reset_tamagotchi_timer();
}

/* ============================================================
 * API PÚBLICA
 * ============================================================ */

/**
 * @brief Inicializa los timers y el estado de vida del robot.
 * Llamar una sola vez tras eyes_ui_create().
 */
void robot_life_init(void)
{
    tamagotchi_timer = xTimerCreate("tama_timer", pdMS_TO_TICKS(TIME_TO_SAD_MS), pdFALSE, (void *)0, tamagotchi_timer_cb);
    caress_timer = xTimerCreate("caress_timer", pdMS_TO_TICKS(HAPPY_HOLD_MS), pdFALSE, (void *)0, caress_timeout_cb);
    wakeup_debounce_timer = xTimerCreate("wakeup_debounce", pdMS_TO_TICKS(WAKEUP_DEBOUNCE_MS), pdFALSE, (void *)0, wakeup_debounce_cb);
    sleep_delay_timer = xTimerCreate("sleep_delay", pdMS_TO_TICKS(SLEEP_VISUAL_DELAY_MS), pdFALSE, (void *)0, sleep_delay_cb);

    caress_count = 0;
    is_asleep = false;
    ignore_input = false;
    is_paused = false;

    reset_tamagotchi_timer();
    robot_network_set_proximity_cb(on_proximity_change);

    ESP_LOGI(TAG, "Lógica de vida iniciada.");
}

/**
 * @brief Procesa una caricia (toque corto) en la pantalla de ojos.
 *
 * @return true si la caricia fue aceptada, false si fue ignorada.
 */
bool robot_life_process_caress(void)
{
    if (ignore_input || is_asleep || is_paused)
        return false;

    caress_count++;
    ESP_LOGI(TAG, "Caricia. Total: %d", caress_count);

    // Caso 1: Orden manual de dormir
    if (caress_count >= CARESS_SLEEP_THRESHOLD)
    {
        ESP_LOGI(TAG, "Orden de dormir (5 toques).");
        eyes_ui_set_state(EYES_STATE_SLEEP);
        is_asleep = true;
        xTimerStop(tamagotchi_timer, 0);
        xTimerStop(caress_timer, 0);
        if (sleep_delay_timer)
            xTimerStart(sleep_delay_timer, 0);

        robot_audio_play_effect(EFFECT_SLEEP);
        return true;
    }

    // Caso 2: Estado de ánimo (AMOR o FELIZ)
    if (caress_count >= CARESS_LOVE_THRESHOLD)
    {
        eyes_ui_set_state(EYES_STATE_LOVE);
        robot_audio_play_effect(EFFECT_LOVE);
    }
    else
    {
        eyes_ui_set_state(EYES_STATE_HAPPY);
        // Progresión de sonido según la caricia
        switch (caress_count)
        {
        case 1:
            robot_audio_play_effect(EFFECT_HAPPY_1);
            break;
        case 2:
            robot_audio_play_effect(EFFECT_HAPPY_2);
            break;
        default:
            robot_audio_play_effect(EFFECT_HAPPY_3);
            break;
        }
    }

    reset_tamagotchi_timer();
    if (caress_timer)
        xTimerReset(caress_timer, 0);
    return true;
}

/**
 * @brief Pausa la lógica de vida (útil al entrar al menú o al 3D).
 */
void robot_life_pause(void)
{
    is_paused = true;
    xTimerStop(tamagotchi_timer, 0);
    xTimerStop(caress_timer, 0);
    // NUEVO: reiniciar contador de caricias al pausar
    caress_count = 0;
    ESP_LOGI(TAG, "Lógica de vida pausada. Caricias reseteadas.");
}

/**
 * @brief Reanuda la lógica de vida (útil al volver a los ojos).
 */
void robot_life_resume(void)
{
    is_paused = false;
    reset_tamagotchi_timer();
}

/**
 * @brief Fuerza el estado de vida a NEUTRAL (útil al despertar o salir del menú).
 */
void robot_life_wakeup(void)
{
    eyes_ui_set_state(EYES_STATE_NEUTRAL);
    // NUEVO: reiniciar contador de caricias al volver a los ojos
    caress_count = 0;
    reset_tamagotchi_timer();
    ESP_LOGI(TAG, "Lógica de vida despertada. Caricias reseteadas.");
}
