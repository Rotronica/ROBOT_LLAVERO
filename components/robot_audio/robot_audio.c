/**
 * @file robot_audio.c
 * @brief Implementación del controlador de audio, reproductor de partituras y
 *        sintetizador vocal dinámico estilo R2-D2 / M-O (WALL-E).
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

/** @brief Buffer en RAM para sintetizar secuencias silábicas R2-D2 / M-O en tiempo real. */
static sound_note_t dynamic_voice_buf[18];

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
 * REPRODUCCIÓN DE EFECTOS PREDEFINIDOS (`audio_effects.h`)
 * ============================================================================ */

void robot_audio_play_effect(audio_effect_t effect)
{
    if (!audio_enabled)
        return;

    switch (effect)
    {
    case EFFECT_STARTUP:     sound_engine_play(fx_startup_notes,     FX_LEN(fx_startup_notes));     break;
    case EFFECT_CLICK:       sound_engine_play(fx_click_notes,       FX_LEN(fx_click_notes));       break;
    case EFFECT_OK:          sound_engine_play(fx_ok_notes,          FX_LEN(fx_ok_notes));          break;
    case EFFECT_CRY:         sound_engine_play(fx_cry_notes,         FX_LEN(fx_cry_notes));         break;
    case EFFECT_SLEEP:       sound_engine_play(fx_sleep_notes,       FX_LEN(fx_sleep_notes));       break;
    case EFFECT_HAPPY_1:     sound_engine_play(fx_happy_1_notes,     FX_LEN(fx_happy_1_notes));     break;
    case EFFECT_HAPPY_2:     sound_engine_play(fx_happy_2_notes,     FX_LEN(fx_happy_2_notes));     break;
    case EFFECT_HAPPY_3:     sound_engine_play(fx_happy_3_notes,     FX_LEN(fx_happy_3_notes));     break;
    case EFFECT_LOVE:        sound_engine_play(fx_love_notes,        FX_LEN(fx_love_notes));        break;
    case EFFECT_NEUTRAL:     sound_engine_play(fx_neutral_notes,     FX_LEN(fx_neutral_notes));     break;
    case EFFECT_DIZZY:       sound_engine_play(fx_dizzy_notes,       FX_LEN(fx_dizzy_notes));       break;
    case EFFECT_WAKEUP:      sound_engine_play(fx_wakeup_notes,      FX_LEN(fx_wakeup_notes));      break;
    case EFFECT_ANGRY:       sound_engine_play(fx_angry_notes,       FX_LEN(fx_angry_notes));       break;
    case EFFECT_CURIOUS:     sound_engine_play(fx_curious_notes,     FX_LEN(fx_curious_notes));     break;
    case EFFECT_WHISTLE:     sound_engine_play(fx_whistle_notes,     FX_LEN(fx_whistle_notes));     break;
    case EFFECT_STUDY_ALARM: sound_engine_play(fx_study_alarm_notes, FX_LEN(fx_study_alarm_notes)); break;
    case EFFECT_EYE20_CHIME: sound_engine_play(fx_eye20_chime_notes, FX_LEN(fx_eye20_chime_notes)); break;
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

    uint8_t syllables = 3;
    bool is_question = false;
    bool is_exclaim = false;

    if (text && text[0] != '\0')
    {
        size_t len = strlen(text);
        syllables = (uint8_t)(len / 4U);
        if (syllables < 3) syllables = 3;
        if (syllables > 6) syllables = 6;

        is_question = (strchr(text, '?') != NULL);
        is_exclaim  = (strchr(text, '!') != NULL);
    }
    else
    {
        /* Nivel 1 (sin texto): gorjeos espontáneos de 2 a 4 sílabas */
        syllables = (uint8_t)(2 + (esp_random() % 3));
        is_question = ((esp_random() % 100) < 40);
    }

    /* Escala pentatónica brillante estilo M-O / R2-D2 */
    static const uint16_t mo_scale[] = {659, 740, 880, 988, 1175, 1318, 1480};
    uint8_t scale_len = sizeof(mo_scale) / sizeof(mo_scale[0]);

    uint8_t idx = 0;
    uint16_t base_shift = (level <= 1) ? 120 : 0; /* Nivel 1 suena más agudo/cachorro */

    for (uint8_t s = 0; s < syllables && (idx + 3) < 18; s++)
    {
        uint16_t f1 = mo_scale[esp_random() % scale_len] + base_shift;
        uint16_t f2 = mo_scale[esp_random() % scale_len] + base_shift;

        /* Entonación final según signo de puntuación */
        if (s == syllables - 1)
        {
            if (is_question)
            {
                f1 = 988 + base_shift;
                f2 = 1480 + base_shift;
            }
            else if (is_exclaim)
            {
                f1 = 1318 + base_shift;
                f2 = 880 + base_shift;
            }
        }

        uint16_t dur1 = (uint16_t)(28 + (esp_random() % 22));
        uint16_t dur2 = (uint16_t)(32 + (esp_random() % 28));

        dynamic_voice_buf[idx++] = (sound_note_t){f1, dur1};
        dynamic_voice_buf[idx++] = (sound_note_t){f2, dur2};
        dynamic_voice_buf[idx++] = (sound_note_t){0, (uint16_t)(20 + (esp_random() % 25))};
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
