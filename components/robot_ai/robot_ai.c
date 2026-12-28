/**
 * @file robot_ai.c
 * @brief Implementación del cerebro evolutivo, consolidación nocturna de rutinas
 *        y generador combinatorio de lenguaje de Ignacio.
 */

#include "robot_ai.h"
#include "robot_time.h"
#include "web_portal.h"
#include "nvs.h"
#include "esp_random.h"
#include "esp_log.h"

#include <string.h>
#include <stdio.h>
#include <time.h>

static const char *TAG = "ROBOT_AI";

#define NVS_AI_NS          "ignacio_ai"
#define NVS_AI_KEY_BLOB    "brain_v1"
#define BRAIN_MAGIC        0x49474E31UL /**< "IGN1" */
#define AUTOSAVE_PERIOD_S  600          /**< Autoguardado cada 10 min si hubo cambios */

/**
 * @brief Estructura fija de 48 bytes persistida en NVS. Nunca crece de tamaño.
 */
typedef struct __attribute__((packed))
{
    uint32_t magic;             /**< Firma de validación (`BRAIN_MAGIC`) */
    uint32_t total_awake_mins;  /**< Minutos totales de vida acumulados */
    uint32_t last_seen_epoch;   /**< Último timestamp Unix registrado contigo */
    uint16_t bond_score;        /**< Vínculo afectivo (`0..1000`) */
    uint16_t last_decay_yday;   /**< Último día del año (`0..365`) donde se podaron hábitos */
    uint8_t hourly_habit[24];   /**< Rutina consolidada de 24 horas (`0..100`) */
    uint8_t touch_speed_ema;    /**< Estilo de toque del dueño (`0`=suave, `100`=rápido) */
    uint8_t reserved[7];        /**< Reservado para expansión futura sin perder progreso */
} ignacio_brain_t;

_Static_assert(sizeof(ignacio_brain_t) == 48, "ignacio_brain_t debe medir exactamente 48 bytes");

static ignacio_brain_t brain;
static uint8_t today_activity[24] = {0}; /**< Memoria a corto plazo de actividad por hora hoy */
static bool brain_dirty = false;
static uint32_t secs_since_save = 0;

/* ============================================================================
 * PERSISTENCIA NVS Y CONSOLIDACIÓN DE MEMORIA (PODA EXPONENCIAL)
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
        ESP_LOGI(TAG, "Memoria consolidada en NVS (Bond=%u, Nivel=%u).",
                 brain.bond_score, robot_ai_get_level());
    }
}

/**
 * @brief Aplica olvido exponencial (`habit = habit * 0.85 + today`) una sola vez por día,
 *        consolidando horarios recurrentes y olvidando eventos aislados.
 */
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

    /* Leve enfriamiento afectivo si pasaron días sin vernos (nunca cae a 0) */
    if (brain.bond_score > 50)
        brain.bond_score -= 3;

    brain.last_decay_yday = (uint16_t)current_yday;
    brain_dirty = true;
}

/* ============================================================================
 * GENERADOR COMBINATORIO DE LENGUAJE Y BALBUCEOS
 * ============================================================================ */

static void build_babble(ai_speech_context_t ctx, char *out, size_t out_size)
{
    static const char *syl_happy[]   = {"Arf", "Yip", "Guau", "Purr", "Wuf"};
    static const char *syl_curious[] = {"Sniff", "Huff", "Bip", "Mmh", "Pip"};
    static const char *syl_angry[]   = {"Grrr", "Hmph", "Brr", "Ruff"};
    static const char *syl_sleep[]   = {"Zzz", "Fiuuu", "Mmmm", "Zzz..."};

    const char **pool = syl_curious;
    size_t count = 5;

    if (ctx == AI_CONTEXT_CARESS_HAPPY || ctx == AI_CONTEXT_CARESS_LOVE || ctx == AI_CONTEXT_GREETING_BACK)
    {
        pool = syl_happy;
        count = 5;
    }
    else if (ctx == AI_CONTEXT_ANGRY_NIGHT || ctx == AI_CONTEXT_DIZZY_TICKLES)
    {
        pool = syl_angry;
        count = 4;
    }
    else if (ctx == AI_CONTEXT_SLEEPY)
    {
        pool = syl_sleep;
        count = 4;
    }

    const char *s1 = pool[esp_random() % count];
    const char *s2 = pool[esp_random() % count];
    snprintf(out, out_size, "%s-%s!", s1, s2);
}

static void build_sentence(ai_speech_context_t ctx, uint8_t level, const char *owner,
                           char *out, size_t out_size)
{
    bool has_owner = (owner && owner[0] != '\0' && level >= 3);

    switch (ctx)
    {
    case AI_CONTEXT_GREETING_BACK:
        if (has_owner)
            snprintf(out, out_size, "¡Volviste, %s!   ", owner);
        else
            snprintf(out, out_size, "¡Que alegria verte!   ");
        break;

    case AI_CONTEXT_CARESS_HAPPY:
        if (level == 2)
            snprintf(out, out_size, "¡Mas mimos!");
        else if (has_owner)
            snprintf(out, out_size, "Que bien, %s   ", owner);
        else
            snprintf(out, out_size, "¡Me gusta eso!");
        break;

    case AI_CONTEXT_CARESS_LOVE:
        if (has_owner)
            snprintf(out, out_size, "Te quiero, %s   ", owner);
        else
            snprintf(out, out_size, "¡Eres el mejor!");
        break;

    case AI_CONTEXT_DIZZY_TICKLES:
        snprintf(out, out_size, "¡Me mareo! jajaja   ");
        break;

    case AI_CONTEXT_ANGRY_NIGHT:
        if (has_owner)
            snprintf(out, out_size, "¡Shh %s, tengo sueno!   ", owner);
        else
            snprintf(out, out_size, "¡Deja dormir!");
        break;

    case AI_CONTEXT_IDLE_EXPLORE:
    {
        struct tm ti;
        bool synced = robot_time_get_local(&ti);
        if (level == 2)
        {
            snprintf(out, out_size, "Observando...");
        }
        else if (synced && ti.tm_hour >= 6 && ti.tm_hour < 12)
        {
            snprintf(out, out_size, has_owner ? "Buenos dias, %s   " : "Buenos dias!", owner);
        }
        else if (synced && ti.tm_hour >= 19)
        {
            snprintf(out, out_size, has_owner ? "Buena noche, %s   " : "Todo tranquilo...", owner);
        }
        else
        {
            snprintf(out, out_size, has_owner ? "Aqui estoy, %s   " : "Explorando...", owner);
        }
        break;
    }

    case AI_CONTEXT_SLEEPY:
        snprintf(out, out_size, "Que sueno... Zzz");
        break;

    case AI_CONTEXT_BAND_MEET:
        snprintf(out, out_size, "¡Viva el Carnaval!   ");
        break;

    case AI_CONTEXT_STUDY_START:
        snprintf(out, out_size, has_owner ? "¡A enfocarnos, %s!   " : "¡Modo Enfoque!", owner);
        break;

    case AI_CONTEXT_STUDY_EYE20:
        snprintf(out, out_size, has_owner ? "%s, mira lejos 20s   " : "Descansa vista 20s", owner);
        break;

    case AI_CONTEXT_STUDY_DONE:
        snprintf(out, out_size, has_owner ? "¡Bien hecho, %s!   " : "¡Tiempo cumplido!", owner);
        break;

    default:
        snprintf(out, out_size, "Hola!");
        break;
    }
}

/* ============================================================================
 * API PÚBLICA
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
        {
            brain = loaded;
        }
        nvs_close(h);
    }

    struct tm ti;
    if (robot_time_get_local(&ti))
    {
        consolidate_daily_routines(ti.tm_yday);

        time_t now = time(NULL);
        if (brain.last_seen_epoch > 1700000000 && now > (time_t)brain.last_seen_epoch)
        {
            uint32_t away_hours = (uint32_t)((now - (time_t)brain.last_seen_epoch) / 3600);
            if (away_hours >= 6)
            {
                ESP_LOGI(TAG, "Estuviste fuera %lu horas -> Reencuentro afectuoso!", (unsigned long)away_hours);
                eyes_ui_set_state(EYES_STATE_EXCITED);
                robot_ai_speak(AI_CONTEXT_GREETING_BACK, 4500);
            }
        }
        brain.last_seen_epoch = (uint32_t)now;
        brain_dirty = true;
    }

    ESP_LOGI(TAG, "Cerebro Ignacio listo -> Nivel %u (Bond=%u, Edad=%lu min)",
             robot_ai_get_level(), brain.bond_score, (unsigned long)brain.total_awake_mins);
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
    {
        save_brain_to_nvs();
    }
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

    /* Noche de San Juan (23 y 24 de junio) */
    return (ti.tm_mon == 5 && (ti.tm_mday == 23 || ti.tm_mday == 24));
}

eyes_state_t robot_ai_choose_autonomous_mood(void)
{
    struct tm ti;
    if (robot_time_get_local(&ti))
    {
        /* Si suele jugar con el dueño a esta hora (hábito consolidado > 25), se mantiene atento */
        if (brain.hourly_habit[ti.tm_hour] >= 25)
            return ((esp_random() % 100) < 70) ? EYES_STATE_CURIOUS : EYES_STATE_HAPPY;
    }

    /* Personalidad independiente de Ignacio: explora con curiosidad antes que entristecerse */
    return ((esp_random() % 100) < 60) ? EYES_STATE_CURIOUS : EYES_STATE_NEUTRAL;
}

void robot_ai_speak(ai_speech_context_t ctx, uint32_t duration_ms)
{
    uint8_t lvl = robot_ai_get_level();
    char owner[16] = {0};
    web_portal_get_owner_name(owner, sizeof(owner));

    char msg[64] = {0};
    if (lvl <= 1 && ctx != AI_CONTEXT_STUDY_START && ctx != AI_CONTEXT_STUDY_EYE20 && ctx != AI_CONTEXT_STUDY_DONE)
    {
        build_babble(ctx, msg, sizeof(msg));
    }
    else
    {
        build_sentence(ctx, lvl, owner, msg, sizeof(msg));
    }

    eyes_ui_say(msg, duration_ms);
}

void robot_ai_set_bond_for_test(uint16_t new_bond)
{
    brain.bond_score = (new_bond > 1000U) ? 1000U : new_bond;
    save_brain_to_nvs();
}