#include "robot_audio.h"
#include "sound_engine.h"
#include "melody_diablada.h"
// #include "robot_settings.h" // Asumimos que ya tienes este módulo o lo crearás
#include "esp_log.h"

static const char *TAG = "ROBOT_AUDIO";
static bool audio_enabled = true;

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
 * 3. TABLA DE NOTAS (OCTAVA 4 Y 5)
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

/* OPCIÓN 4: Estilo Andino / Misterioso */
static const sound_note_t startup_notes[] = {
    {440, 200},  // La 4 (Tono base andino)
    {523, 150},  // Do 5
    {659, 200},  // Mi 5
    {0, 100},    // Silencio
    {880, 300},  // La 5 (Sube al agudo)
    {0, 100},    // Silencio
    {1046, 500}, // Do 6
    {1318, 800}  // Mi 6 (Final épico y agudo)
};

// Clic: un "toc" seco pero no muy agudo (frecuencia más baja)
static const sound_note_t click_notes[] = {
    {1200, 20}, {0, 10} // Tono medio, muy corto, con un mini silencio
};

// OK: dos notas ascendentes suaves (Do agudo -> Mi agudo)
static const sound_note_t ok_notes[] = {
    {1046, 100}, {1318, 150}};

// Lloriqueo: tres notas descendentes, lentas (La -> Sol -> Fa)
static const sound_note_t cry_notes[] = {
    {880, 300}, {784, 300}, {698, 400}};

// Ronquido (Zzz): notas muy graves y largas, con silencio entre ellas
static const sound_note_t sleep_notes[] = {
    {300, 500}, {0, 200}, {250, 500}};

// Feliz: tres notas rápidas pero en la escala pentatónica (Do-Mi-Sol)
static const sound_note_t happy_notes[] = {
    {1046, 80}, {1318, 80}, {1568, 120}};

// Amor: arpegio romántico (Do-Mi-Sol-Do) con duraciones más largas
static const sound_note_t love_notes[] = {
    {523, 200}, {659, 200}, {784, 200}, {1046, 400}};

// Neutral: un suspiro suave (una sola nota que baja ligeramente)
static const sound_note_t neutral_notes[] = {
    {700, 150}, {600, 200}};

// Mareado: notas que suben y bajan pero más lentas (efecto de "onda")
static const sound_note_t dizzy_notes[] = {
    {600, 150}, {800, 150}, {600, 150}, {800, 150}};

// Despertar: tres notas ascendentes (Do-Mi-Sol) pero más lentas
static const sound_note_t wakeup_notes[] = {
    {523, 150}, {659, 150}, {784, 200}};
/* ============================================================
 * IMPLEMENTACIÓN
 * ============================================================ */

void robot_audio_init(void)
{
    sound_engine_init();
    // Aquí podrías leer el estado del audio desde robot_settings
    // audio_enabled = robot_settings_get_audio_enabled();
    ESP_LOGI(TAG, "Módulo de audio inicializado");
}

void robot_audio_play_effect(audio_effect_t effect)
{
    if (!audio_enabled)
        return;

    switch (effect)
    {
    case EFFECT_STARTUP:
        sound_engine_play(startup_notes, sizeof(startup_notes) / sizeof(sound_note_t));
        break;
    case EFFECT_CLICK:
        sound_engine_play(click_notes, sizeof(click_notes) / sizeof(sound_note_t));
        break;
    case EFFECT_OK:
        sound_engine_play(ok_notes, sizeof(ok_notes) / sizeof(sound_note_t));
        break;
    case EFFECT_CRY:
        sound_engine_play(cry_notes, sizeof(cry_notes) / sizeof(sound_note_t));
        break;
    case EFFECT_SLEEP:
        sound_engine_play(sleep_notes, sizeof(sleep_notes) / sizeof(sound_note_t));
        break;
    case EFFECT_HAPPY:
        sound_engine_play(happy_notes, sizeof(happy_notes) / sizeof(sound_note_t));
        break;
    case EFFECT_LOVE: // <-- NUEVO
        sound_engine_play(love_notes, sizeof(love_notes) / sizeof(sound_note_t));
        break;
    case EFFECT_NEUTRAL: // <-- NUEVO
        sound_engine_play(neutral_notes, sizeof(neutral_notes) / sizeof(sound_note_t));
        break;
    case EFFECT_DIZZY: // <-- NUEVO
        sound_engine_play(dizzy_notes, sizeof(dizzy_notes) / sizeof(sound_note_t));
        break;
    case EFFECT_WAKEUP:
        sound_engine_play(wakeup_notes, sizeof(wakeup_notes) / sizeof(sound_note_t));
        break;
    default:
        break;
    }
}

void robot_audio_play_diablada(int index)
{
    if (!audio_enabled)
        return;
    switch (index)
    {
    case 0:
        sound_engine_play(diablada_partitura, sizeof(diablada_partitura) / sizeof(sound_note_t));
        break;
    // Aquí irán las futuras canciones (case 1, case 2, etc.)
    case 1:
        sound_engine_play(viva_san_jose_partitura, sizeof(viva_san_jose_partitura) / sizeof(sound_note_t));
        break;
    default:
        ESP_LOGW(TAG, "Canción %d no implementada", index);
        break;
    }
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