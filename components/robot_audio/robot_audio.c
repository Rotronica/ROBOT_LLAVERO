#include "robot_audio.h"
#include "sound_engine.h"
#include "melody_diablada.h"
#include "banda_carnaval.h"
#include "robot_settings_nvs.h" 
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

/* ============================================================
 * EFECTOS DE VOZ ORGÁNICA PARA ROBOT (Buzzer Pasivo ESP32-C3)
 * ============================================================ */

// 1. LLORIQUEO / TRISTE (Sollozo descendente con temblor vocal - ~2.4s por ciclo)
static const sound_note_t cry_notes[] = {
    // Suspiro inicial antes de llorar
    {620, 90},
    {650, 90},
    {610, 110},
    {0, 120},
    // Primer sollozo ("iuuu-u-u...") con vibrato triste
    {784, 70},
    {740, 70},
    {698, 90},
    {659, 120},
    {640, 45},
    {659, 45},
    {640, 45},
    {659, 45},
    {622, 160},
    {0, 180},
    // Segundo sollozo más bajito y apagado ("mm-mm-mmm...")
    {587, 80},
    {554, 80},
    {523, 120},
    {505, 50},
    {523, 50},
    {494, 150},
    {466, 220},
    {0, 600} // Pausa de respiración antes de volver a sollozar
};

// 2. RONQUIDO / DORMIDO (Inhalación suave + exhalación grave vibrante - ~2.8s)
static const sound_note_t sleep_notes[] = {
    // Inhalación nasal ascendente muy suave y grave
    {180, 120},
    {195, 120},
    {210, 130},
    {225, 140},
    {240, 120},
    {0, 220}, // Pausa reteniendo el aire
    // Exhalación / Ronquido grave con vibrato ("prrrrr...")
    {210, 50},
    {190, 50},
    {205, 50},
    {185, 50},
    {195, 50},
    {175, 50},
    {180, 60},
    {165, 60},
    {160, 120},
    {0, 1100} // Silencio largo de sueño profundo
};

// 3. FELIZ (Risita aguda saltarina tipo Wall-E - ~1.4s por ciclo)
// CARICIA A: Pregunta tierna + saltito juguetón
static const sound_note_t happy_1_notes[] = {
    // "¿Mh?" suave y grave
    {480, 35},
    {530, 40},
    {590, 55},
    {0, 80},
    // "¡Wii-uu!" juguetón que sube y baja rápido
    {780, 25},
    {890, 25},
    {1020, 35},
    {920, 30},
    {810, 45},
    // Pequeño suspiro contento
    {680, 45},
    {630, 70},
    {0, 500}};

// CARICIA B: Ronroneo cálido + gemido tierno relajado
static const sound_note_t happy_2_notes[] = {
    // Ronroneo suave ("prrrrrr...")
    {310, 30},
    {360, 30},
    {320, 30},
    {370, 30},
    {330, 30},
    {380, 30},
    {0, 45},
    // Gemido dulce que sube y se apaga ("aaaw-mh")
    {640, 45},
    {710, 50},
    {770, 65},
    {730, 45},
    {670, 55},
    {610, 80},
    {0, 520}};

// CARICIA C: Parloteo irregular de cosquillas
static const sound_note_t happy_3_notes[] = {
    // "¡Ji-ji!" rápido
    {860, 30},
    {980, 35},
    {0, 40},
    {910, 28},
    {1060, 40},
    {0, 90},
    // "¡Pío-píu!" descendiendo con ternura
    {1120, 30},
    {1010, 30},
    {900, 35},
    {960, 35},
    {840, 65},
    {0, 480}};

// 4. AMOR / CARIÑO (Arrullo cálido con vibrato dulce - ~2.2s)
// ÉXTASIS / CORAZÓN (Exceso de caricias - ronroneo + suspiro derretido ~2.3s)
static const sound_note_t love_notes[] = {
    // Ronroneo suave de placer ("prrrrrr...")
    {260, 30},
    {310, 30},
    {270, 30},
    {320, 30},
    {280, 30},
    {330, 30},
    {290, 30},
    {340, 30},
    {310, 30},
    {360, 30},
    {0, 50},
    // Suspiro de amor que sube y se derrite ("¡Aaaaawwww-mh!")
    {580, 45},
    {650, 45},
    {730, 50},
    {820, 60},
    {920, 80},
    // Temblor cálido en la cima (corazón latiendo)
    {900, 40},
    {945, 40},
    {900, 40},
    {955, 40},
    {910, 40},
    {960, 55},
    // Caída dulce y relajada ("...mmm")
    {860, 65},
    {780, 75},
    {700, 95},
    {640, 120},
    {0, 550}};

// 5. NEUTRAL / CURIOSO (Pequeño murmullo pensativo "¿mh?" - ~1.8s)
// NEUTRAL / NORMAL (Pequeño "pío-mh" tierno y sutil en reposo ~2.2s)
static const sound_note_t neutral_notes[] = {
    // Pequeño gorjeo suave ("¿píu?")
    {540, 30},
    {600, 30},
    {670, 45},
    {620, 40},
    {0, 1950} // Silencio largo para acompañar sin cansar el oído
};

// 6. MAREADO (Espiral ascendente y descendente tambaleante - ~1.6s)
static const sound_note_t dizzy_notes[] = {
    {500, 35}, {620, 35}, {760, 35}, {920, 40}, {780, 35}, {640, 35}, {540, 35}, {680, 35}, {840, 35}, {980, 40}, {820, 35}, {660, 35},
    // Tambaleo final bajando ("uoooh...")
    {600, 60},
    {520, 60},
    {560, 60},
    {460, 80},
    {490, 70},
    {410, 120},
    {0, 400}};

// 7. DESPERTAR (Bostezo ascendente + estiramiento + "¡Listo!" - ~1.9s)
static const sound_note_t wakeup_notes[] = {
    // Bostezo que sube poco a poco ("uaaaahhh...")
    {330, 70},
    {370, 70},
    {415, 70},
    {466, 80},
    {523, 90},
    {587, 110},
    // Baja al terminar de bostezar ("...hhmm")
    {554, 70},
    {494, 80},
    {440, 100},
    {0, 140},
    // Dos pitidos cortos de activación ("¡bip-bip!")
    {880, 55},
    {0, 35},
    {1175, 95},
    {0, 300}};
/* ============================================================
 * IMPLEMENTACIÓN
 * ============================================================ */

void robot_audio_init(void)
{
    sound_engine_init();
    /* Aplicar el estado del audio guardado en NVS */
    bool sound_enabled = robot_settings_nvs_get(SETTINGS_KEY_SOUND);
    robot_audio_set_enabled(sound_enabled);
    ESP_LOGI(TAG, "Audio %s (desde NVS)", sound_enabled ? "ON" : "OFF");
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
    case EFFECT_HAPPY_1:
        sound_engine_play(happy_1_notes, sizeof(happy_1_notes) / sizeof(sound_note_t));
        break;
    case EFFECT_HAPPY_2:
        sound_engine_play(happy_2_notes, sizeof(happy_2_notes) / sizeof(sound_note_t));
        break;
    case EFFECT_HAPPY_3:
        sound_engine_play(happy_3_notes, sizeof(happy_3_notes) / sizeof(sound_note_t));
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

// <-- PEGAR AQUÍ LA NUEVA FUNCIÓN -->
void robot_audio_play_band(int song_index, uint8_t role)
{
    if (!audio_enabled)
        return;

    // Por ahora usamos el arreglo de banda_carnaval.h (song_index == 0).

    uint8_t effective_role = role % 4; // Para los 4 robots (0, 1, 2, 3)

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