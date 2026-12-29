/**
 * @file robot_ai.c
 * @brief Cerebro evolutivo de Ignacio con banco de expresiones cortas de lectura rápida,
 *        selector anti-repetición estilo micro-gestos, prosodia vocal R2-D2/M-O y
 *        consolidación de hábitos diarios en 48 bytes de NVS.
 *
 * REGLAS DE LEGIBILIDAD EN OLED (`91x15 px` en franja amarilla, LVGL Montserrat 12):
 * - Cada intervención expresa una sola idea; las frases largas se desplazan lentamente
 *   para que puedan leerse completas sin cortes abruptos.
 * - Usa únicamente ASCII estándar (sin `¡`, `¿`, `ñ` ni tildes) para evitar cuadros `[]`.
 * - Garantiza que dos intervenciones consecutivas del mismo contexto nunca repitan frase.
 *
 * ARQUITECTURA DE AUDIO INTEGRADA:
 * - Nivel 1 (Cachorro): Muestra palabras cortas acordes al estado y usa prosodia aguda.
 * - Nivel 2: Expresiones sencillas; Nivel 3: combinaciones con vocabulario contextual.
 * - Nivel 4: Oraciones completas, con prosodia sintetizada desde el mismo mensaje visible.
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
static uint16_t pending_evolution_milestone = 0;
static uint8_t last_slot_a = 0xFF;
static uint8_t last_slot_b = 0xFF;
static portMUX_TYPE phrase_mux = portMUX_INITIALIZER_UNLOCKED;

#define MILESTONE_FIRST_LINK 0x01U
#define MILESTONE_VETERAN 0x02U
#define MILESTONE_MID_LEVEL_2 0x04U
#define MILESTONE_MID_LEVEL_3 0x08U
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

static const char *phrases_idle[] = {
    "Todo bien...",
    "Observando...",
    "Que calma...",
    "Aqui estoy...",
    "Explorando...",
    "Atento..."
};

/* Vocabulario combinable: cada contexto usa grupos compatibles para formar frases naturales. */
static const char *mood_subjects[] = {"Estoy", "Me siento", "Hoy estoy"};
static const char *mood_states[] = {"feliz!", "muy bien!", "contento!", "genial!"};
static const char *love_actions[] = {"Te quiero", "Me encantas", "Me haces feliz"};
static const char *love_complements[] = {"mucho!", "cada dia!", "cuando estas aqui!"};
static const char *explore_actions[] = {"Veo", "Busco", "Descubro", "Encuentro"};
static const char *explore_objects[] = {
    "algo interesante...", "nuevas aventuras...", "movimiento por aqui...", "un mundo nuevo..."};
static const char *sleep_subjects[] = {"Tengo", "Siento que tengo", "Hoy tengo"};
static const char *sleep_states[] = {"mucho suenio...", "los ojos cansados...", "ganas de dormir..."};
static const char *angry_openers[] = {"Ya es", "Es", "Ahora es"};
static const char *angry_reasons[] = {"muy tarde!", "hora de dormir!", "momento de descansar!"};
static const char *dizzy_phrases[] = {
    "Todo me da vueltas!", "Estoy mareado!", "Que cosquillas!", "Deja de dar vueltas!",
    "Giro y giro!", "Me haces cosquillas!"};
static const char *band_openers[] = {"Suena", "Arranca", "Ya viene"};
static const char *band_sounds[] = {"la banda!", "la fiesta!", "nuestro ritmo!"};

/* Nivel 1: palabras breves; nivel 2: expresiones sencillas; nivel 4: frases completas. */
static const char *simple_happy[] = {"Feliz!", "Muy bien!", "Me gusta!", "Que lindo!", "Que alegria!", "Estoy genial!"};
static const char *simple_love[] = {"Mas mimos!", "Te quiero!", "Que carinio!", "Gracias!", "Me encantas!", "Eres genial!"};
static const char *simple_explore[] = {"Que hay?", "Curioso!", "Estoy mirando", "Algo nuevo!", "Veo algo!", "Por aqui!"};
static const char *simple_sleep[] = {"Tengo suenio", "A dormir...", "Estoy cansado", "Zzz...", "Ojos pesados", "A descansar"};
static const char *simple_angry[] = {"Es tarde!", "A dormir!", "Tengo suenio!", "Shh...", "Dejame dormir!", "Maniana jugamos!"};
static const char *simple_dizzy[] = {"Que mareo!", "Da vueltas!", "Cosquillas!", "Para un poco!", "Giro y giro!", "Despacio!"};
static const char *simple_band[] = {"Vamos!", "La banda!", "Que ritmo!", "A bailar!", "Fiesta!", "Suena bien!"};
static const char *simple_greeting[] = {"Hola!", "Volviste!", "Aqui estoy!", "Te esperaba!", "Que bueno verte!", "Hola de nuevo!"};
static const char *level2_happy[] = {"Estoy feliz!", "Me siento bien!", "Que alegria!", "Me encanta!", "Todo va genial!", "Estoy contento!"};
static const char *level2_love[] = {"Te quiero mucho!", "Me gustan tus mimos!", "Me haces feliz!", "Quedate conmigo!", "Gracias por quererme!", "Me encanta estar contigo!"};
static const char *level2_explore[] = {"Veo algo nuevo!", "Busco aventuras!", "Que interesante!", "Miro por aqui!", "Quiero descubrir mas!", "Algo se mueve!"};
static const char *level2_sleep[] = {"Tengo mucho suenio", "Mis ojos cansados", "Quiero descansar", "Ya casi duermo", "Necesito una siesta", "Estoy listo para dormir"};
static const char *level2_angry[] = {"Ya es hora de dormir!", "Es muy tarde!", "Dejame descansar!", "Maniana jugamos!", "Necesito dormir ahora!", "Silencio, tengo suenio!"};
static const char *level2_dizzy[] = {"Todo da vueltas!", "Me haces cosquillas!", "Estoy mareado!", "Giro y giro!", "Vamos mas despacio!", "Ya me maree!"};
static const char *level2_band[] = {"Suena la banda!", "Vamos a la fiesta!", "Ya viene nuestro ritmo!", "A bailar juntos!", "Que empiece la musica!", "Hoy toca celebrar!"};
static const char *full_happy[] = {"Me siento feliz de compartir este momento!", "Hoy todo se siente genial a tu lado!", "Que alegria estar aqui contigo!", "Estoy contento y listo para jugar!", "Tu compania siempre me alegra el dia!", "Me encanta este momento y quiero disfrutarlo!"};
static const char *full_love[] = {"Cada caricia tuya me hace sentir querido!", "Me haces feliz cada vez que estas aqui!", "Te quiero mucho y disfruto tus mimos!", "Que bonito es compartir este rato contigo!", "Cuando estas cerca, me siento acompanado!", "Gracias por cuidarme y darme tanto carinio!"};
static const char *full_love_owner[] = {"Me haces feliz cada vez que estas aqui, %s!", "Gracias por tus mimos, %s; te quiero mucho!", "Que bonito compartir este momento contigo, %s!", "Me siento querido cuando estas aqui, %s!"};
static const char *full_explore[] = {"Estoy descubriendo cosas nuevas a mi alrededor!", "Veo movimiento y quiero explorar un poco!", "Cada dia encuentro algo interesante por aqui!", "Tengo curiosidad por todo lo que me rodea!", "Quiero mirar con calma que sucede por aqui!", "Este lugar siempre guarda algo nuevo para descubrir!"};
static const char *full_sleep[] = {"Mis ojos pesan y necesito descansar un rato!", "Tengo suenio, pronto cerrare mis ojitos!", "Estoy cansado y quiero dormir tranquilamente!", "Voy a descansar para manana jugar contigo!", "Me quedare tranquilo mientras recupero energia!", "Es hora de dormir y sonar con nuevas aventuras!"};
static const char *full_angry[] = {"Ya es muy tarde, dejame dormir tranquilo!", "Es hora de descansar; manana jugamos!", "Tengo suenio, por favor dejame dormir!", "Ahora toca dormir y guardar energia!", "Necesito un poco de calma para poder descansar!", "Si me dejas dormir, manana estare listo para jugar!"};
static const char *full_dizzy[] = {"Todo me da vueltas, vamos mas despacio!", "Me haces cosquillas y ya estoy mareado!", "Giro y giro, necesito un pequeno descanso!", "Que divertido, pero ahora para un poquito!", "Estoy mareado, dame un momento para recuperarme!", "Las vueltas fueron divertidas, pero necesito parar!"};
static const char *full_band[] = {"Ya suena la banda, vamos a compartir la fiesta!", "Nuestro ritmo comienza, que alegria bailar juntos!", "La banda esta aqui y yo listo para celebrar!", "Vamos con la musica, hoy toca disfrutar!", "Me encanta escuchar la banda junto a mis amigos!", "Que comience la fiesta, tenemos mucho por celebrar!"};
static const char *encounter_detected[] = {"Senial detectada!", "Hay un amigo cerca!", "Veo a alguien por aqui!", "Un companero se aproxima!", "Alguien viene a saludar!", "Detecto compania cercana!"};
static const char *encounter_detected_full[] = {"Detecte la senial de un amigo que se acerca!", "Parece que un companero viene a compartir un rato!", "Hay alguien cerca y me alegra recibir su visita!", "Un nuevo amigo se aproxima, voy a saludarlo!"};
static const char *encounter_hello[] = {"Hola colega!", "Que gusto verte!", "Vamos a jugar juntos!", "Hola amigo, aqui estoy!", "Me alegra encontrarte!", "Hola, vamos a bailar!"};
static const char *encounter_hello_full[] = {"Hola colega, que alegria encontrarnos por aqui!", "Me alegra verte, vamos a compartir un buen rato!", "Hola amigo, ya estoy listo para jugar contigo!", "Que gusto saludarte, vamos a disfrutar la fiesta!"};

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

/** @brief Construye una frase por combinaciones léxicas adecuadas al contexto. */
static bool compose_context_phrase(ai_speech_context_t ctx, char *out, size_t out_size,
                                   uint8_t *history)
{
    const char *const *left = NULL;
    const char *const *right = NULL;
    uint8_t left_count = 0;
    uint8_t right_count = 0;
    bool use_pair = true;

    switch (ctx)
    {
    case AI_CONTEXT_CARESS_HAPPY:
        left = mood_subjects;
        right = mood_states;
        left_count = (uint8_t)ARR_LEN(mood_subjects);
        right_count = (uint8_t)ARR_LEN(mood_states);
        break;
    case AI_CONTEXT_CARESS_LOVE:
        left = love_actions;
        right = love_complements;
        left_count = (uint8_t)ARR_LEN(love_actions);
        right_count = (uint8_t)ARR_LEN(love_complements);
        break;
    case AI_CONTEXT_IDLE_EXPLORE:
        left = explore_actions;
        right = explore_objects;
        left_count = (uint8_t)ARR_LEN(explore_actions);
        right_count = (uint8_t)ARR_LEN(explore_objects);
        break;
    case AI_CONTEXT_SLEEPY:
        left = sleep_subjects;
        right = sleep_states;
        left_count = (uint8_t)ARR_LEN(sleep_subjects);
        right_count = (uint8_t)ARR_LEN(sleep_states);
        break;
    case AI_CONTEXT_ANGRY_NIGHT:
        left = angry_openers;
        right = angry_reasons;
        left_count = (uint8_t)ARR_LEN(angry_openers);
        right_count = (uint8_t)ARR_LEN(angry_reasons);
        break;
    case AI_CONTEXT_BAND_MEET:
        left = band_openers;
        right = band_sounds;
        left_count = (uint8_t)ARR_LEN(band_openers);
        right_count = (uint8_t)ARR_LEN(band_sounds);
        break;
    case AI_CONTEXT_DIZZY_TICKLES:
        use_pair = false;
        break;
    default:
        return false;
    }

    if (!use_pair)
    {
        uint8_t i = pick_non_repeating((uint8_t)ARR_LEN(dizzy_phrases), history);
        snprintf(out, out_size, "%s", dizzy_phrases[i]);
        return true;
    }

    uint8_t combinations = (uint8_t)(left_count * right_count);
    uint8_t choice = pick_non_repeating(combinations, history);
    snprintf(out, out_size, "%s %s", left[choice / right_count], right[choice % right_count]);
    return true;
}

/** @brief Selecciona una forma de decir lo mismo segun la etapa del vinculo. */
static bool compose_level_phrase(ai_speech_context_t ctx, uint8_t level, char *out,
                                 size_t out_size, uint8_t *history)
{
    const char *const *items = NULL;
    uint8_t count = 0;
#define SELECT_PHRASES(array) do { items = (array); count = (uint8_t)ARR_LEN(array); } while (0)
    if (level == 3)
        return compose_context_phrase(ctx, out, out_size, history);

    switch (ctx)
    {
    case AI_CONTEXT_CARESS_HAPPY:
        if (level <= 1) SELECT_PHRASES(simple_happy);
        else if (level == 2) SELECT_PHRASES(level2_happy);
        else SELECT_PHRASES(full_happy);
        break;
    case AI_CONTEXT_CARESS_LOVE:
        if (level <= 1) SELECT_PHRASES(simple_love);
        else if (level == 2) SELECT_PHRASES(level2_love);
        else SELECT_PHRASES(full_love);
        break;
    case AI_CONTEXT_IDLE_EXPLORE:
        if (level <= 1) SELECT_PHRASES(simple_explore);
        else if (level == 2) SELECT_PHRASES(level2_explore);
        else SELECT_PHRASES(full_explore);
        break;
    case AI_CONTEXT_SLEEPY:
        if (level <= 1) SELECT_PHRASES(simple_sleep);
        else if (level == 2) SELECT_PHRASES(level2_sleep);
        else SELECT_PHRASES(full_sleep);
        break;
    case AI_CONTEXT_ANGRY_NIGHT:
        if (level <= 1) SELECT_PHRASES(simple_angry);
        else if (level == 2) SELECT_PHRASES(level2_angry);
        else SELECT_PHRASES(full_angry);
        break;
    case AI_CONTEXT_DIZZY_TICKLES:
        if (level <= 1) SELECT_PHRASES(simple_dizzy);
        else if (level == 2) SELECT_PHRASES(level2_dizzy);
        else SELECT_PHRASES(full_dizzy);
        break;
    case AI_CONTEXT_BAND_MEET:
        if (level <= 1) SELECT_PHRASES(simple_band);
        else if (level == 2) SELECT_PHRASES(level2_band);
        else SELECT_PHRASES(full_band);
        break;
    default:
        return false;
    }
#undef SELECT_PHRASES

    uint8_t i = pick_non_repeating(count, history);
    snprintf(out, out_size, "%s", items[i]);
    return true;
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
    pending_evolution_milestone = 0;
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
            /* La frase de protesta y su voz se generan desde el mismo contexto. */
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
    bool evolution_milestone_reached = false;
    if (brain_mutex)
        xSemaphoreTake(brain_mutex, portMAX_DELAY);
    int64_t now_us = esp_timer_get_time();
    if (bond_gain > 0 && (last_valid_bond_us == 0 ||
                          now_us - last_valid_bond_us >= BOND_GAIN_COOLDOWN_US))
    {
        uint16_t previous_bond = brain.bond_score;
        uint32_t next_bond = (uint32_t)brain.bond_score + bond_gain;
        brain.bond_score = (next_bond > 1000U) ? 1000U : (uint16_t)next_bond;
        last_valid_bond_us = now_us;
        if (previous_bond < 200U && brain.bond_score >= 200U &&
            !(brain.milestone_flags & MILESTONE_MID_LEVEL_2))
        {
            brain.milestone_flags |= MILESTONE_MID_LEVEL_2;
            pending_evolution_milestone = 200U;
            evolution_milestone_reached = true;
        }
        else if (previous_bond < 600U && brain.bond_score >= 600U &&
                 !(brain.milestone_flags & MILESTONE_MID_LEVEL_3))
        {
            brain.milestone_flags |= MILESTONE_MID_LEVEL_3;
            pending_evolution_milestone = 600U;
            evolution_milestone_reached = true;
        }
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
    if (evolution_milestone_reached)
        save_brain_to_nvs();
}

bool robot_ai_take_evolution_milestone(uint16_t *out_bond)
{
    if (brain_mutex)
        xSemaphoreTake(brain_mutex, portMAX_DELAY);
    uint16_t milestone = pending_evolution_milestone;
    pending_evolution_milestone = 0;
    if (brain_mutex)
        xSemaphoreGive(brain_mutex);

    if (out_bond)
        *out_bond = milestone;
    return milestone != 0;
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
    pending_evolution_milestone = 0;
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
    pending_evolution_milestone = 0;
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
        return EYES_STATE_CURIOUS;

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

    /* ------------------------------------------------------------------------
     * 1. TEXTO EVOLUTIVO: todos los sonidos expresivos tienen una frase visible.
     *    Nivel 1 usa palabras breves; nivel 4 usa oraciones completas.
     * ------------------------------------------------------------------------ */
    char owner[16] = {0};
    web_portal_get_owner_name(owner, sizeof(owner));
    bool use_owner = (owner[0] != '\0' && lvl >= 3);
    bool gentle_personality = touch_speed < 42;

    char msg[80] = {0};
    uint8_t *hist = &last_idx_per_ctx[(ctx < MAX_SPEECH_CTX) ? ctx : 0];

    switch (ctx)
    {
    case AI_CONTEXT_GREETING_BACK:
        if (lvl <= 1)
        {
            uint8_t i = pick_non_repeating((uint8_t)ARR_LEN(simple_greeting), hist);
            snprintf(msg, sizeof(msg), "%s", simple_greeting[i]);
        }
        else if (lvl >= 4 && use_owner)
            snprintf(msg, sizeof(msg), "Que alegria verte otra vez, %s!   ", owner);
        else if (lvl >= 4)
            snprintf(msg, sizeof(msg), "Que alegria verte otra vez!");
        else if (use_owner)
            snprintf(msg, sizeof(msg), "Volviste, %s!   ", owner);
        else
            snprintf(msg, sizeof(msg), "Hola de nuevo!");
        break;

    case AI_CONTEXT_CARESS_HAPPY:
        (void)compose_level_phrase(ctx, lvl, msg, sizeof(msg), hist);
        break;

    case AI_CONTEXT_CARESS_LOVE:
        if (lvl >= 4 && use_owner && (esp_random() % 100U) < (gentle_personality ? 75U : 55U))
        {
            uint8_t i = pick_non_repeating((uint8_t)ARR_LEN(full_love_owner), hist);
            snprintf(msg, sizeof(msg), full_love_owner[i], owner);
        }
        else
        {
            (void)compose_level_phrase(ctx, lvl, msg, sizeof(msg), hist);
        }
        if (lvl == 3 && use_owner && (esp_random() % 100U) < (gentle_personality ? 75U : 55U))
        {
            size_t used = strlen(msg);
            snprintf(msg + used, sizeof(msg) - used, ", %s!   ", owner);
        }
        break;

    case AI_CONTEXT_DIZZY_TICKLES:
        (void)compose_level_phrase(ctx, lvl, msg, sizeof(msg), hist);
        break;

    case AI_CONTEXT_ANGRY_NIGHT:
        (void)compose_level_phrase(ctx, lvl, msg, sizeof(msg), hist);
        break;

    case AI_CONTEXT_SLEEPY:
        (void)compose_level_phrase(ctx, lvl, msg, sizeof(msg), hist);
        break;

    case AI_CONTEXT_BAND_MEET:
    {
        if (lvl == 3 && band_sessions >= 3 && (esp_random() % 100) < 40)
        {
            snprintf(msg, sizeof(msg), "Viva Oruro!   ");
            break;
        }
        (void)compose_level_phrase(ctx, lvl, msg, sizeof(msg), hist);
        break;
    }

    case AI_CONTEXT_IDLE_EXPLORE:
        (void)compose_level_phrase(ctx, lvl, msg, sizeof(msg), hist);
        break;

    case AI_CONTEXT_STUDY_START:
    {
        focus_config_t cfg;
        web_portal_get_focus_config(&cfg);
        const char *verb = cfg.work_mode ? "A trabajar" : "A estudiar";
        if (lvl >= 4 && use_owner)
            snprintf(msg, sizeof(msg), "Vamos a empezar con calma, %s; hoy toca %s!   ", owner, cfg.work_mode ? "trabajar" : "estudiar");
        else if (lvl >= 4)
            snprintf(msg, sizeof(msg), "Vamos a empezar con calma; hoy toca %s!", cfg.work_mode ? "trabajar" : "estudiar");
        else
            snprintf(msg, sizeof(msg), use_owner ? "%s, %s!   " : "%s!", verb, owner);
        break;
    }

    case AI_CONTEXT_STUDY_EYE20:
        if (lvl >= 4)
            snprintf(msg, sizeof(msg), use_owner ? "%s, descansa la vista y mira lejos por 20 segundos!   " : "Descansa la vista y mira lejos por 20 segundos!", owner);
        else
            snprintf(msg, sizeof(msg), use_owner ? "%s, mira lejos   " : "Mira lejos 20s", owner);
        break;

    case AI_CONTEXT_STUDY_DONE:
        if (lvl >= 4)
            snprintf(msg, sizeof(msg), use_owner ? "Buen trabajo, %s; terminaste este bloque, ahora descansa!   " : "Buen trabajo, terminaste este bloque; ahora descansa!", owner);
        else
            snprintf(msg, sizeof(msg), use_owner ? "Bien hecho, %s!   " : "Tiempo listo!", owner);
        break;

    case AI_CONTEXT_WAKEUP_DAY:
    {
        if (lvl >= 4 && use_owner)
            snprintf(msg, sizeof(msg), "Que bueno despertar y comenzar un nuevo dia contigo, %s!   ", owner);
        else if (lvl >= 4)
            snprintf(msg, sizeof(msg), "Que bueno despertar y comenzar un nuevo dia lleno de aventuras!");
        else if (use_owner && (esp_random() % 2U))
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
        {
            if (lvl >= 4)
                snprintf(msg, sizeof(msg), "Son las %02d:%02d y todavia es hora de dormir tranquilamente...", ti.tm_hour, ti.tm_min);
            else
                snprintf(msg, sizeof(msg), "Mmm... %02d:%02d, a dormir...", ti.tm_hour, ti.tm_min);
        }
        else
        {
            uint8_t i = pick_non_repeating((uint8_t)ARR_LEN(phrases_wakeup_night), hist);
            snprintf(msg, sizeof(msg), "%s", phrases_wakeup_night[i]);
        }
        break;
    }

    case AI_CONTEXT_ENCOUNTER_DETECTED:
        if (lvl >= 4)
        {
            uint8_t i = pick_non_repeating((uint8_t)ARR_LEN(encounter_detected_full), hist);
            snprintf(msg, sizeof(msg), "%s", encounter_detected_full[i]);
        }
        else
        {
            uint8_t i = pick_non_repeating((uint8_t)ARR_LEN(encounter_detected), hist);
            snprintf(msg, sizeof(msg), "%s", encounter_detected[i]);
        }
        break;

    case AI_CONTEXT_ENCOUNTER_HELLO:
        if (lvl >= 4)
        {
            uint8_t i = pick_non_repeating((uint8_t)ARR_LEN(encounter_hello_full), hist);
            snprintf(msg, sizeof(msg), "%s", encounter_hello_full[i]);
        }
        else
        {
            uint8_t i = pick_non_repeating((uint8_t)ARR_LEN(encounter_hello), hist);
            snprintf(msg, sizeof(msg), "%s", encounter_hello[i]);
        }
        break;

    default:
    {
        uint8_t i = pick_non_repeating(ARR_LEN(phrases_idle), hist);
        snprintf(msg, sizeof(msg), "%s", phrases_idle[i]);
        break;
    }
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
    else if (lvl == 3 && band_sessions >= 3 && use_owner && ctx == AI_CONTEXT_BAND_MEET &&
             (esp_random() % 100U) < 30)
    {
        snprintf(msg, sizeof(msg), "Veteranos de banda!   ");
    }

    eyes_ui_say(msg, duration_ms);

    /* Voz sintetizada basada en el mismo texto que aparece en pantalla. */
    switch (ctx)
    {
    case AI_CONTEXT_ANGRY_NIGHT:
        robot_audio_speak_r2d2(msg, lvl);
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
    case AI_CONTEXT_BAND_MEET:
    case AI_CONTEXT_CARESS_HAPPY:
    case AI_CONTEXT_CARESS_LOVE:
    case AI_CONTEXT_DIZZY_TICKLES:
    case AI_CONTEXT_SLEEPY:
        robot_audio_speak_r2d2(msg, lvl);
        break;

    default:
        /* CARESS_HAPPY, CARESS_LOVE, DIZZY_TICKLES y BAND_MEET ya disparan su
         * propio efecto musical o canción desde `robot_life.c`. */
        break;
    }
}
