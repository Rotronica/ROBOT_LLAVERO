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
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"

#include <string.h>
#include <stdio.h>
#include <time.h>

static const char *TAG = "ROBOT_AI";

/* ============================================================================
 * CONSTANTES DE PERSISTENCIA NVS (48 BYTES EXACTOS)
 * ============================================================================ */
#define NVS_AI_NS          "ignacio_ai"
#define NVS_AI_KEY_BLOB    "brain_v1"
#define BRAIN_MAGIC        0x49474E32UL  /**< Firma 'IGN2'; conserva compatibilidad binaria de 48 bytes */
#define BRAIN_MAGIC_V1     0x49474E31UL  /**< Firma heredada aceptada para migración desde IGN1 */
#define AUTOSAVE_PERIOD_S  600           /**< Autoguardado cada 10 minutos */
#define MAX_SPEECH_CTX     16            /**< Número total de contextos `ai_speech_context_t` */

typedef struct __attribute__((packed))
{
    uint32_t magic;
    uint32_t total_awake_mins;
    uint32_t last_seen_epoch;
    uint16_t bond_score;
    uint16_t last_decay_yday;
    uint8_t hourly_habit[24];
    uint8_t touch_speed_ema;
    uint8_t streak_days;
    uint8_t study_sessions;
    uint8_t band_sessions;
    uint8_t milestone_flags;
    uint16_t last_interaction_yday;
    uint8_t reserved[1];
} ignacio_brain_t;

_Static_assert(sizeof(ignacio_brain_t) == 48, "ignacio_brain_t debe medir 48 bytes");

static ignacio_brain_t brain;
static SemaphoreHandle_t brain_mutex = NULL;
static uint8_t today_activity[24] = {0};
static bool brain_dirty = false;
static uint32_t secs_since_save = 0;
static int64_t last_valid_bond_us = 0;
static uint8_t last_slot_a = 0xFF;
static uint8_t last_slot_b = 0xFF;
static portMUX_TYPE phrase_mux = portMUX_INITIALIZER_UNLOCKED;

#define MILESTONE_FIRST_LINK 0x01U
#define MILESTONE_VETERAN 0x02U
#define BOND_GAIN_COOLDOWN_US 15000000LL

/** @brief Índice de la última frase emitida por contexto (`0xFF` = sin historial). */
static uint8_t last_idx_per_ctx[MAX_SPEECH_CTX] = {
    0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
    0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
    0xFF, 0xFF, 0xFF, 0xFF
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
    "Viva Oruro!",
    "Suena la banda!",
    "Hola colega!"
};

/* Plantillas en Flash para el idioma combinatorio, siempre ASCII para OLED. */
static const char *slot_openers[] = {"Siempre", "Justo ahora", "Otra vez"};
static const char *slot_cores[] = {"nos vemos a esta hora", "te estaba esperando", "llego nuestra hora"};
static const char *phrases_wakeup_day[] = {"Que me perdi?", "Ya desperte!", "Listo para jugar!"};
static const char *phrases_wakeup_night[] = {"Que suenio... que paso?", "Mmm... tarde, a dormir...", "Aun es de noche..."};

#define ARR_LEN(a) (sizeof(a) / sizeof((a)[0]))

/**
 * @brief Selecciona un índice pseudoaleatorio garantizando no repetir el anterior.
 */
static uint8_t pick_non_repeating(uint8_t count, uint8_t *last_idx)
{
    if (count <= 1)
        return 0;

    portENTER_CRITICAL(&phrase_mux);
    uint8_t idx = (uint8_t)(esp_random() % count);
    if (idx == *last_idx)
        idx = (uint8_t)((idx + 1) % count);

    *last_idx = idx;
    portEXIT_CRITICAL(&phrase_mux);
    return idx;
}

/** @brief Ensambla apertura, núcleo y complemento con anti-repetición por ranura. */
static void compose_routine_phrase(char *out, size_t out_size, const char *owner)
{
    uint8_t a = pick_non_repeating((uint8_t)ARR_LEN(slot_openers), &last_slot_a);
    uint8_t b = pick_non_repeating((uint8_t)ARR_LEN(slot_cores), &last_slot_b);
    if (owner && owner[0])
        snprintf(out, out_size, "%s %s, %s!", slot_openers[a], slot_cores[b], owner);
    else
        snprintf(out, out_size, "%s %s!", slot_openers[a], slot_cores[b]);
    size_t len = strlen(out);
    if (len > 14 && len + 3 < out_size)
        strcat(out, "   ");
}

/* ============================================================================
 * PERSISTENCIA NVS Y PODA EXPONENCIAL DE HÁBITOS DIARIOS
 * ============================================================================ */

static void save_brain_to_nvs(void)
{
    ignacio_brain_t snapshot;
    if (brain_mutex)
    {
        xSemaphoreTake(brain_mutex, portMAX_DELAY);
        snapshot = brain;
        xSemaphoreGive(brain_mutex);
    }
    else
    {
        snapshot = brain;
    }

    nvs_handle_t h;
    if (nvs_open(NVS_AI_NS, NVS_READWRITE, &h) == ESP_OK)
    {
        esp_err_t err = nvs_set_blob(h, NVS_AI_KEY_BLOB, &snapshot, sizeof(snapshot));
        if (err == ESP_OK)
            err = nvs_commit(h);
        nvs_close(h);
        if (err == ESP_OK && brain_mutex)
        {
            xSemaphoreTake(brain_mutex, portMAX_DELAY);
            if (memcmp(&brain, &snapshot, sizeof(brain)) == 0)
            {
                brain_dirty = false;
                secs_since_save = 0;
            }
            xSemaphoreGive(brain_mutex);
        }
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
    {
        uint16_t floor = ((brain.milestone_flags & MILESTONE_VETERAN) != 0) ? 700 : 0;
        brain.bond_score = (brain.bond_score > (uint16_t)(floor + 3U))
                               ? (uint16_t)(brain.bond_score - 3U) : floor;
    }

    brain.last_decay_yday = (uint16_t)current_yday;
    brain_dirty = true;
}

/** @brief Convierte la fecha local a un sello diario consecutivo válido entre años. */
static uint16_t local_day_stamp(const struct tm *ti)
{
    int year = ti->tm_year - 100;
    if (year < 0)
        year = 0;
    uint32_t days = (uint32_t)year * 365U + (uint32_t)(year + 3) / 4U +
                    (uint32_t)ti->tm_yday + 1U;
    return (uint16_t)days;
}

/* ============================================================================
 * API PÚBLICA DE CEREBRO EVOLUTIVO Y LENGUAJE
 * ============================================================================ */

void robot_ai_init(void)
{
    if (!brain_mutex)
        brain_mutex = xSemaphoreCreateMutex();
    memset(&brain, 0, sizeof(brain));
    brain.magic = BRAIN_MAGIC;
    brain.bond_score = 40;
    brain.touch_speed_ema = 50;

    nvs_handle_t h;
    if (nvs_open(NVS_AI_NS, NVS_READONLY, &h) == ESP_OK)
    {
        size_t sz = sizeof(brain);
        ignacio_brain_t loaded;
        if (nvs_get_blob(h, NVS_AI_KEY_BLOB, &loaded, &sz) == ESP_OK &&
            sz == sizeof(loaded) && (loaded.magic == BRAIN_MAGIC || loaded.magic == BRAIN_MAGIC_V1))
        {
            brain = loaded;
            brain.magic = BRAIN_MAGIC;
            brain_dirty = (loaded.magic == BRAIN_MAGIC_V1);
            if (loaded.magic == BRAIN_MAGIC_V1)
            {
                brain.streak_days = 0;
                brain.study_sessions = 0;
                brain.band_sessions = 0;
                brain.milestone_flags = 0;
                brain.last_interaction_yday = 0;
                brain.reserved[0] = 0;
            }
        }
        nvs_close(h);
    }

    struct tm ti;
    if (robot_time_get_local(&ti))
    {
        consolidate_daily_routines(local_day_stamp(&ti));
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

    char robot_name[32];
    web_portal_get_robot_name(robot_name, sizeof(robot_name));
    ESP_LOGI(TAG, "Cerebro %s listo -> Nivel %u (Bond=%u)", robot_name,
             robot_ai_get_level(), brain.bond_score);
}

void robot_ai_record_interaction(uint8_t bond_gain, bool fast_tap)
{
    if (brain_mutex)
        xSemaphoreTake(brain_mutex, portMAX_DELAY);
    int64_t now_us = esp_timer_get_time();
    if (bond_gain > 0 && (last_valid_bond_us == 0 ||
                          now_us - last_valid_bond_us >= BOND_GAIN_COOLDOWN_US))
    {
        uint32_t next_bond = (uint32_t)brain.bond_score + bond_gain;
        brain.bond_score = (next_bond > 1000U) ? 1000U : (uint16_t)next_bond;
        last_valid_bond_us = now_us;
        if (brain.bond_score >= 80)
            brain.milestone_flags |= MILESTONE_FIRST_LINK;
        if (brain.bond_score >= 950)
            brain.milestone_flags |= MILESTONE_VETERAN;
    }

    uint8_t sample = fast_tap ? 90 : 20;
    brain.touch_speed_ema = (uint8_t)(((uint16_t)brain.touch_speed_ema * 7U + sample) / 8U);

    struct tm ti;
    if (robot_time_get_local(&ti))
    {
        uint16_t today = local_day_stamp(&ti);
        consolidate_daily_routines(today);
        if (today_activity[ti.tm_hour] < 25)
            today_activity[ti.tm_hour]++;
        if (brain.last_interaction_yday != today)
        {
            uint16_t previous = (today == 1) ? 0 : (uint16_t)(today - 1U);
            brain.streak_days = (brain.last_interaction_yday == previous)
                                    ? (uint8_t)((brain.streak_days < 254) ? brain.streak_days + 1 : 255)
                                    : 1;
            brain.last_interaction_yday = today;
        }
        brain.last_seen_epoch = (uint32_t)time(NULL);
    }

    brain_dirty = true;
    if (brain_mutex)
        xSemaphoreGive(brain_mutex);
}

void robot_ai_record_band_session(void)
{
    robot_ai_record_interaction(12, false);
    if (brain_mutex)
        xSemaphoreTake(brain_mutex, portMAX_DELAY);
    if (brain.band_sessions < 255)
        brain.band_sessions++;
    brain_dirty = true;
    if (brain_mutex)
        xSemaphoreGive(brain_mutex);
}

/** @brief Persiste el hito de un bloque de estudio/trabajo terminado. */
void robot_ai_record_study_session(void)
{
    if (brain_mutex)
        xSemaphoreTake(brain_mutex, portMAX_DELAY);
    if (brain.study_sessions < 255)
        brain.study_sessions++;
    brain_dirty = true;
    if (brain_mutex)
        xSemaphoreGive(brain_mutex);
}

/** @brief Evalúa el promedio EMA de velocidad táctil aprendido por el robot. */
bool robot_ai_is_tender_personality(void)
{
    if (brain_mutex) xSemaphoreTake(brain_mutex, portMAX_DELAY);
    bool tender = brain.touch_speed_ema < 42;
    if (brain_mutex) xSemaphoreGive(brain_mutex);
    return tender;
}

/** @brief Evalúa el EMA de toques rápidos para activar respuestas juguetonas. */
bool robot_ai_is_playful_personality(void)
{
    if (brain_mutex) xSemaphoreTake(brain_mutex, portMAX_DELAY);
    bool playful = brain.touch_speed_ema >= 62;
    if (brain_mutex) xSemaphoreGive(brain_mutex);
    return playful;
}

void robot_ai_periodic_tick(void)
{
    if (brain_mutex)
        xSemaphoreTake(brain_mutex, portMAX_DELAY);
    brain.total_awake_mins++;
    secs_since_save += 30;

    struct tm ti;
    if (robot_time_get_local(&ti))
    {
        consolidate_daily_routines(local_day_stamp(&ti));
        brain.last_seen_epoch = (uint32_t)time(NULL);
    }

    bool should_save = brain_dirty && secs_since_save >= AUTOSAVE_PERIOD_S;
    if (brain_mutex)
        xSemaphoreGive(brain_mutex);
    if (should_save)
        save_brain_to_nvs();
}

void robot_ai_flush_memory(void)
{
    if (brain_mutex)
        xSemaphoreTake(brain_mutex, portMAX_DELAY);
    bool dirty = brain_dirty;
    if (brain_mutex)
        xSemaphoreGive(brain_mutex);
    if (dirty)
        save_brain_to_nvs();
}

uint8_t robot_ai_get_level(void)
{
    if (brain_mutex)
        xSemaphoreTake(brain_mutex, portMAX_DELAY);
    uint16_t bond = brain.bond_score;
    if (brain_mutex)
        xSemaphoreGive(brain_mutex);
    if (bond >= 700) return 4;
    if (bond >= 300) return 3;
    if (bond >= 80) return 2;
    return 1;
}

void robot_ai_get_stats(uint16_t *out_bond, uint32_t *out_awake_mins, uint8_t *out_level)
{
    if (brain_mutex)
        xSemaphoreTake(brain_mutex, portMAX_DELAY);
    uint16_t bond = brain.bond_score;
    uint32_t awake = brain.total_awake_mins;
    if (brain_mutex)
        xSemaphoreGive(brain_mutex);
    if (out_bond) *out_bond = bond;
    if (out_awake_mins) *out_awake_mins = awake;
    if (out_level) *out_level = (bond >= 700) ? 4 : (bond >= 300) ? 3 : (bond >= 80) ? 2 : 1;
}

void robot_ai_set_bond_for_test(uint16_t new_bond)
{
    if (brain_mutex)
        xSemaphoreTake(brain_mutex, portMAX_DELAY);
    brain.bond_score = (new_bond > 1000U) ? 1000U : new_bond;
    if (brain.bond_score >= 80)
        brain.milestone_flags |= MILESTONE_FIRST_LINK;
    if (brain.bond_score >= 950)
        brain.milestone_flags |= MILESTONE_VETERAN;
    brain_dirty = true;
    if (brain_mutex)
        xSemaphoreGive(brain_mutex);
    save_brain_to_nvs();
}

/** @brief Restablece vínculo, hábitos, hitos y enfriamiento de ganancia a valores iniciales. */
void robot_ai_reset_memory(void)
{
    if (brain_mutex)
        xSemaphoreTake(brain_mutex, portMAX_DELAY);
    memset(&brain, 0, sizeof(brain));
    brain.magic = BRAIN_MAGIC;
    brain.bond_score = 40;
    brain.touch_speed_ema = 50;
    memset(today_activity, 0, sizeof(today_activity));
    last_valid_bond_us = 0;
    brain_dirty = true;
    if (brain_mutex)
        xSemaphoreGive(brain_mutex);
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
    uint8_t hour_habit = 0;
    if (robot_time_get_local(&ti))
    {
        if (brain_mutex) xSemaphoreTake(brain_mutex, portMAX_DELAY);
        hour_habit = brain.hourly_habit[ti.tm_hour];
        if (brain_mutex) xSemaphoreGive(brain_mutex);
    }
    if (robot_ai_is_playful_personality() && (esp_random() % 100U) < 38)
        return EYES_STATE_EXCITED;
    if (hour_habit >= 25)
        return ((esp_random() % 100) < 70) ? EYES_STATE_CURIOUS : EYES_STATE_HAPPY;

    return ((esp_random() % 100) < 60) ? EYES_STATE_CURIOUS : EYES_STATE_NEUTRAL;
}

void robot_ai_speak(ai_speech_context_t ctx, uint32_t duration_ms)
{
    uint8_t touch_speed;
    uint8_t band_sessions;
    uint8_t study_sessions;
    uint8_t streak_days;
    uint8_t milestones;
    uint16_t bond_score;
    if (brain_mutex) xSemaphoreTake(brain_mutex, portMAX_DELAY);
    touch_speed = brain.touch_speed_ema;
    band_sessions = brain.band_sessions;
    study_sessions = brain.study_sessions;
    streak_days = brain.streak_days;
    milestones = brain.milestone_flags;
    bond_score = brain.bond_score;
    if (brain_mutex) xSemaphoreGive(brain_mutex);

    uint8_t lvl = robot_ai_get_level();
    bool is_study_ctx = (ctx == AI_CONTEXT_STUDY_START ||
                         ctx == AI_CONTEXT_STUDY_EYE20 ||
                         ctx == AI_CONTEXT_STUDY_DONE);
    bool is_wakeup_ctx = (ctx == AI_CONTEXT_WAKEUP_DAY || ctx == AI_CONTEXT_WAKEUP_NIGHT);
    bool is_encounter_ctx = (ctx == AI_CONTEXT_ENCOUNTER_DETECTED || ctx == AI_CONTEXT_ENCOUNTER_HELLO);

    /* ------------------------------------------------------------------------
     * 1. MODO CACHORRO (NIVEL 1):
     *    No muestra texto en pantalla (salvo alertas útiles de Estudio/Pomodoro),
     *    pero sí emite balbuceos agudos R2-D2/M-O o gruñido nocturno.
     * ------------------------------------------------------------------------ */
    if (lvl <= 1 && !is_study_ctx && !is_wakeup_ctx && !is_encounter_ctx)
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
    bool gentle_personality = touch_speed < 42;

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
        if (use_owner && (esp_random() % 100) < (gentle_personality ? 90 : 65))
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
        if (lvl >= 3 && band_sessions >= 3 && (esp_random() % 100) < 40)
        {
            snprintf(msg, sizeof(msg), "Viva Oruro!   ");
            break;
        }
        uint8_t i = pick_non_repeating(ARR_LEN(phrases_band), hist);
        snprintf(msg, sizeof(msg), "%s", phrases_band[i]);
        break;
    }

    case AI_CONTEXT_STUDY_START:
    {
        focus_config_t cfg;
        web_portal_get_focus_config(&cfg);
        const char *verb = cfg.work_mode ? "A trabajar" : "A estudiar";
        snprintf(msg, sizeof(msg), use_owner ? "%s, %s!   " : "%s!", verb, owner);
        break;
    }

    case AI_CONTEXT_STUDY_EYE20:
        snprintf(msg, sizeof(msg), use_owner ? "%s, mira lejos   " : "Mira lejos 20s", owner);
        break;

    case AI_CONTEXT_STUDY_DONE:
        snprintf(msg, sizeof(msg), use_owner ? "Bien hecho, %s!   " : "Tiempo listo!", owner);
        break;

    case AI_CONTEXT_WAKEUP_DAY:
    {
        if (use_owner && (esp_random() % 2U))
            snprintf(msg, sizeof(msg), "Listo para jugar, %s!   ", owner);
        else
        {
            uint8_t i = pick_non_repeating((uint8_t)ARR_LEN(phrases_wakeup_day), hist);
            snprintf(msg, sizeof(msg), "%s", phrases_wakeup_day[i]);
        }
        break;
    }

    case AI_CONTEXT_WAKEUP_NIGHT:
    {
        struct tm ti = {0};
        if (robot_time_get_local(&ti))
            snprintf(msg, sizeof(msg), "Mmm... %02d:%02d, a dormir...", ti.tm_hour, ti.tm_min);
        else
        {
            uint8_t i = pick_non_repeating((uint8_t)ARR_LEN(phrases_wakeup_night), hist);
            snprintf(msg, sizeof(msg), "%s", phrases_wakeup_night[i]);
        }
        break;
    }

    case AI_CONTEXT_ENCOUNTER_DETECTED:
        snprintf(msg, sizeof(msg), "Senial detectada!");
        break;

    case AI_CONTEXT_ENCOUNTER_HELLO:
        snprintf(msg, sizeof(msg), "Hola colega!");
        break;

    default:
    {
        uint8_t i = pick_non_repeating(ARR_LEN(phrases_idle), hist);
        snprintf(msg, sizeof(msg), "%s", phrases_idle[i]);
        break;
    }

    if (lvl >= 3 && use_owner && ctx == AI_CONTEXT_IDLE_EXPLORE)
    {
        struct tm ti;
        uint8_t hour_habit = 0;
        if (robot_time_get_local(&ti))
        {
            if (brain_mutex) xSemaphoreTake(brain_mutex, portMAX_DELAY);
            hour_habit = brain.hourly_habit[ti.tm_hour];
            if (brain_mutex) xSemaphoreGive(brain_mutex);
        }
        if (hour_habit >= 25 &&
            (esp_random() % 100U) < 40)
            compose_routine_phrase(msg, sizeof(msg), owner);
    }
    else if (lvl >= 3 && use_owner && streak_days >= 7 && ctx == AI_CONTEXT_GREETING_BACK &&
             (esp_random() % 100U) < 35)
    {
        snprintf(msg, sizeof(msg), "Ya %u dias juntos, %s!   ", (unsigned)streak_days, owner);
    }
    else if (lvl >= 3 && use_owner && study_sessions > 0 && ctx == AI_CONTEXT_STUDY_DONE &&
             (esp_random() % 100U) < 35)
    {
        snprintf(msg, sizeof(msg), "Buen equipo, %s!   ", owner);
    }
    else if (lvl >= 3 && use_owner && (milestones & MILESTONE_FIRST_LINK) &&
             ctx == AI_CONTEXT_GREETING_BACK && (esp_random() % 100U) < 25)
    {
        snprintf(msg, sizeof(msg), "Nuestro lazo, %s!   ", owner);
    }
    else if (bond_score >= 950 && use_owner && ctx == AI_CONTEXT_IDLE_EXPLORE &&
             (esp_random() % 100U) < 35)
    {
        snprintf(msg, sizeof(msg), "Orgullo de Oruro, %s!   ", owner);
    }
    else if (lvl >= 3 && band_sessions >= 3 && use_owner && ctx == AI_CONTEXT_BAND_MEET &&
             (esp_random() % 100U) < 30)
    {
        snprintf(msg, sizeof(msg), "Veteranos de banda!   ");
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
    case AI_CONTEXT_WAKEUP_DAY:
    case AI_CONTEXT_WAKEUP_NIGHT:
    case AI_CONTEXT_ENCOUNTER_DETECTED:
    case AI_CONTEXT_ENCOUNTER_HELLO:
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
