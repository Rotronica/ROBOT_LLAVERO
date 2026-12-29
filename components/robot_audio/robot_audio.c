/**
 * @file robot_audio.c
 * @brief Implementación del controlador de audio, selector aleatorio anti-repetición
 *        de variantes (`audio_effects.h`) y sintetizador vocal dinámico estilo
 *        R2-D2 / M-O (WALL-E) sincronizado con la lectura del texto en pantalla.
 */

#include "robot_audio.h"
#include "audio_effects.h"
#include "sound_engine.h"
#include "melody_diablada.h"
#include "banda_carnaval.h"
#include "robot_settings_nvs.h"

#include "esp_log.h"
#include "esp_random.h"
#include <string.h>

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
 *        56 notas permiten hasta 13 sílabas completas (~1.8 a 2.7 segundos),
 *        acompañando el tiempo de lectura del texto en la franja amarilla.
 */
#define VOICE_BUF_MAX_NOTES 56
static sound_note_t dynamic_voice_buf[VOICE_BUF_MAX_NOTES];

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

    uint8_t syllables = 7;
    bool is_question = false;
    bool is_exclaim = false;

    if (text && text[0] != '\0')
    {
        /* Ignora espacios finales de relleno usados para scroll en OLED */
        size_t len = strlen(text);
        while (len > 0 && text[len - 1] == ' ')
            len--;

        /* Escala entre 7 y 12 sílabas (~1.8 s a 2.7 s) para acompañar el texto en pantalla */
        syllables = (uint8_t)((len * 2U) / 3U);
        if (syllables < 7)  syllables = 7;
        if (syllables > 12) syllables = 12;

        is_question = (strchr(text, '?') != NULL);
        is_exclaim  = (strchr(text, '!') != NULL);
    }
    else
    {
        /* Nivel 1 (sin texto): parloteo expresivo de 5 a 8 sílabas (~1.3 s a 1.9 s) */
        syllables = (uint8_t)(5 + (esp_random() % 4));
        is_question = ((esp_random() % 100) < 45);
    }

    /* Escala brillante estilo R2-D2 / M-O (Mi5 a Sol6) */
    static const uint16_t mo_scale[] = {659, 740, 831, 988, 1109, 1318, 1480, 1661};
    const uint8_t scale_len = (uint8_t)(sizeof(mo_scale) / sizeof(mo_scale[0]));

    uint8_t idx = 0;
    /* Nivel 1 suena más agudo/cachorro; Niveles 3-4 usan registro más cálido */
    uint16_t base_shift = (level <= 1) ? 140 : ((level == 2) ? 60 : 0);

    for (uint8_t s = 0; s < syllables && (idx + 4) < VOICE_BUF_MAX_NOTES; s++)
    {
        uint8_t p_idx = (uint8_t)(esp_random() % scale_len);
        uint32_t contour = esp_random() % 3; /* 0=glissando sube, 1=glissando baja, 2=trino M-O */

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

        uint16_t dur1 = (uint16_t)(50 + (esp_random() % 20));
        uint16_t dur2 = (uint16_t)(55 + (esp_random() % 20));
        uint16_t dur3 = (uint16_t)(65 + (esp_random() % 25));

        dynamic_voice_buf[idx++] = (sound_note_t){f1, dur1};
        dynamic_voice_buf[idx++] = (sound_note_t){f2, dur2};
        dynamic_voice_buf[idx++] = (sound_note_t){f3, dur3};

        uint16_t gap = (s == syllables - 1)
                           ? 180
                           : (uint16_t)(55 + (esp_random() % 45));
        dynamic_voice_buf[idx++] = (sound_note_t){0, gap};
    }

    sound_engine_play(dynamic_voice_buf, idx);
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
        sound_engine_play(banda_trompeta1, sizeof(banda_trompeta1) / sizeof(sound_note_t));
        break;
    case 1:
        sound_engine_play(banda_baritono, sizeof(banda_baritono) / sizeof(sound_note_t));
        break;
    case 2:
        sound_engine_play(banda_bombardino, sizeof(banda_bombardino) / sizeof(sound_note_t));
        break;
    case 3:
        sound_engine_play(banda_percusion, sizeof(banda_percusion) / sizeof(sound_note_t));
        break;
    }
}
