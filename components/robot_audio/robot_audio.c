/**
 * @file robot_audio.c
 * @brief Implementación del controlador de audio, selector aleatorio anti-repetición
 *        de variantes (`audio_effects.h`) y sintetizador vocal dinámico estilo
 *        R2-D2 / M-O (WALL-E) generado a partir del texto visible en pantalla.
 */

#include "robot_audio.h"
#include "audio_effects.h"
#include "sound_engine.h"
#include "melody_diablada.h"
#include "banda_carnaval.h"
#include "robot_settings_nvs.h"
#include "sound_engine.h"

#include "esp_log.h"
#include "esp_random.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"
#include <string.h>
#include <stdio.h>

static const char *TAG = "ROBOT_AUDIO";
static bool audio_enabled = true;

/** @brief Total de efectos en `audio_effect_t` (`EFFECT_STARTUP` .. `EFFECT_EYE20_CHIME`). */
#define AUDIO_EFFECT_COUNT 17

/** @brief Historial de la última variante reproducida por efecto (`0xFF` = sin historial). */
static uint8_t last_variant_per_effect[AUDIO_EFFECT_COUNT] = {
    0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
    0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF
};

/**
 * @brief Buffer en RAM para sintetizar frases silábicas R2-D2 / M-O en tiempo real.
 *        192 notas permiten hasta 48 sílabas sintetizadas para cubrir oraciones largas del nivel 4.
 */
#define VOICE_BUF_MAX_NOTES 192
#define VOICE_TEXT_MAX_LEN 96

typedef struct
{
    char text[VOICE_TEXT_MAX_LEN];
    uint8_t level;
} voice_request_t;

static QueueHandle_t voice_queue = NULL;

static void synthesize_r2d2(const char *text, uint8_t level);

static void voice_worker_task(void *arg)
{
    (void)arg;
    voice_request_t request;
    while (true)
    {
        if (xQueueReceive(voice_queue, &request, portMAX_DELAY) == pdTRUE)
            synthesize_r2d2(request.text, request.level);
    }
}

/* ============================================================================
 * SELECTOR ALEATORIO ANTI-REPETICIÓN DE VARIANTES
 * ============================================================================ */

/**
 * @brief Elige una variante aleatoria distinta a la última reproducida para ese efecto
 *        y la envía al motor `sound_engine` de forma no bloqueante.
 */
static void play_random_variant(audio_effect_t effect,
                                const sound_variant_t *variants,
                                uint8_t count)
{
    if (!variants || count == 0)
        return;

    uint8_t idx = 0;
    if (count > 1)
    {
        idx = (uint8_t)(esp_random() % count);
        if (effect < AUDIO_EFFECT_COUNT && idx == last_variant_per_effect[effect])
        {
            idx = (uint8_t)((idx + 1) % count);
        }
    }

    if (effect < AUDIO_EFFECT_COUNT)
        last_variant_per_effect[effect] = idx;

    sound_engine_play(variants[idx].notes, variants[idx].len);
}

/* ============================================================================
 * INICIALIZACIÓN Y CONTROL GLOBAL
 * ============================================================================ */

void robot_audio_init(void)
{
    sound_engine_init();
    if (!voice_queue)
    {
        voice_queue = xQueueCreate(1, sizeof(voice_request_t));
        if (!voice_queue || xTaskCreate(voice_worker_task, "voice_synth", 4096, NULL, 4, NULL) != pdPASS)
        {
            ESP_LOGE(TAG, "No se pudo crear la tarea de síntesis vocal.");
            if (voice_queue)
            {
                vQueueDelete(voice_queue);
                voice_queue = NULL;
            }
        }
    }
    bool sound_enabled = robot_settings_nvs_get(SETTINGS_KEY_SOUND);
    robot_audio_set_enabled(sound_enabled);
    ESP_LOGI(TAG, "Módulo de audio inicializado (Sonido %s)", sound_enabled ? "ON" : "OFF");
}

void robot_audio_stop(void)
{
    sound_engine_stop();
}

void robot_audio_set_enabled(bool enabled)
{
    audio_enabled = enabled;
    if (!enabled)
        robot_audio_stop();
}

bool robot_audio_is_enabled(void)
{
    return audio_enabled;
}

/* ============================================================================
 * REPRODUCCIÓN DE EFECTOS CON VARIANTES ALEATORIAS (`audio_effects.h`)
 * ============================================================================ */

void robot_audio_play_effect(audio_effect_t effect)
{
    if (!audio_enabled)
        return;

    switch (effect)
    {
    /* 1. Sistema e Interfaz (deterministas / 2 variantes en OK) */
    case EFFECT_STARTUP:
        sound_engine_play(fx_startup_notes, FX_LEN(fx_startup_notes));
        break;
    case EFFECT_CLICK:
        sound_engine_play(fx_click_notes, FX_LEN(fx_click_notes));
        break;
    case EFFECT_OK:
        play_random_variant(effect, fx_ok_vars, FX_LEN(fx_ok_vars));
        break;

    /* 2. Emocionales y Vocales R2-D2 / M-O (6 variantes anti-repetición cada uno) */
    case EFFECT_CRY:
        play_random_variant(effect, fx_cry_vars, FX_LEN(fx_cry_vars));
        break;
    case EFFECT_SLEEP:
        play_random_variant(effect, fx_sleep_vars, FX_LEN(fx_sleep_vars));
        break;
    case EFFECT_HAPPY_1:
        play_random_variant(effect, fx_happy_1_vars, FX_LEN(fx_happy_1_vars));
        break;
    case EFFECT_HAPPY_2:
        play_random_variant(effect, fx_happy_2_vars, FX_LEN(fx_happy_2_vars));
        break;
    case EFFECT_HAPPY_3:
        play_random_variant(effect, fx_happy_3_vars, FX_LEN(fx_happy_3_vars));
        break;
    case EFFECT_LOVE:
        play_random_variant(effect, fx_love_vars, FX_LEN(fx_love_vars));
        break;
    case EFFECT_NEUTRAL:
        play_random_variant(effect, fx_neutral_vars, FX_LEN(fx_neutral_vars));
        break;
    case EFFECT_DIZZY:
        play_random_variant(effect, fx_dizzy_vars, FX_LEN(fx_dizzy_vars));
        break;
    case EFFECT_WAKEUP:
        play_random_variant(effect, fx_wakeup_vars, FX_LEN(fx_wakeup_vars));
        break;
    case EFFECT_ANGRY:
        play_random_variant(effect, fx_angry_vars, FX_LEN(fx_angry_vars));
        break;
    case EFFECT_CURIOUS:
        play_random_variant(effect, fx_curious_vars, FX_LEN(fx_curious_vars));
        break;
    case EFFECT_WHISTLE:
        play_random_variant(effect, fx_whistle_vars, FX_LEN(fx_whistle_vars));
        break;

    /* 3. Alarmas de Estudio / Descanso Visual (3 variantes anti-repetición) */
    case EFFECT_STUDY_ALARM:
        play_random_variant(effect, fx_study_alarm_vars, FX_LEN(fx_study_alarm_vars));
        break;
    case EFFECT_EYE20_CHIME:
        play_random_variant(effect, fx_eye20_vars, FX_LEN(fx_eye20_vars));
        break;

    default:
        break;
    }
}

/* ============================================================================
 * SINTETIZADOR VOCAL DINÁMICO ESTILO R2-D2 / M-O (WALL-E)
 * ============================================================================ */

void robot_audio_speak_r2d2(const char *text, uint8_t level)
{
    if (!audio_enabled)
        return;

    if (!voice_queue)
        return;

    voice_request_t request = {.level = level};
    if (text)
        snprintf(request.text, sizeof(request.text), "%s", text);

    /* Reemplaza una petición aún pendiente; nunca sintetizar desde Tmr Svc. */
    (void)xQueueOverwrite(voice_queue, &request);
}

static void synthesize_r2d2(const char *text, uint8_t level)
{
    if (!audio_enabled)
        return;

    /* No reemplazar partituras dedicadas, alarma, campanilla ni música de banda. */
    if (sound_engine_is_playing())
        return;

    sound_note_t voice_buf[VOICE_BUF_MAX_NOTES];

    uint8_t syllables = 0;
    bool is_question = false;
    bool is_exclaim = false;
    uint32_t word_hashes[VOICE_BUF_MAX_NOTES / 4] = {0};
    uint8_t word_lengths[VOICE_BUF_MAX_NOTES / 4] = {0};
    uint8_t syllable_word[VOICE_BUF_MAX_NOTES / 4] = {0};
    uint8_t syllable_count = 0;
    uint8_t word_count = 0;
    uint32_t seed = 2166136261UL;

    if (text && text[0] != '\0')
    {
        /* Ignora espacios finales de relleno usados para scroll en OLED */
        size_t len = strlen(text);
        while (len > 0 && text[len - 1] == ' ')
            len--;

        is_question = (strchr(text, '?') != NULL);
        is_exclaim  = (strchr(text, '!') != NULL);

        for (size_t i = 0; i < len && word_count < VOICE_BUF_MAX_NOTES / 4;)
        {
            while (i < len && (text[i] == ' ' || text[i] == '\t')) i++;
            if (i >= len) break;
            uint32_t hash = 2166136261UL;
            uint8_t vowels = 0;
            uint8_t word_len = 0;
            while (i < len && text[i] != ' ' && text[i] != '\t')
            {
                unsigned char ch = (unsigned char)text[i++];
                if (ch >= 'A' && ch <= 'Z') ch = (unsigned char)(ch + ('a' - 'A'));
                hash = (hash ^ ch) * 16777619UL;
                if (ch == 'a' || ch == 'e' || ch == 'i' || ch == 'o' || ch == 'u' || ch == 'y')
                    vowels++;
                word_len++;
            }
            if (vowels == 0) vowels = 1;
            word_hashes[word_count] = hash;
            word_lengths[word_count] = word_len;
            seed = (seed ^ hash) * 16777619UL;
            for (uint8_t v = 0; v < vowels && syllable_count < VOICE_BUF_MAX_NOTES / 4; v++)
                syllable_word[syllable_count++] = word_count;
            word_count++;
        }
        syllables = syllable_count;
        if (syllables == 0) syllables = 1;
    }
    else
    {
        /* Balbuceo sin texto: se permite semilla aleatoria; las palabras sí son deterministas. */
        syllables = (uint8_t)(5 + (esp_random() % 4));
        seed = esp_random();
        is_question = ((esp_random() % 100) < 45);
    }

    /* Escala brillante estilo R2-D2 / M-O (Mi5 a Sol6) */
    static const uint16_t mo_scale[] = {659, 740, 831, 988, 1109, 1318, 1480, 1661};
    const uint8_t scale_len = (uint8_t)(sizeof(mo_scale) / sizeof(mo_scale[0]));

    uint8_t idx = 0;
    /* Nivel 1 suena más agudo/cachorro; Niveles 3-4 usan registro más cálido */
    uint16_t base_shift = (level <= 1) ? 140 : ((level == 2) ? 60 : 0);

    for (uint8_t s = 0; s < syllables && (idx + 4) <= VOICE_BUF_MAX_NOTES; s++)
    {
        uint32_t syllable_hash = seed ^ ((uint32_t)s * 0x9E3779B9UL);
        uint8_t w = (text && word_count) ? syllable_word[s] : 0;
        if (text && word_count)
            syllable_hash ^= word_hashes[w] ^ ((uint32_t)word_lengths[w] << 16);
        syllable_hash ^= syllable_hash >> 16;
        syllable_hash *= 0x7FEB352DUL;
        syllable_hash ^= syllable_hash >> 15;
        uint8_t p_idx = (uint8_t)(syllable_hash % scale_len);
        uint32_t contour = (syllable_hash >> 8) % 3; /* Curva reproducible por sílaba */

        uint16_t f1, f2, f3;
        if (contour == 0)
        {
            uint8_t i1 = (p_idx > 4) ? 4 : p_idx;
            f1 = mo_scale[i1] + base_shift;
            f2 = mo_scale[i1 + 1] + base_shift;
            f3 = mo_scale[i1 + 3] + base_shift;
        }
        else if (contour == 1)
        {
            uint8_t i1 = (p_idx < 3) ? 3 : p_idx;
            f1 = mo_scale[i1] + base_shift;
            f2 = mo_scale[i1 - 1] + base_shift;
            f3 = mo_scale[i1 - 3] + base_shift;
        }
        else
        {
            uint8_t i1 = (p_idx > 5) ? 5 : p_idx;
            f1 = mo_scale[i1] + base_shift;
            f2 = mo_scale[i1 + 2] + base_shift;
            f3 = mo_scale[i1] + base_shift;
        }

        if (s == syllables - 1)
        {
            if (is_question)
            {
                f1 = 988 + base_shift;
                f2 = 1318 + base_shift;
                f3 = 1661 + base_shift;
            }
            else if (is_exclaim)
            {
                f1 = 1480 + base_shift;
                f2 = 1175 + base_shift;
                f3 = 1568 + base_shift;
            }
        }

        /* Silabas deliberadas: chirp ascendente/descendente tipo R2-D2/M-O, no trino veloz. */
        uint16_t dur1 = (uint16_t)(62 + ((syllable_hash >> 3) % 17));
        uint16_t dur2 = (uint16_t)(70 + ((syllable_hash >> 11) % 19));
        uint16_t dur3 = (uint16_t)(80 + ((syllable_hash >> 19) % 23));

        voice_buf[idx++] = (sound_note_t){f1, dur1};
        voice_buf[idx++] = (sound_note_t){f2, dur2};
        voice_buf[idx++] = (sound_note_t){f3, dur3};

        bool word_end = (text && word_count && s + 1U < syllables &&
                 syllable_word[s] != syllable_word[s + 1U]);
        uint16_t gap = (s == syllables - 1)
                           ? 220
                           : (word_end ? 125 : (uint16_t)(55 + ((syllable_hash >> 5) % 26)));
        voice_buf[idx++] = (sound_note_t){0, gap};
    }

    sound_engine_play(voice_buf, idx);
}

/* ============================================================================
 * REPRODUCCIÓN MUSICAL (SOLISTA Y BANDA SINCRONIZADA ESP-NOW)
 * ============================================================================ */

void robot_audio_play_diablada(int index)
{
    if (!audio_enabled)
        return;

    switch (index)
    {
    case 0:
        sound_engine_play(diablada_partitura, sizeof(diablada_partitura) / sizeof(sound_note_t));
        break;
    case 1:
        sound_engine_play(viva_san_jose_partitura, sizeof(viva_san_jose_partitura) / sizeof(sound_note_t));
        break;
    default:
        ESP_LOGW(TAG, "Canción %d no implementada", index);
        break;
    }
}

void robot_audio_play_band(int song_index, uint8_t role)
{
    if (!audio_enabled)
        return;

    uint8_t effective_role = role % 4;
    ESP_LOGI(TAG, "Banda Carnaval -> Cancion=%d | Rol=%d", song_index, effective_role);

    switch (effective_role)
    {
    case 0:
        sound_engine_play_managed(banda_trompeta1, sizeof(banda_trompeta1) / sizeof(sound_note_t), true);
        break;
    case 1:
        sound_engine_play_managed(banda_baritono, sizeof(banda_baritono) / sizeof(sound_note_t), true);
        break;
    case 2:
        sound_engine_play_managed(banda_bombardino, sizeof(banda_bombardino) / sizeof(sound_note_t), true);
        break;
    case 3:
        sound_engine_play_managed(banda_percusion, sizeof(banda_percusion) / sizeof(sound_note_t), true);
        break;
    }
}
