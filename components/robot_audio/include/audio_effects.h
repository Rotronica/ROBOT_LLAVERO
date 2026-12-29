/**
 * @file audio_effects.h
 * @brief Banco de partituras (`sound_note_t[]`) de efectos emocionales, silbidos,
 *        gruñidos y alarmas de estudio para el buzzer pasivo de Ignacio.
 *
 * DISEÑO ACÚSTICO PARA BUZZER PASIVO (ESTILO R2-D2 / M-O):
 * - Notas de 45–150 ms para permitir resonancia real en el buzzer pasivo.
 * - Barridos de frecuencia (glissandos) + pausas expresivas entre sílabas.
 * - 6 variantes por emoción en Flash/ROM (`static const`) con selección
 *   aleatoria anti-repetición en `robot_audio.c`.
 */

#pragma once

#include <stdint.h>
#include "sound_engine.h"

/** @brief Calcula la cantidad de elementos de un arreglo estático. */
#define FX_LEN(arr) (sizeof(arr) / sizeof((arr)[0]))

/** @brief Descriptor de una variante sonora almacenada en Flash. */
typedef struct
{
    const sound_note_t *notes;
    uint16_t len;
} sound_variant_t;

/* ============================================================================
 * 1. EFECTOS DE SISTEMA E INTERFAZ
 * ============================================================================ */

static const sound_note_t fx_startup_notes[] = {
    {440, 200}, {523, 150}, {659, 200}, {0, 100},
    {880, 300}, {0, 100}, {1046, 500}, {1318, 800}
};

static const sound_note_t fx_click_notes[] = {
    {1200, 25}, {0, 10}
};

static const sound_note_t fx_ok_v1[] = {
    {1046, 110}, {0, 25}, {1318, 180}
};
static const sound_note_t fx_ok_v2[] = {
    {1175, 100}, {0, 25}, {1480, 175}
};
static const sound_variant_t fx_ok_vars[] = {
    {fx_ok_v1, FX_LEN(fx_ok_v1)},
    {fx_ok_v2, FX_LEN(fx_ok_v2)}
};

/* ============================================================================
 * 2. EFECTOS EMOCIONALES Y VOCALES ESTILO R2-D2 / M-O (6 VARIANTES CADA UNO)
 * ============================================================================ */

/** @brief 6 variantes de SOLLOZO TRISTE (`EFFECT_CRY`). */
static const sound_note_t fx_cry_v1[] = {
    {620, 90}, {650, 90}, {610, 110}, {0, 120},
    {784, 70}, {740, 70}, {698, 90}, {659, 120},
    {640, 50}, {659, 50}, {622, 160}, {0, 160},
    {587, 80}, {523, 120}, {494, 150}, {466, 220}, {0, 300}
};
static const sound_note_t fx_cry_v2[] = {
    {698, 85}, {740, 85}, {659, 110}, {0, 110},
    {622, 75}, {587, 85}, {554, 110}, {0, 140},
    {523, 60}, {554, 60}, {494, 140}, {440, 220}, {0, 300}
};
static const sound_note_t fx_cry_v3[] = {
    {587, 90}, {622, 90}, {554, 110}, {0, 120},
    {740, 70}, {659, 80}, {587, 110}, {0, 150},
    {523, 75}, {466, 130}, {415, 220}, {0, 300}
};
static const sound_note_t fx_cry_v4[] = {
    {659, 80}, {698, 80}, {622, 100}, {0, 110},
    {831, 65}, {740, 75}, {659, 100}, {587, 130}, {0, 140},
    {554, 60}, {587, 60}, {523, 150}, {466, 210}, {0, 300}
};
static const sound_note_t fx_cry_v5[] = {
    {554, 95}, {587, 95}, {523, 115}, {0, 120},
    {698, 70}, {622, 80}, {554, 110}, {0, 150},
    {494, 80}, {440, 140}, {392, 220}, {0, 300}
};
static const sound_note_t fx_cry_v6[] = {
    {740, 80}, {784, 80}, {698, 105}, {0, 115},
    {659, 75}, {587, 85}, {523, 120}, {0, 140},
    {494, 55}, {523, 55}, {466, 150}, {415, 220}, {0, 300}
};
static const sound_variant_t fx_cry_vars[] = {
    {fx_cry_v1, FX_LEN(fx_cry_v1)}, {fx_cry_v2, FX_LEN(fx_cry_v2)},
    {fx_cry_v3, FX_LEN(fx_cry_v3)}, {fx_cry_v4, FX_LEN(fx_cry_v4)},
    {fx_cry_v5, FX_LEN(fx_cry_v5)}, {fx_cry_v6, FX_LEN(fx_cry_v6)}
};

/** @brief 6 variantes de RONQUIDO / SUEÑO (`EFFECT_SLEEP`). */
static const sound_note_t fx_sleep_v1[] = {
    {180, 130}, {195, 130}, {210, 140}, {225, 150}, {240, 130}, {0, 220},
    {210, 55}, {190, 55}, {205, 55}, {185, 55}, {195, 55}, {175, 55},
    {180, 70}, {165, 70}, {160, 140}, {0, 400}
};
static const sound_note_t fx_sleep_v2[] = {
    {195, 125}, {215, 135}, {235, 145}, {250, 140}, {0, 210},
    {220, 55}, {195, 55}, {215, 55}, {190, 55}, {175, 70}, {155, 145}, {0, 400}
};
static const sound_note_t fx_sleep_v3[] = {
    {165, 135}, {185, 135}, {205, 145}, {220, 140}, {0, 220},
    {195, 60}, {175, 60}, {190, 60}, {170, 60}, {155, 75}, {145, 150}, {0, 400}
};
static const sound_note_t fx_sleep_v4[] = {
    {205, 120}, {225, 130}, {245, 140}, {260, 135}, {0, 200},
    {230, 55}, {205, 55}, {220, 55}, {195, 55}, {180, 70}, {165, 140}, {0, 400}
};
static const sound_note_t fx_sleep_v5[] = {
    {175, 130}, {190, 130}, {210, 140}, {230, 145}, {0, 215},
    {200, 55}, {180, 55}, {195, 55}, {175, 55}, {165, 70}, {150, 145}, {0, 400}
};
static const sound_note_t fx_sleep_v6[] = {
    {190, 125}, {205, 135}, {225, 145}, {240, 140}, {0, 210},
    {215, 55}, {190, 55}, {210, 55}, {185, 55}, {170, 70}, {155, 145}, {0, 400}
};
static const sound_variant_t fx_sleep_vars[] = {
    {fx_sleep_v1, FX_LEN(fx_sleep_v1)}, {fx_sleep_v2, FX_LEN(fx_sleep_v2)},
    {fx_sleep_v3, FX_LEN(fx_sleep_v3)}, {fx_sleep_v4, FX_LEN(fx_sleep_v4)},
    {fx_sleep_v5, FX_LEN(fx_sleep_v5)}, {fx_sleep_v6, FX_LEN(fx_sleep_v6)}
};

/** @brief 6 variantes de CARICIA 1 (`EFFECT_HAPPY_1` - Gorjeo tierno M-O / R2-D2). */
static const sound_note_t fx_happy_1_v1[] = {
    {587, 65}, {698, 65}, {880, 85}, {1046, 120}, {0, 110},
    {988, 55}, {1175, 55}, {988, 55}, {1318, 95}, {1175, 75}, {0, 100},
    {784, 65}, {880, 65}, {1046, 80}, {1397, 150}, {1318, 110}, {0, 220}
};
static const sound_note_t fx_happy_1_v2[] = {
    {659, 60}, {784, 60}, {988, 80}, {1175, 115}, {0, 105},
    {1046, 55}, {1318, 55}, {1046, 55}, {1480, 95}, {1318, 75}, {0, 100},
    {880, 65}, {988, 65}, {1175, 80}, {1568, 145}, {1480, 105}, {0, 220}
};
static const sound_note_t fx_happy_1_v3[] = {
    {523, 65}, {659, 65}, {784, 85}, {988, 115}, {0, 110},
    {880, 55}, {1046, 55}, {880, 55}, {1175, 95}, {1046, 75}, {0, 100},
    {698, 65}, {880, 65}, {1046, 80}, {1318, 145}, {1175, 105}, {0, 220}
};
static const sound_note_t fx_happy_1_v4[] = {
    {740, 60}, {880, 60}, {1046, 80}, {1318, 115}, {0, 100},
    {1175, 55}, {988, 55}, {1175, 55}, {1480, 95}, {1318, 75}, {0, 100},
    {988, 65}, {1175, 65}, {1318, 80}, {1661, 145}, {1480, 105}, {0, 220}
};
static const sound_note_t fx_happy_1_v5[] = {
    {622, 65}, {740, 65}, {932, 85}, {1109, 115}, {0, 105},
    {932, 55}, {1109, 55}, {1397, 95}, {1245, 75}, {0, 100},
    {831, 65}, {932, 65}, {1109, 80}, {1480, 145}, {1397, 105}, {0, 220}
};
static const sound_note_t fx_happy_1_v6[] = {
    {698, 60}, {831, 60}, {1046, 80}, {1245, 115}, {0, 105},
    {1109, 55}, {1318, 55}, {1109, 55}, {1568, 95}, {1397, 75}, {0, 100},
    {932, 65}, {1046, 65}, {1245, 80}, {1661, 145}, {1568, 105}, {0, 220}
};
static const sound_variant_t fx_happy_1_vars[] = {
    {fx_happy_1_v1, FX_LEN(fx_happy_1_v1)}, {fx_happy_1_v2, FX_LEN(fx_happy_1_v2)},
    {fx_happy_1_v3, FX_LEN(fx_happy_1_v3)}, {fx_happy_1_v4, FX_LEN(fx_happy_1_v4)},
    {fx_happy_1_v5, FX_LEN(fx_happy_1_v5)}, {fx_happy_1_v6, FX_LEN(fx_happy_1_v6)}
};
/** @brief 6 variantes de CARICIA 2 (`EFFECT_HAPPY_2` - Ronroneo + frase R2-D2). */
static const sound_note_t fx_happy_2_v1[] = {
    {330, 55}, {392, 55}, {349, 55}, {415, 55}, {330, 55}, {392, 65}, {0, 100},
    {659, 65}, {784, 65}, {988, 75}, {1175, 110}, {1046, 85}, {0, 105},
    {880, 70}, {1046, 70}, {1318, 130}, {1175, 95}, {988, 120}, {0, 220}
};
static const sound_note_t fx_happy_2_v2[] = {
    {349, 55}, {415, 55}, {370, 55}, {440, 55}, {349, 55}, {415, 65}, {0, 100},
    {698, 65}, {831, 65}, {1046, 75}, {1245, 110}, {1109, 85}, {0, 105},
    {932, 70}, {1109, 70}, {1397, 130}, {1245, 95}, {1046, 120}, {0, 220}
};
static const sound_note_t fx_happy_2_v3[] = {
    {294, 55}, {349, 55}, {311, 55}, {370, 55}, {294, 55}, {349, 65}, {0, 100},
    {587, 65}, {698, 65}, {880, 75}, {1046, 110}, {932, 85}, {0, 105},
    {784, 70}, {932, 70}, {1175, 130}, {1046, 95}, {880, 120}, {0, 220}
};
static const sound_note_t fx_happy_2_v4[] = {
    {370, 55}, {440, 55}, {392, 55}, {466, 55}, {370, 55}, {440, 65}, {0, 100},
    {740, 65}, {880, 65}, {1109, 75}, {1318, 110}, {1175, 85}, {0, 105},
    {988, 70}, {1175, 70}, {1480, 130}, {1318, 95}, {1109, 120}, {0, 220}
};
static const sound_note_t fx_happy_2_v5[] = {
    {311, 55}, {370, 55}, {330, 55}, {392, 55}, {311, 55}, {370, 65}, {0, 100},
    {622, 65}, {740, 65}, {932, 75}, {1109, 110}, {988, 85}, {0, 105},
    {831, 70}, {988, 70}, {1245, 130}, {1109, 95}, {932, 120}, {0, 220}
};
static const sound_note_t fx_happy_2_v6[] = {
    {392, 55}, {466, 55}, {415, 55}, {494, 55}, {392, 55}, {466, 65}, {0, 100},
    {784, 65}, {932, 65}, {1175, 75}, {1397, 110}, {1245, 85}, {0, 105},
    {1046, 70}, {1245, 70}, {1568, 130}, {1397, 95}, {1175, 120}, {0, 220}
};
static const sound_variant_t fx_happy_2_vars[] = {
    {fx_happy_2_v1, FX_LEN(fx_happy_2_v1)}, {fx_happy_2_v2, FX_LEN(fx_happy_2_v2)},
    {fx_happy_2_v3, FX_LEN(fx_happy_2_v3)}, {fx_happy_2_v4, FX_LEN(fx_happy_2_v4)},
    {fx_happy_2_v5, FX_LEN(fx_happy_2_v5)}, {fx_happy_2_v6, FX_LEN(fx_happy_2_v6)}
};

/** @brief 6 variantes de CARICIA 3 (`EFFECT_HAPPY_3` - Risita robótica aguda). */
static const sound_note_t fx_happy_3_v1[] = {
    {988, 55}, {1175, 55}, {1397, 65}, {1175, 55}, {1480, 95}, {0, 105},
    {1046, 50}, {1318, 50}, {1568, 60}, {1318, 50}, {1760, 95}, {0, 115},
    {1318, 65}, {1175, 65}, {988, 75}, {1175, 80}, {1480, 155}, {0, 220}
};
static const sound_note_t fx_happy_3_v2[] = {
    {1046, 55}, {1245, 55}, {1480, 65}, {1245, 55}, {1568, 95}, {0, 105},
    {1109, 50}, {1397, 50}, {1661, 60}, {1397, 50}, {1865, 95}, {0, 115},
    {1397, 65}, {1245, 65}, {1046, 75}, {1245, 80}, {1568, 155}, {0, 220}
};
static const sound_note_t fx_happy_3_v3[] = {
    {880, 55}, {1046, 55}, {1318, 65}, {1046, 55}, {1397, 95}, {0, 105},
    {988, 50}, {1175, 50}, {1480, 60}, {1175, 50}, {1661, 95}, {0, 115},
    {1175, 65}, {1046, 65}, {880, 75}, {1046, 80}, {1397, 155}, {0, 220}
};
static const sound_note_t fx_happy_3_v4[] = {
    {1109, 55}, {1318, 55}, {1568, 65}, {1318, 55}, {1661, 95}, {0, 105},
    {1175, 50}, {1480, 50}, {1760, 60}, {1480, 50}, {1976, 95}, {0, 115},
    {1480, 65}, {1318, 65}, {1109, 75}, {1318, 80}, {1661, 155}, {0, 220}
};
static const sound_note_t fx_happy_3_v5[] = {
    {932, 55}, {1109, 55}, {1318, 65}, {1109, 55}, {1397, 95}, {0, 105},
    {988, 50}, {1245, 50}, {1480, 60}, {1245, 50}, {1661, 95}, {0, 115},
    {1245, 65}, {1109, 65}, {932, 75}, {1109, 80}, {1397, 155}, {0, 220}
};
static const sound_note_t fx_happy_3_v6[] = {
    {1046, 55}, {1318, 55}, {1568, 65}, {1318, 55}, {1661, 95}, {0, 105},
    {1175, 50}, {1397, 50}, {1760, 60}, {1397, 50}, {1865, 95}, {0, 115},
    {1397, 65}, {1245, 65}, {1046, 75}, {1318, 80}, {1661, 155}, {0, 220}
};
static const sound_variant_t fx_happy_3_vars[] = {
    {fx_happy_3_v1, FX_LEN(fx_happy_3_v1)}, {fx_happy_3_v2, FX_LEN(fx_happy_3_v2)},
    {fx_happy_3_v3, FX_LEN(fx_happy_3_v3)}, {fx_happy_3_v4, FX_LEN(fx_happy_3_v4)},
    {fx_happy_3_v5, FX_LEN(fx_happy_3_v5)}, {fx_happy_3_v6, FX_LEN(fx_happy_3_v6)}
};

/** @brief 6 variantes de AMOR / ÉXTASIS (`EFFECT_LOVE`). */
static const sound_note_t fx_love_v1[] = {
    {294, 50}, {349, 50}, {311, 50}, {370, 50}, {330, 50}, {392, 60}, {0, 95},
    {587, 70}, {698, 70}, {880, 80}, {1046, 95}, {1318, 140}, {0, 100},
    {1175, 60}, {1245, 60}, {1175, 60}, {1245, 60}, {1318, 120}, {0, 90},
    {1046, 85}, {988, 95}, {880, 115}, {784, 150}, {0, 220}
};
static const sound_note_t fx_love_v2[] = {
    {330, 50}, {392, 50}, {349, 50}, {415, 50}, {370, 50}, {440, 60}, {0, 95},
    {659, 70}, {784, 70}, {988, 80}, {1175, 95}, {1480, 140}, {0, 100},
    {1318, 60}, {1397, 60}, {1318, 60}, {1397, 60}, {1480, 120}, {0, 90},
    {1175, 85}, {1109, 95}, {988, 115}, {880, 150}, {0, 220}
};
static const sound_note_t fx_love_v3[] = {
    {262, 50}, {311, 50}, {277, 50}, {330, 50}, {294, 50}, {349, 60}, {0, 95},
    {523, 70}, {622, 70}, {784, 80}, {932, 95}, {1175, 140}, {0, 100},
    {1046, 60}, {1109, 60}, {1046, 60}, {1109, 60}, {1175, 120}, {0, 90},
    {932, 85}, {880, 95}, {784, 115}, {698, 150}, {0, 220}
};
static const sound_note_t fx_love_v4[] = {
    {311, 50}, {370, 50}, {330, 50}, {392, 50}, {349, 50}, {415, 60}, {0, 95},
    {622, 70}, {740, 70}, {932, 80}, {1109, 95}, {1397, 140}, {0, 100},
    {1245, 60}, {1318, 60}, {1245, 60}, {1318, 60}, {1397, 120}, {0, 90},
    {1109, 85}, {1046, 95}, {932, 115}, {831, 150}, {0, 220}
};
static const sound_note_t fx_love_v5[] = {
    {349, 50}, {415, 50}, {370, 50}, {440, 50}, {392, 50}, {466, 60}, {0, 95},
    {698, 70}, {831, 70}, {1046, 80}, {1245, 95}, {1568, 140}, {0, 100},
    {1397, 60}, {1480, 60}, {1397, 60}, {1480, 60}, {1568, 120}, {0, 90},
    {1245, 85}, {1175, 95}, {1046, 115}, {932, 150}, {0, 220}
};
static const sound_note_t fx_love_v6[] = {
    {277, 50}, {330, 50}, {294, 50}, {349, 50}, {311, 50}, {370, 60}, {0, 95},
    {554, 70}, {659, 70}, {831, 80}, {988, 95}, {1245, 140}, {0, 100},
    {1109, 60}, {1175, 60}, {1109, 60}, {1175, 60}, {1245, 120}, {0, 90},
    {988, 85}, {932, 95}, {831, 115}, {740, 150}, {0, 220}
};
static const sound_variant_t fx_love_vars[] = {
    {fx_love_v1, FX_LEN(fx_love_v1)}, {fx_love_v2, FX_LEN(fx_love_v2)},
    {fx_love_v3, FX_LEN(fx_love_v3)}, {fx_love_v4, FX_LEN(fx_love_v4)},
    {fx_love_v5, FX_LEN(fx_love_v5)}, {fx_love_v6, FX_LEN(fx_love_v6)}
};

/** @brief 6 variantes de GORJEO NEUTRAL (`EFFECT_NEUTRAL`). */
static const sound_note_t fx_neutral_v1[] = {
    {587, 65}, {659, 65}, {784, 90}, {0, 110}, {880, 60}, {740, 75}, {880, 110}, {0, 220}
};
static const sound_note_t fx_neutral_v2[] = {
    {659, 60}, {740, 60}, {880, 90}, {0, 110}, {988, 60}, {831, 75}, {988, 110}, {0, 220}
};
static const sound_note_t fx_neutral_v3[] = {
    {523, 65}, {622, 65}, {740, 90}, {0, 110}, {831, 60}, {698, 75}, {831, 110}, {0, 220}
};
static const sound_note_t fx_neutral_v4[] = {
    {698, 60}, {784, 60}, {932, 90}, {0, 110}, {1046, 60}, {880, 75}, {1046, 110}, {0, 220}
};
static const sound_note_t fx_neutral_v5[] = {
    {554, 65}, {659, 65}, {784, 90}, {0, 110}, {932, 60}, {784, 75}, {932, 110}, {0, 220}
};
static const sound_note_t fx_neutral_v6[] = {
    {622, 60}, {740, 60}, {880, 90}, {0, 110}, {1046, 60}, {880, 75}, {988, 110}, {0, 220}
};
static const sound_variant_t fx_neutral_vars[] = {
    {fx_neutral_v1, FX_LEN(fx_neutral_v1)}, {fx_neutral_v2, FX_LEN(fx_neutral_v2)},
    {fx_neutral_v3, FX_LEN(fx_neutral_v3)}, {fx_neutral_v4, FX_LEN(fx_neutral_v4)},
    {fx_neutral_v5, FX_LEN(fx_neutral_v5)}, {fx_neutral_v6, FX_LEN(fx_neutral_v6)}
};
/** @brief 6 variantes de MAREO / COSQUILLAS (`EFFECT_DIZZY`). */
static const sound_note_t fx_dizzy_v1[] = {
    {523, 55}, {698, 55}, {932, 55}, {1245, 65}, {932, 55}, {698, 55}, {0, 70},
    {587, 50}, {784, 50}, {1046, 50}, {1397, 65}, {1046, 50}, {784, 50}, {0, 80},
    {659, 80}, {554, 80}, {622, 80}, {494, 95}, {523, 95}, {415, 160}, {0, 220}
};
static const sound_note_t fx_dizzy_v2[] = {
    {587, 55}, {784, 55}, {1046, 55}, {1397, 65}, {1046, 55}, {784, 55}, {0, 70},
    {659, 50}, {880, 50}, {1175, 50}, {1568, 65}, {1175, 50}, {880, 50}, {0, 80},
    {740, 80}, {622, 80}, {698, 80}, {554, 95}, {587, 95}, {466, 160}, {0, 220}
};
static const sound_note_t fx_dizzy_v3[] = {
    {494, 55}, {659, 55}, {880, 55}, {1175, 65}, {880, 55}, {659, 55}, {0, 70},
    {554, 50}, {740, 50}, {988, 50}, {1318, 65}, {988, 50}, {740, 50}, {0, 80},
    {622, 80}, {523, 80}, {587, 80}, {466, 95}, {494, 95}, {392, 160}, {0, 220}
};
static const sound_note_t fx_dizzy_v4[] = {
    {622, 55}, {831, 55}, {1109, 55}, {1480, 65}, {1109, 55}, {831, 55}, {0, 70},
    {698, 50}, {932, 50}, {1245, 50}, {1661, 65}, {1245, 50}, {932, 50}, {0, 80},
    {784, 80}, {659, 80}, {740, 80}, {587, 95}, {622, 95}, {494, 160}, {0, 220}
};
static const sound_note_t fx_dizzy_v5[] = {
    {554, 55}, {740, 55}, {988, 55}, {1318, 65}, {988, 55}, {740, 55}, {0, 70},
    {622, 50}, {831, 50}, {1109, 50}, {1480, 65}, {1109, 50}, {831, 50}, {0, 80},
    {698, 80}, {587, 80}, {659, 80}, {523, 95}, {554, 95}, {440, 160}, {0, 220}
};
static const sound_note_t fx_dizzy_v6[] = {
    {659, 55}, {880, 55}, {1175, 55}, {1568, 65}, {1175, 55}, {880, 55}, {0, 70},
    {740, 50}, {988, 50}, {1318, 50}, {1760, 65}, {1318, 50}, {988, 50}, {0, 80},
    {831, 80}, {698, 80}, {784, 80}, {622, 95}, {659, 95}, {523, 160}, {0, 220}
};
static const sound_variant_t fx_dizzy_vars[] = {
    {fx_dizzy_v1, FX_LEN(fx_dizzy_v1)}, {fx_dizzy_v2, FX_LEN(fx_dizzy_v2)},
    {fx_dizzy_v3, FX_LEN(fx_dizzy_v3)}, {fx_dizzy_v4, FX_LEN(fx_dizzy_v4)},
    {fx_dizzy_v5, FX_LEN(fx_dizzy_v5)}, {fx_dizzy_v6, FX_LEN(fx_dizzy_v6)}
};

/** @brief 6 variantes de DESPERTAR (`EFFECT_WAKEUP` - Bostezo + saludo R2-D2). */
static const sound_note_t fx_wakeup_v1[] = {
    {330, 80}, {392, 80}, {466, 85}, {554, 95}, {659, 120},
    {587, 85}, {494, 95}, {440, 115}, {0, 150},
    {880, 65}, {1046, 65}, {0, 50}, {1175, 75}, {1480, 150}, {0, 200}
};
static const sound_note_t fx_wakeup_v2[] = {
    {294, 90}, {349, 90}, {440, 100}, {523, 120}, {466, 90}, {392, 110}, {0, 140},
    {988, 60}, {1318, 75}, {1568, 150}, {0, 200}
};
static const sound_note_t fx_wakeup_v3[] = {
    {349, 75}, {415, 75}, {494, 85}, {587, 105}, {523, 80}, {440, 100}, {0, 120},
    {784, 55}, {988, 55}, {1175, 65}, {1480, 140}, {0, 200}
};
static const sound_note_t fx_wakeup_v4[] = {
    {311, 85}, {370, 85}, {440, 95}, {523, 115}, {494, 85}, {415, 105}, {0, 130},
    {1046, 65}, {880, 55}, {1175, 65}, {1568, 150}, {0, 200}
};
static const sound_note_t fx_wakeup_v5[] = {
    {330, 70}, {440, 80}, {554, 95}, {659, 115}, {587, 85}, {494, 95}, {0, 120},
    {880, 55}, {1175, 65}, {988, 55}, {1397, 145}, {0, 200}
};
static const sound_note_t fx_wakeup_v6[] = {
    {294, 80}, {370, 80}, {466, 90}, {554, 110}, {494, 85}, {440, 100}, {0, 130},
    {932, 60}, {1109, 60}, {1318, 70}, {1661, 150}, {0, 200}
};
static const sound_variant_t fx_wakeup_vars[] = {
    {fx_wakeup_v1, FX_LEN(fx_wakeup_v1)}, {fx_wakeup_v2, FX_LEN(fx_wakeup_v2)},
    {fx_wakeup_v3, FX_LEN(fx_wakeup_v3)}, {fx_wakeup_v4, FX_LEN(fx_wakeup_v4)},
    {fx_wakeup_v5, FX_LEN(fx_wakeup_v5)}, {fx_wakeup_v6, FX_LEN(fx_wakeup_v6)}
};

/** @brief 6 variantes de GRUÑIDO NOCTURNO (`EFFECT_ANGRY` - "¡Grrr-hmph!"). */
static const sound_note_t fx_angry_v1[] = {
    {220, 65}, {185, 65}, {215, 65}, {175, 65}, {205, 70}, {165, 90}, {0, 110},
    {330, 75}, {277, 80}, {220, 95}, {165, 160}, {0, 220}
};
static const sound_note_t fx_angry_v2[] = {
    {247, 60}, {208, 60}, {233, 60}, {196, 65}, {175, 85}, {0, 100},
    {349, 70}, {294, 75}, {233, 90}, {175, 160}, {0, 220}
};
static const sound_note_t fx_angry_v3[] = {
    {196, 70}, {165, 70}, {190, 70}, {155, 75}, {147, 95}, {0, 110},
    {294, 75}, {247, 85}, {196, 95}, {147, 170}, {0, 220}
};
static const sound_note_t fx_angry_v4[] = {
    {233, 60}, {196, 60}, {220, 60}, {185, 65}, {165, 85}, {0, 95},
    {311, 65}, {262, 65}, {0, 45}, {277, 75}, {185, 160}, {0, 220}
};
static const sound_note_t fx_angry_v5[] = {
    {208, 65}, {175, 65}, {196, 65}, {165, 70}, {155, 90}, {0, 105},
    {330, 65}, {262, 75}, {208, 90}, {155, 165}, {0, 220}
};
static const sound_note_t fx_angry_v6[] = {
    {262, 55}, {220, 55}, {247, 55}, {208, 60}, {185, 85}, {0, 100},
    {370, 70}, {311, 80}, {247, 95}, {185, 160}, {0, 220}
};
static const sound_variant_t fx_angry_vars[] = {
    {fx_angry_v1, FX_LEN(fx_angry_v1)}, {fx_angry_v2, FX_LEN(fx_angry_v2)},
    {fx_angry_v3, FX_LEN(fx_angry_v3)}, {fx_angry_v4, FX_LEN(fx_angry_v4)},
    {fx_angry_v5, FX_LEN(fx_angry_v5)}, {fx_angry_v6, FX_LEN(fx_angry_v6)}
};

/** @brief 6 variantes de CURIOSIDAD M-O / R2-D2 (`EFFECT_CURIOUS`). */
static const sound_note_t fx_curious_v1[] = {
    {659, 65}, {587, 65}, {784, 110}, {0, 130},
    {698, 60}, {831, 60}, {988, 70}, {1175, 80}, {1480, 140}, {0, 45}, {1318, 75}, {0, 220}
};
static const sound_note_t fx_curious_v2[] = {
    {740, 60}, {880, 65}, {784, 80}, {0, 120},
    {831, 55}, {988, 65}, {1175, 75}, {1397, 90}, {1661, 140}, {0, 220}
};
static const sound_note_t fx_curious_v3[] = {
    {587, 65}, {698, 65}, {659, 85}, {0, 110},
    {784, 60}, {932, 65}, {1109, 75}, {1318, 135}, {1175, 75}, {0, 220}
};
static const sound_note_t fx_curious_v4[] = {
    {880, 55}, {740, 65}, {988, 95}, {0, 120},
    {880, 55}, {1046, 60}, {1245, 70}, {1480, 85}, {1760, 135}, {0, 220}
};
static const sound_note_t fx_curious_v5[] = {
    {622, 65}, {740, 65}, {880, 95}, {0, 115},
    {740, 60}, {659, 60}, {831, 70}, {1046, 80}, {1318, 140}, {0, 220}
};
static const sound_note_t fx_curious_v6[] = {
    {784, 60}, {698, 60}, {880, 90}, {0, 125},
    {932, 55}, {1109, 65}, {1318, 75}, {1568, 140}, {1397, 75}, {0, 220}
};
static const sound_variant_t fx_curious_vars[] = {
    {fx_curious_v1, FX_LEN(fx_curious_v1)}, {fx_curious_v2, FX_LEN(fx_curious_v2)},
    {fx_curious_v3, FX_LEN(fx_curious_v3)}, {fx_curious_v4, FX_LEN(fx_curious_v4)},
    {fx_curious_v5, FX_LEN(fx_curious_v5)}, {fx_curious_v6, FX_LEN(fx_curious_v6)}
};

/** @brief 6 variantes de SILBIDO ALEGRE (`EFFECT_WHISTLE`). */
static const sound_note_t fx_whistle_v1[] = {
    {1046, 120}, {1175, 120}, {1318, 200}, {1290, 55}, {1340, 55}, {1318, 140}, {0, 110},
    {1175, 110}, {1046, 130}, {1318, 150}, {1568, 260}, {1540, 60}, {1590, 60}, {1568, 170}, {0, 240}
};
static const sound_note_t fx_whistle_v2[] = {
    {1175, 115}, {1318, 115}, {1480, 190}, {1450, 55}, {1505, 55}, {1480, 130}, {0, 100},
    {1318, 110}, {1175, 120}, {1397, 145}, {1661, 250}, {1630, 55}, {1685, 55}, {1661, 160}, {0, 240}
};
static const sound_note_t fx_whistle_v3[] = {
    {988, 120}, {1175, 120}, {1397, 200}, {1370, 55}, {1420, 55}, {1397, 140}, {0, 110},
    {1175, 110}, {988, 130}, {1175, 145}, {1480, 250}, {1450, 55}, {1505, 55}, {1480, 160}, {0, 240}
};
static const sound_note_t fx_whistle_v4[] = {
    {1318, 110}, {1175, 110}, {1046, 180}, {0, 95},
    {1175, 110}, {1318, 120}, {1568, 240}, {1540, 55}, {1590, 55}, {1568, 160}, {0, 240}
};
static const sound_note_t fx_whistle_v5[] = {
    {1046, 110}, {1318, 110}, {1568, 190}, {1540, 55}, {1590, 55}, {1568, 130}, {0, 105},
    {1397, 110}, {1318, 120}, {1175, 140}, {1318, 240}, {1290, 55}, {1340, 55}, {1318, 150}, {0, 240}
};
static const sound_note_t fx_whistle_v6[] = {
    {880, 120}, {1046, 120}, {1318, 200}, {1290, 55}, {1340, 55}, {1318, 140}, {0, 110},
    {1046, 110}, {1175, 120}, {1397, 150}, {1760, 250}, {1730, 55}, {1785, 55}, {1760, 160}, {0, 240}
};
static const sound_variant_t fx_whistle_vars[] = {
    {fx_whistle_v1, FX_LEN(fx_whistle_v1)}, {fx_whistle_v2, FX_LEN(fx_whistle_v2)},
    {fx_whistle_v3, FX_LEN(fx_whistle_v3)}, {fx_whistle_v4, FX_LEN(fx_whistle_v4)},
    {fx_whistle_v5, FX_LEN(fx_whistle_v5)}, {fx_whistle_v6, FX_LEN(fx_whistle_v6)}
};

/* ============================================================================
 * 3. ALARMAS DE MODO ESTUDIO Y DESCANSO VISUAL (3 VARIANTES CADA UNA)
 * ============================================================================ */

static const sound_note_t fx_study_alarm_v1[] = {
    {523, 110}, {659, 110}, {784, 110}, {1046, 240}, {0, 110},
    {784, 120}, {1046, 140}, {1318, 380}, {0, 200}
};
static const sound_note_t fx_study_alarm_v2[] = {
    {587, 110}, {740, 110}, {880, 110}, {1175, 240}, {0, 110},
    {880, 120}, {1175, 140}, {1480, 380}, {0, 200}
};
static const sound_note_t fx_study_alarm_v3[] = {
    {659, 110}, {831, 110}, {988, 110}, {1318, 240}, {0, 110},
    {988, 120}, {1318, 140}, {1661, 380}, {0, 200}
};
static const sound_variant_t fx_study_alarm_vars[] = {
    {fx_study_alarm_v1, FX_LEN(fx_study_alarm_v1)},
    {fx_study_alarm_v2, FX_LEN(fx_study_alarm_v2)},
    {fx_study_alarm_v3, FX_LEN(fx_study_alarm_v3)}
};

static const sound_note_t fx_eye20_v1[] = {
    {988, 110}, {0, 45}, {1318, 140}, {0, 45}, {1568, 260}, {0, 180}
};
static const sound_note_t fx_eye20_v2[] = {
    {1046, 110}, {0, 45}, {1397, 140}, {0, 45}, {1760, 260}, {0, 180}
};
static const sound_note_t fx_eye20_v3[] = {
    {880, 110}, {0, 45}, {1175, 140}, {0, 45}, {1480, 260}, {0, 180}
};
static const sound_variant_t fx_eye20_vars[] = {
    {fx_eye20_v1, FX_LEN(fx_eye20_v1)},
    {fx_eye20_v2, FX_LEN(fx_eye20_v2)},
    {fx_eye20_v3, FX_LEN(fx_eye20_v3)}
};
