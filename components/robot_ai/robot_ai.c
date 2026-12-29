/**
 * @file robot_ai.c
 * @brief Cerebro evolutivo de Ignacio con banco de expresiones cortas de lectura rápida,
 *        selector anti-repetición estilo micro-gestos, prosodia vocal R2-D2/M-O y
 *        consolidación de hábitos diarios en 48 bytes de NVS.
 *
 * REGLAS DE LEGIBILIDAD EN OLED (`91x15 px` en franja amarilla, LVGL Montserrat 12):
 * - Cada intervención muestra UNA sola idea corta (`<= 20 caracteres` efectivos) para
 *   lectura rápida sin cortes abruptos.
 * - Usa únicamente ASCII estándar (sin `¡`, `¿`, `ñ` ni tildes) para evitar cuadros `[]`.
 * - Garantiza que dos intervenciones consecutivas del mismo contexto nunca repitan frase.
 *
 * ARQUITECTURA DE AUDIO INTEGRADA:
 * - Nivel 1 (Cachorro): Sin texto en pantalla; balbucea con prosodia aguda R2-D2/M-O
 *   (`robot_audio_speak_r2d2(NULL, 1)`) o emite gruñido (`EFFECT_ANGRY`) de noche.
 * - Niveles 2 al 4: Muestra texto evolutivo (con nombre del dueño desde Nivel 3) y
 *   acompaña con prosodia dinámica R2-D2/M-O o efectos específicos de alarma/protesta,
 *   evitando pisar los efectos musicales propios de las caricias (`HAPPY`, `LOVE`, `DIZZY`).
 */

#include "robot_ai.h"
#include "robot_time.h"
#include "robot_audio.h"
#include "web_portal.h"
#include "nvs.h"
#include "esp_random.h"
#include "esp_log.h"

#include <string.h>
#include <stdio.h>
#include <time.h>

static const char *TAG = "ROBOT_AI";

/* ============================================================================
 * CONSTANTES DE PERSISTENCIA NVS (48 BYTES EXACTOS)
 * ============================================================================ */
#define NVS_AI_NS          "ignacio_ai"
#define NVS_AI_KEY_BLOB    "brain_v1"
#define BRAIN_MAGIC        0x49474E31UL  /**< Firma 'IGN1' para validar integridad */
#define AUTOSAVE_PERIOD_S  600           /**< Autoguardado cada 10 minutos */
#define MAX_SPEECH_CTX     12            /**< Número total de contextos `ai_speech_context_t` */

typedef struct __attribute__((packed))
{
    uint32_t magic;
    uint32_t total_awake_mins;
    uint32_t last_seen_epoch;
    uint16_t bond_score;
    uint16_t last_decay_yday;
    uint8_t hourly_habit[24];
    uint8_t touch_speed_ema;
    uint8_t reserved[7];
} ignacio_brain_t;

_Static_assert(sizeof(ignacio_brain_t) == 48, "ignacio_brain_t debe medir 48 bytes");

static ignacio_brain_t brain;
static uint8_t today_activity[24] = {0};
static bool brain_dirty = false;
static uint32_t secs_since_save = 0;

/** @brief Índice de la última frase emitida por contexto (`0xFF` = sin historial). */
static uint8_t last_idx_per_ctx[MAX_SPEECH_CTX] = {
    0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
    0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF
};

/* ============================================================================
 * BANCO DE EXPRESIONES CORTAS (ASCII PURO, 1 IDEA POR INTERVENCIÓN)
 * ============================================================================ */

static const char *phrases_happy[] = {
    "Que bien!",
    "Me gusta!",
    "Estoy feliz!",
    "Genial!",
    "Mas mimos!",
    "Que agradable!"
};

static const char *phrases_happy_owner[] = {
    "Que bien, %s!",
    "Gracias, %s!",
    "Genial, %s!",
    "Me alegra, %s!"
};

static const char *phrases_love[] = {
    "Te quiero!",
    "Eres genial!",
    "Mi favorito!",
    "Que carinio!"
};

static const char *phrases_love_owner[] = {
    "Te quiero, %s!",
    "Mi amigo %s!",
    "Grande, %s!",
    "Que bien, %s!"
};

static const char *phrases_idle[] = {
    "Todo bien...",
    "Observando...",
    "Que calma...",
    "Aqui estoy...",
    "Explorando...",
    "Atento..."
};

static const char *phrases_sleepy[] = {
    "Que suenio...",
    "A dormir...",
    "Bostezando...",
    "Tengo suenio...",
    "Zzz... Zzz..."
};

static const char *phrases_angry[] = {
    "Tengo suenio!",
    "Shh... tarde!",
    "Deja dormir!",
    "Que suenio!"
};

static const char *phrases_dizzy[] = {
    "Me mareo!",
    "Da vueltas!",
    "Cosquillas!",
    "Jajaja para!"
};

static const char *phrases_band[] = {
    "A bailar!",
    "Que ritmo!",
    "Viva la fiesta!",
    "Suena bien!"
};

#define ARR_LEN(a) (sizeof(a) / sizeof((a)[0]))

/**
 * @brief Selecciona un índice pseudoaleatorio garantizando no repetir el anterior.
 */
static uint8_t pick_non_repeating(uint8_t count, uint8_t *last_idx)
{
    if (count <= 1)
        return 0;

    uint8_t idx = (uint8_t)(esp_random() % count);
    if (idx == *last_idx)
        idx = (uint8_t)((idx + 1) % count);

    *last_idx = idx;
    return idx;
}

/* ============================================================================
 * PERSISTENCIA NVS Y PODA EXPONENCIAL DE HÁBITOS DIARIOS
 * ============================================================================ */

static void save_brain_to_nvs(void)
{
    nvs_handle_t h;
    if (nvs_open(NVS_AI_NS, NVS_READWRITE, &h) == ESP_OK)
    {
        nvs_set_blob(h, NVS_AI_KEY_BLOB, &brain, sizeof(brain));
        nvs_commit(h);
        nvs_close(h);
        brain_dirty = false;
        secs_since_save = 0;
    }
}

static void consolidate_daily_routines(int current_yday)
{
    if (brain.last_decay_yday == (uint16_t)current_yday)
        return;

    for (int h = 0; h < 24; h++)
    {
        uint32_t decayed = ((uint32_t)brain.hourly_habit[h] * 85U) / 100U;
        uint32_t updated = decayed + (uint32_t)today_activity[h] * 4U;
        brain.hourly_habit[h] = (updated > 100U) ? 100U : (uint8_t)updated;
        today_activity[h] = 0;
    }

    /* Leve decaimiento diario si no hubo interacción, manteniendo piso mínimo */
    if (brain.bond_score > 50)
        brain.bond_score -= 3;

    brain.last_decay_yday = (uint16_t)current_yday;
    brain_dirty = true;
}

/* ============================================================================
 * API PÚBLICA DE CEREBRO EVOLUTIVO Y LENGUAJE
 * ============================================================================ */

void robot_ai_init(void)
{
    memset(&brain, 0, sizeof(brain));
    brain.magic = BRAIN_MAGIC;
    brain.bond_score = 40;
    brain.touch_speed_ema = 50;

    nvs_handle_t h;
    if (nvs_open(NVS_AI_NS, NVS_READONLY, &h) == ESP_OK)
    {
        size_t sz = sizeof(brain);
        ignacio_brain_t loaded;
        if (nvs_get_blob(h, NVS_AI_KEY_BLOB, &loaded, &sz) == ESP_OK && loaded.magic == BRAIN_MAGIC)
            brain = loaded;
        nvs_close(h);
    }

    struct tm ti;
    if (robot_time_get_local(&ti))
    {
        consolidate_daily_routines(ti.tm_yday);

        if (robot_ai_is_night_sleep_hours())
        {
            eyes_ui_set_state(EYES_STATE_ANGRY);
            /* `robot_ai_speak` dispara `EFFECT_ANGRY` y la frase de protesta */
            robot_ai_speak(AI_CONTEXT_ANGRY_NIGHT, 3500);
        }
        else if (brain.last_seen_epoch > 1700000000)
        {
            time_t now = time(NULL);
            if (now > (time_t)brain.last_seen_epoch &&
                ((now - (time_t)brain.last_seen_epoch) / 3600) >= 6)
            {
                eyes_ui_set_state(EYES_STATE_EXCITED);
                robot_ai_speak(AI_CONTEXT_GREETING_BACK, 4000);
            }
        }
        brain.last_seen_epoch = (uint32_t)time(NULL);
        brain_dirty = true;
    }

    ESP_LOGI(TAG, "Cerebro Ignacio listo -> Nivel %u (Bond=%u)",
             robot_ai_get_level(), brain.bond_score);
}

void robot_ai_record_interaction(uint8_t bond_gain, bool fast_tap)
{
    uint32_t next_bond = (uint32_t)brain.bond_score + bond_gain;
    brain.bond_score = (next_bond > 1000U) ? 1000U : (uint16_t)next_bond;

    uint8_t sample = fast_tap ? 90 : 20;
    brain.touch_speed_ema = (uint8_t)(((uint16_t)brain.touch_speed_ema * 7U + sample) / 8U);

    struct tm ti;
    if (robot_time_get_local(&ti))
    {
        consolidate_daily_routines(ti.tm_yday);
        if (today_activity[ti.tm_hour] < 25)
            today_activity[ti.tm_hour]++;
        brain.last_seen_epoch = (uint32_t)time(NULL);
    }

    brain_dirty = true;
}

void robot_ai_record_band_session(void)
{
    robot_ai_record_interaction(12, false);
}

void robot_ai_periodic_tick(void)
{
    brain.total_awake_mins++;
    secs_since_save += 30;

    struct tm ti;
    if (robot_time_get_local(&ti))
    {
        consolidate_daily_routines(ti.tm_yday);
        brain.last_seen_epoch = (uint32_t)time(NULL);
    }

    if (brain_dirty && secs_since_save >= AUTOSAVE_PERIOD_S)
        save_brain_to_nvs();
}

void robot_ai_flush_memory(void)
{
    if (brain_dirty)
        save_brain_to_nvs();
}

uint8_t robot_ai_get_level(void)
{
    if (brain.bond_score >= 650) return 4;
    if (brain.bond_score >= 350) return 3;
    if (brain.bond_score >= 140) return 2;
    return 1;
}

void robot_ai_get_stats(uint16_t *out_bond, uint32_t *out_awake_mins, uint8_t *out_level)
{
    if (out_bond)       *out_bond = brain.bond_score;
    if (out_awake_mins) *out_awake_mins = brain.total_awake_mins;
    if (out_level)      *out_level = robot_ai_get_level();
}

void robot_ai_set_bond_for_test(uint16_t new_bond)
{
    brain.bond_score = (new_bond > 1000U) ? 1000U : new_bond;
    save_brain_to_nvs();
}

bool robot_ai_is_night_sleep_hours(void)
{
    struct tm ti;
    if (!robot_time_get_local(&ti))
        return false;

    uint16_t sleep_m = 22 * 60 + 30;
    uint16_t wake_m  = 7 * 60;
    web_portal_get_sleep_schedule(&sleep_m, &wake_m);

    uint16_t now_m = (uint16_t)(ti.tm_hour * 60 + ti.tm_min);
    if (sleep_m > wake_m)
        return (now_m >= sleep_m || now_m < wake_m);
    return (now_m >= sleep_m && now_m < wake_m);
}

bool robot_ai_is_fireworks_festival(void)
{
    struct tm ti;
    if (!robot_time_get_local(&ti))
        return false;
    return (ti.tm_mon == 5 && (ti.tm_mday == 23 || ti.tm_mday == 24));
}

eyes_state_t robot_ai_choose_autonomous_mood(void)
{
    struct tm ti;
    if (robot_time_get_local(&ti) && brain.hourly_habit[ti.tm_hour] >= 25)
        return ((esp_random() % 100) < 70) ? EYES_STATE_CURIOUS : EYES_STATE_HAPPY;

    return ((esp_random() % 100) < 60) ? EYES_STATE_CURIOUS : EYES_STATE_NEUTRAL;
}

void robot_ai_speak(ai_speech_context_t ctx, uint32_t duration_ms)
{
    uint8_t lvl = robot_ai_get_level();
    bool is_study_ctx = (ctx == AI_CONTEXT_STUDY_START ||
                         ctx == AI_CONTEXT_STUDY_EYE20 ||
                         ctx == AI_CONTEXT_STUDY_DONE);

    /* ------------------------------------------------------------------------
     * 1. MODO CACHORRO (NIVEL 1):
     *    No muestra texto en pantalla (salvo alertas útiles de Estudio/Pomodoro),
     *    pero sí emite balbuceos agudos R2-D2/M-O o gruñido nocturno.
     * ------------------------------------------------------------------------ */
    if (lvl <= 1 && !is_study_ctx)
    {
        if (ctx == AI_CONTEXT_ANGRY_NIGHT)
        {
            robot_audio_play_effect(EFFECT_ANGRY);
        }
        else if (ctx == AI_CONTEXT_GREETING_BACK || ctx == AI_CONTEXT_IDLE_EXPLORE)
        {
            robot_audio_speak_r2d2(NULL, lvl);
        }
        return;
    }

    /* ------------------------------------------------------------------------
     * 2. CONSTRUCCIÓN DE TEXTO EVOLUTIVO (NIVELES 2 AL 4 Y MODO ESTUDIO)
     * ------------------------------------------------------------------------ */
    char owner[16] = {0};
    web_portal_get_owner_name(owner, sizeof(owner));
    bool use_owner = (owner[0] != '\0' && lvl >= 3);

    char msg[48] = {0};
    uint8_t *hist = &last_idx_per_ctx[(ctx < MAX_SPEECH_CTX) ? ctx : 0];

    switch (ctx)
    {
    case AI_CONTEXT_GREETING_BACK:
        if (use_owner)
            snprintf(msg, sizeof(msg), "Volviste, %s!   ", owner);
        else
            snprintf(msg, sizeof(msg), "Hola de nuevo!");
        break;

    case AI_CONTEXT_CARESS_HAPPY:
        if (use_owner && (esp_random() % 100) < 55)
        {
            uint8_t i = pick_non_repeating(ARR_LEN(phrases_happy_owner), hist);
            snprintf(msg, sizeof(msg), phrases_happy_owner[i], owner);
            strcat(msg, "   ");
        }
        else
        {
            uint8_t i = pick_non_repeating(ARR_LEN(phrases_happy), hist);
            snprintf(msg, sizeof(msg), "%s", phrases_happy[i]);
        }
        break;

    case AI_CONTEXT_CARESS_LOVE:
        if (use_owner && (esp_random() % 100) < 65)
        {
            uint8_t i = pick_non_repeating(ARR_LEN(phrases_love_owner), hist);
            snprintf(msg, sizeof(msg), phrases_love_owner[i], owner);
            strcat(msg, "   ");
        }
        else
        {
            uint8_t i = pick_non_repeating(ARR_LEN(phrases_love), hist);
            snprintf(msg, sizeof(msg), "%s", phrases_love[i]);
        }
        break;

    case AI_CONTEXT_DIZZY_TICKLES:
    {
        uint8_t i = pick_non_repeating(ARR_LEN(phrases_dizzy), hist);
        snprintf(msg, sizeof(msg), "%s", phrases_dizzy[i]);
        break;
    }

    case AI_CONTEXT_ANGRY_NIGHT:
    {
        uint8_t i = pick_non_repeating(ARR_LEN(phrases_angry), hist);
        snprintf(msg, sizeof(msg), "%s", phrases_angry[i]);
        break;
    }

    case AI_CONTEXT_SLEEPY:
    {
        uint8_t i = pick_non_repeating(ARR_LEN(phrases_sleepy), hist);
        snprintf(msg, sizeof(msg), "%s", phrases_sleepy[i]);
        break;
    }

    case AI_CONTEXT_BAND_MEET:
    {
        uint8_t i = pick_non_repeating(ARR_LEN(phrases_band), hist);
        snprintf(msg, sizeof(msg), "%s", phrases_band[i]);
        break;
    }

    case AI_CONTEXT_STUDY_START:
        snprintf(msg, sizeof(msg), use_owner ? "Enfoque, %s!   " : "Modo Enfoque!", owner);
        break;

    case AI_CONTEXT_STUDY_EYE20:
        snprintf(msg, sizeof(msg), use_owner ? "%s, mira lejos   " : "Mira lejos 20s", owner);
        break;

    case AI_CONTEXT_STUDY_DONE:
        snprintf(msg, sizeof(msg), use_owner ? "Bien hecho, %s!   " : "Tiempo listo!", owner);
        break;

    default:
    {
        uint8_t i = pick_non_repeating(ARR_LEN(phrases_idle), hist);
        snprintf(msg, sizeof(msg), "%s", phrases_idle[i]);
        break;
    }
    }

    eyes_ui_say(msg, duration_ms);

    /* ------------------------------------------------------------------------
     * 3. ACOPLAMIENTO DE AUDIO CONTEXTUAL (SIN SOLAPAR EFECTOS DE CARICIA)
     * ------------------------------------------------------------------------ */
    switch (ctx)
    {
    case AI_CONTEXT_ANGRY_NIGHT:
        robot_audio_play_effect(EFFECT_ANGRY);
        break;

    case AI_CONTEXT_STUDY_EYE20:
        robot_audio_play_effect(EFFECT_EYE20_CHIME);
        break;

    case AI_CONTEXT_STUDY_DONE:
        robot_audio_play_effect(EFFECT_STUDY_ALARM);
        break;

    case AI_CONTEXT_GREETING_BACK:
    case AI_CONTEXT_IDLE_EXPLORE:
    case AI_CONTEXT_STUDY_START:
        robot_audio_speak_r2d2(msg, lvl);
        break;

    case AI_CONTEXT_SLEEPY:
        /* En reposo nocturno/diurno solo habla con R2-D2 si aún no arrancó el ronquido */
         robot_audio_speak_r2d2(msg, lvl);

    default:
        /* CARESS_HAPPY, CARESS_LOVE, DIZZY_TICKLES y BAND_MEET ya disparan su
         * propio efecto musical o canción desde `robot_life.c`. */
        break;
    }
}
