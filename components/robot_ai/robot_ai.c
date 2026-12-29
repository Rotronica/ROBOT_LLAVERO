/**
 * @file robot_ai.c
 * @brief Cerebro evolutivo de Ignacio con Motor Combinatorio de Lenguaje,
 *        Filtro Anti-Repetición y Conciencia Horaria Nocturna.
 *
 * REGLAS DE COMUNICACIÓN:
 * - Nivel 1 (Cachorro): No muestra texto en pantalla; se expresa solo con ojos y sonidos.
 * - Nivel 2..4: Construye ideas dinámicas sin repetir las últimas 10 frases y emite una
 *   señal sonora suave cada vez que aparece texto nuevo en la franja amarilla.
 * - Arranque Nocturno: Si se enciende/reinicia en horario de sueño (ej. 2:00 AM),
 *   reacciona molesto/soñoliento (`EYES_STATE_ANGRY`) antes de volver a calmarse.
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

#define NVS_AI_NS          "ignacio_ai"
#define NVS_AI_KEY_BLOB    "brain_v1"
#define BRAIN_MAGIC        0x49474E31UL
#define AUTOSAVE_PERIOD_S  600
#define HISTORY_SIZE       10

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

static uint32_t recent_hashes[HISTORY_SIZE] = {0};
static uint8_t history_idx = 0;

/* Bancos léxicos para construcción combinatoria de ideas */
static const char *lex_greet_open[] = {
    "¡Por fin llegas", "¡Que alegria", "¡Hola de nuevo", "¡Te estaba esperando",
    "¡Volviste", "¡Que bueno verte"
};

static const char *lex_happy_adj[] = {
    "genial", "super contento", "muy comodo", "con mucha energia",
    "alegre", "encantado", "a gusto"
};

static const char *lex_happy_act[] = {
    "Me encanta estar contigo", "Eso se siente muy bien", "Que buen momento",
    "Me sube el animo", "Siempre me alegras el dia", "Que agradable compania"
};

static const char *lex_love_core[] = {
    "Eres mi persona favorita", "Confio mucho en ti", "Que gran equipo hacemos",
    "Me haces sentir muy bien", "Siempre cuentas conmigo", "Eres el mejor companero"
};

static const char *lex_idle_obs[] = {
    "Todo tranquilo por aqui", "Mirando alrededor", "Escuchando el ambiente",
    "Pensando en que haremos hoy", "Analizando el escritorio", "Un dia interesante",
    "Aqui atento a todo", "Disfrutando el momento"
};

static const char *lex_idle_question[] = {
    "¿Todo bien", "¿Que planes tienes", "¿Trabajamos un rato",
    "¿Como va tu dia", "¿Necesitas compania"
};

static const char *lex_sleepy_phrases[] = {
    "Me pesa un poco el sueno", "Hora de recargar baterias", "Bostezando un poquito",
    "Que calma para descansar", "Voy cerrando los ojos"
};

static const char *lex_dizzy_phrases[] = {
    "¡Para, me das vueltas!", "¡Cuantas cosquillas!", "¡Todo me gira jajaja!",
    "¡Demasiada velocidad!"
};

static const char *lex_angry_phrases[] = {
    "¡Oye, estaba durmiendo!", "¡Shh, es muy tarde!", "¡Dejame descansar un poco!",
    "¡Que susto me diste!"
};

static const char *lex_band_phrases[] = {
    "¡Que buen ritmo!", "¡Siento la musica!", "¡A celebrar juntos!",
    "¡Suena increible!"
};

#define ARR_LEN(a) (sizeof(a) / sizeof((a)[0]))
#define PICK(a)    ((a)[esp_random() % ARR_LEN(a)])

static uint32_t fnv1a_hash(const char *s)
{
    uint32_t h = 2166136261UL;
    while (*s)
    {
        h ^= (uint8_t)(*s++);
        h *= 16777619UL;
    }
    return h;
}

static bool is_recently_said(uint32_t h)
{
    for (int i = 0; i < HISTORY_SIZE; i++)
    {
        if (recent_hashes[i] == h)
            return true;
    }
    return false;
}

static void remember_said(uint32_t h)
{
    recent_hashes[history_idx] = h;
    history_idx = (history_idx + 1) % HISTORY_SIZE;
}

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

    if (brain.bond_score > 50)
        brain.bond_score -= 3;

    brain.last_decay_yday = (uint16_t)current_yday;
    brain_dirty = true;
}

static void compose_candidate(ai_speech_context_t ctx, uint8_t level, const char *owner,
                              char *out, size_t out_size)
{
    bool has_owner = (owner && owner[0] != '\0');
    uint32_t r = esp_random() % 100;

    /* NIVEL 2: Ideas cortas de 2-3 palabras */
    if (level == 2 && ctx != AI_CONTEXT_STUDY_START && ctx != AI_CONTEXT_STUDY_EYE20 && ctx != AI_CONTEXT_STUDY_DONE)
    {
        switch (ctx)
        {
        case AI_CONTEXT_GREETING_BACK: snprintf(out, out_size, "¡Hola de nuevo!"); break;
        case AI_CONTEXT_CARESS_HAPPY:  snprintf(out, out_size, "Me siento %s", PICK(lex_happy_adj)); break;
        case AI_CONTEXT_CARESS_LOVE:   snprintf(out, out_size, "¡Que buen amigo!"); break;
        case AI_CONTEXT_DIZZY_TICKLES: snprintf(out, out_size, "¡Me mareo!"); break;
        case AI_CONTEXT_ANGRY_NIGHT:   snprintf(out, out_size, "¡Es muy tarde!"); break;
        case AI_CONTEXT_SLEEPY:        snprintf(out, out_size, "Que sueno... Zzz"); break;
        case AI_CONTEXT_BAND_MEET:     snprintf(out, out_size, "¡A bailar!"); break;
        default:                       snprintf(out, out_size, "%s...", PICK(lex_idle_obs)); break;
        }
        return;
    }

    /* NIVELES 3 Y 4: Combinación dinámica de sujeto + predicado + nombre del dueño */
    switch (ctx)
    {
    case AI_CONTEXT_GREETING_BACK:
        if (has_owner)
            snprintf(out, out_size, "%s, %s!   ", PICK(lex_greet_open), owner);
        else
            snprintf(out, out_size, "%s!   ", PICK(lex_greet_open));
        break;

    case AI_CONTEXT_CARESS_HAPPY:
        if (r < 45 && has_owner)
            snprintf(out, out_size, "Me siento %s, %s   ", PICK(lex_happy_adj), owner);
        else if (r < 75)
            snprintf(out, out_size, "%s!   ", PICK(lex_happy_act));
        else
            snprintf(out, out_size, "Estoy %s hoy   ", PICK(lex_happy_adj));
        break;

    case AI_CONTEXT_CARESS_LOVE:
        if (has_owner && r < 60)
            snprintf(out, out_size, "%s, %s   ", PICK(lex_love_core), owner);
        else
            snprintf(out, out_size, "%s!   ", PICK(lex_love_core));
        break;

    case AI_CONTEXT_DIZZY_TICKLES:
        snprintf(out, out_size, "%s   ", PICK(lex_dizzy_phrases));
        break;

    case AI_CONTEXT_ANGRY_NIGHT:
        if (has_owner && r < 50)
            snprintf(out, out_size, "%s (%s)   ", PICK(lex_angry_phrases), owner);
        else
            snprintf(out, out_size, "%s   ", PICK(lex_angry_phrases));
        break;

    case AI_CONTEXT_IDLE_EXPLORE:
    {
        struct tm ti;
        bool synced = robot_time_get_local(&ti);
        if (has_owner && r < 35)
            snprintf(out, out_size, "%s, %s?   ", PICK(lex_idle_question), owner);
        else if (synced && ti.tm_hour >= 6 && ti.tm_hour < 12 && r < 60)
            snprintf(out, out_size, has_owner ? "Buena manana, %s   " : "Linda manana hoy   ", owner);
        else if (synced && ti.tm_hour >= 19 && r < 60)
            snprintf(out, out_size, has_owner ? "Noche tranquila, %s   " : "Noche tranquila   ", owner);
        else
            snprintf(out, out_size, "%s   ", PICK(lex_idle_obs));
        break;
    }

    case AI_CONTEXT_SLEEPY:
        snprintf(out, out_size, "%s... Zzz   ", PICK(lex_sleepy_phrases));
        break;

    case AI_CONTEXT_BAND_MEET:
        snprintf(out, out_size, "%s   ", PICK(lex_band_phrases));
        break;

    case AI_CONTEXT_STUDY_START:
        snprintf(out, out_size, has_owner ? "¡Concentrados, %s!   " : "¡Modo Enfoque activo!   ", owner);
        break;

    case AI_CONTEXT_STUDY_EYE20:
        snprintf(out, out_size, has_owner ? "%s, mira lejos 20s   " : "Descansa la vista 20s   ", owner);
        break;

    case AI_CONTEXT_STUDY_DONE:
        snprintf(out, out_size, has_owner ? "¡Gran sesion, %s!   " : "¡Bloque completado!   ", owner);
        break;

    default:
        snprintf(out, out_size, "%s   ", PICK(lex_idle_obs));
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
            brain = loaded;
        nvs_close(h);
    }

    struct tm ti;
    if (robot_time_get_local(&ti))
    {
        consolidate_daily_routines(ti.tm_yday);

        /* Si lo encienden/reinician en horario nocturno (ej. 2:00 AM), despierta gruñón */
        if (robot_ai_is_night_sleep_hours())
        {
            eyes_ui_set_state(EYES_STATE_ANGRY);
            robot_audio_play_effect(EFFECT_CRY);
            robot_ai_speak(AI_CONTEXT_ANGRY_NIGHT, 4000);
        }
        else if (brain.last_seen_epoch > 1700000000)
        {
            time_t now = time(NULL);
            if (now > (time_t)brain.last_seen_epoch &&
                ((now - (time_t)brain.last_seen_epoch) / 3600) >= 6)
            {
                eyes_ui_set_state(EYES_STATE_EXCITED);
                robot_ai_speak(AI_CONTEXT_GREETING_BACK, 4500);
            }
        }
        brain.last_seen_epoch = (uint32_t)time(NULL);
        brain_dirty = true;
    }

    ESP_LOGI(TAG, "Cerebro Generativo Ignacio listo -> Nivel %u (Bond=%u)",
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

    /* Nivel 1 (Cachorro): Sin texto en pantalla; solo se expresa con ojos y efectos sonoros */
    if (lvl <= 1 && ctx != AI_CONTEXT_STUDY_START && ctx != AI_CONTEXT_STUDY_EYE20 && ctx != AI_CONTEXT_STUDY_DONE)
    {
        return;
    }

    char owner[16] = {0};
    web_portal_get_owner_name(owner, sizeof(owner));

    char msg[72] = {0};
    uint32_t h = 0;

    for (int attempt = 0; attempt < 6; attempt++)
    {
        compose_candidate(ctx, lvl, owner, msg, sizeof(msg));
        h = fnv1a_hash(msg);
        if (!is_recently_said(h))
            break;
    }

    remember_said(h);
    eyes_ui_say(msg, duration_ms);

    if (ctx == AI_CONTEXT_IDLE_EXPLORE || ctx == AI_CONTEXT_GREETING_BACK)
    {
        robot_audio_play_effect(EFFECT_CLICK);
    }
}
