/**
 * @file audio_effects.h
 * @brief Banco de partituras (`sound_note_t[]`) de efectos emocionales, silbidos,
 *        gruñidos y alarmas de estudio para el buzzer pasivo de Ignacio.
 */

/* ============================================================
 * DEFINICIÓN DE EFECTOS (notas y duraciones)
 * ============================================================ */
/* ============================================================
 * GUÍA DE FRECUENCIAS PARA MODIFICAR LAS NOTAS
 * ============================================================
 *
 * 1. ¿QUÉ ES EL PRIMER NÚMERO?
 *    Es la frecuencia en Hercios (Hz).
 *    - A menor número, el sonido es más GRAVE (como un bajo).
 *    - A mayor número, el sonido es más AGUDO (como un silbido).
 *    - El 0 se usa para el SILENCIO.
 *
 * 2. ¿QUÉ ES EL SEGUNDO NÚMERO?
 *    Es la duración de la nota en milisegundos (ms).
 *    - 100 ms = 0.1 segundos (muy rápido).
 *    - 500 ms = 0.5 segundos (un tono medio).
 *    - 1000 ms = 1 segundo (un tono largo).
 *
 * 3. TABLA DE NOTAS (OCTAVA 4, 5 Y 6)
 *    Usa esta tabla para componer tu melodía:
 *
 *    Nota      | Hz (Frecuencia) | Sensación
 *    ----------|-----------------|-------------------
 *    Do 4 (C4) | 262             | Grave, suave
 *    Re 4 (D4) | 294             |
 *    Mi 4 (E4) | 330             |
 *    Fa 4 (F4) | 349             |
 *    Sol 4 (G4)| 392             |
 *    La 4 (A4) | 440             | Tono de referencia
 *    Si 4 (B4) | 494             |
 *    ----------|-----------------|-------------------
 *    Do 5 (C5) | 523             | Brillante, alegre
 *    Re 5 (D5) | 587             |
 *    Mi 5 (E5) | 659             |
 *    Fa 5 (F5) | 698             |
 *    Sol 5 (G5)| 784             |
 *    La 5 (A5) | 880             | Agudo, limpio
 *    Si 5 (B5) | 988             |
 *    ----------|-----------------|-------------------
 *    Do 6 (C6) | 1046            | Muy agudo, "epico"
 *    Mi 6 (E6) | 1318            | Sonido de alarma
 *
 * 4. EJEMPLOS DE COMANDOS
 *    {523, 200},  // Toca un Do 5 durante 200ms
 *    {0, 100},    // Hace un silencio de 100ms
 *    {1318, 800}, // Toca un Mi 6 largo (como nota final)
 * ============================================================ */

#pragma once

#include "sound_engine.h"

/** @brief Calcula la cantidad de elementos `sound_note_t` de un arreglo estático. */
#define FX_LEN(arr) (sizeof(arr) / sizeof((arr)[0]))

/* ============================================================================
 * 1. EFECTOS DE SISTEMA E INTERFAZ
 * ============================================================================ */

/** @brief Melodía de inicio estilo andino (La4 -> Do5 -> Mi5 -> La5 -> Do6 -> Mi6). */
static const sound_note_t fx_startup_notes[] = {
    {440, 200}, {523, 150}, {659, 200}, {0, 100},
    {880, 300}, {0, 100}, {1046, 500}, {1318, 800}
};

/** @brief Clic breve y seco para navegación en menú carrusel. */
static const sound_note_t fx_click_notes[] = {
    {1200, 20}, {0, 10}
};

/** @brief Confirmación positiva de dos notas ascendentes (Do6 -> Mi6). */
static const sound_note_t fx_ok_notes[] = {
    {1046, 100}, {1318, 150}
};

/* ============================================================================
 * 2. EFECTOS EMOCIONALES Y DE COMPORTAMIENTO ORGÁNICO
 * ============================================================================ */

/** @brief Sollozo descendente con vibrato triste (~2.4 s). */
static const sound_note_t fx_cry_notes[] = {
    {620, 90}, {650, 90}, {610, 110}, {0, 120},
    {784, 70}, {740, 70}, {698, 90}, {659, 120},
    {640, 45}, {659, 45}, {640, 45}, {659, 45}, {622, 160}, {0, 180},
    {587, 80}, {554, 80}, {523, 120},
    {505, 50}, {523, 50}, {494, 150}, {466, 220}, {0, 400}
};

/** @brief Inhalación suave + ronquido grave vibrante ("prrrrr... Zzz"). */
static const sound_note_t fx_sleep_notes[] = {
    {180, 120}, {195, 120}, {210, 130}, {225, 140}, {240, 120}, {0, 220},
    {210, 50}, {190, 50}, {205, 50}, {185, 50}, {195, 50}, {175, 50},
    {180, 60}, {165, 60}, {160, 120}, {0, 600}
};

/** @brief Caricia 1: Pregunta tierna + saltito juguetón. */
static const sound_note_t fx_happy_1_notes[] = {
    {480, 35}, {530, 40}, {590, 55}, {0, 80},
    {780, 25}, {890, 25}, {1020, 35}, {920, 30}, {810, 45},
    {680, 45}, {630, 70}, {0, 300}
};

/** @brief Caricia 2: Ronroneo cálido + gemido relajado. */
static const sound_note_t fx_happy_2_notes[] = {
    {310, 30}, {360, 30}, {320, 30}, {370, 30}, {330, 30}, {380, 30}, {0, 45},
    {640, 45}, {710, 50}, {770, 65}, {730, 45}, {670, 55}, {610, 80}, {0, 300}
};

/** @brief Caricia 3: Parloteo agudo de cosquillas. */
static const sound_note_t fx_happy_3_notes[] = {
    {860, 30}, {980, 35}, {0, 40}, {910, 28}, {1060, 40}, {0, 90},
    {1120, 30}, {1010, 30}, {900, 35}, {960, 35}, {840, 65}, {0, 300}
};

/** @brief Amor / Éxtasis: Ronroneo dulce + suspiro ascendente con latido. */
static const sound_note_t fx_love_notes[] = {
    {260, 30}, {310, 30}, {270, 30}, {320, 30}, {280, 30},
    {330, 30}, {290, 30}, {340, 30}, {310, 30}, {360, 30}, {0, 50},
    {580, 45}, {650, 45}, {730, 50}, {820, 60}, {920, 80},
    {900, 40}, {945, 40}, {900, 40}, {955, 40}, {910, 40}, {960, 55},
    {860, 65}, {780, 75}, {700, 95}, {640, 120}, {0, 350}
};

/** @brief Gorjeo breve y sutil en estado neutral. */
static const sound_note_t fx_neutral_notes[] = {
    {540, 30}, {600, 30}, {670, 45}, {620, 40}, {0, 400}
};

/** @brief Espiral ascendente y descendente tambaleante de mareo. */
static const sound_note_t fx_dizzy_notes[] = {
    {500, 35}, {620, 35}, {760, 35}, {920, 40}, {780, 35}, {640, 35},
    {540, 35}, {680, 35}, {840, 35}, {980, 40}, {820, 35}, {660, 35},
    {600, 60}, {520, 60}, {560, 60}, {460, 80}, {490, 70}, {410, 120}, {0, 250}
};

/** @brief Despertar: Bostezo ascendente + estiramiento + doble pitido ("¡bip-bip!"). */
static const sound_note_t fx_wakeup_notes[] = {
    {330, 70}, {370, 70}, {415, 70}, {466, 80}, {523, 90}, {587, 110},
    {554, 70}, {494, 80}, {440, 100}, {0, 140},
    {880, 55}, {0, 35}, {1175, 95}, {0, 200}
};

/** @brief Gruñido grave áspero ("¡Grrr-hmph!") al despertarlo en horario nocturno. */
static const sound_note_t fx_angry_notes[] = {
    {220, 45}, {195, 45}, {215, 45}, {185, 50}, {170, 65},
    {0, 60},
    {240, 55}, {180, 90}, {145, 140}, {0, 200}
};

/** @brief Doble gorjeo interrogativo estilo M-O ("¿Bip-boop-weee?") al explorar. */
static const sound_note_t fx_curious_notes[] = {
    {660, 40}, {0, 25},
    {587, 45}, {0, 30},
    {740, 40}, {880, 45}, {1046, 55}, {1245, 85}, {0, 200}
};

/** @brief Silbido melódico alegre con vibrato suave para compañía tranquila. */
static const sound_note_t fx_whistle_notes[] = {
    {1046, 110}, {1175, 110}, {1318, 180},
    {1295, 45},  {1335, 45},  {1318, 120},
    {0, 70},
    {1175, 100}, {1046, 120}, {1318, 140}, {1568, 240},
    {1545, 50},  {1585, 50},  {1568, 150}, {0, 250}
};

/* ============================================================================
 * 3. ALARMAS DE MODO ESTUDIO Y DESCANSO VISUAL (POMODORO / PC)
 * ============================================================================ */

/** @brief Fanfarria brillante al completar un bloque de enfoque Pomodoro. */
static const sound_note_t fx_study_alarm_notes[] = {
    {523, 100}, {659, 100}, {784, 100}, {1046, 220},
    {0, 80},
    {784, 110}, {1046, 380}, {0, 200}
};

/** @brief Campanilla cristalina suave de 2 tonos para el aviso visual cada 20 min. */
static const sound_note_t fx_eye20_chime_notes[] = {
    {988, 90}, {0, 30}, {1318, 220}, {0, 150}
};
