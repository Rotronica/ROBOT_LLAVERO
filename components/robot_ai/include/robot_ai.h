/**
 * @file robot_ai.h
 * @brief Cerebro evolutivo, memoria de rutinas y sintetizador de lenguaje de Ignacio.
 *
 * CARACTERÍSTICAS DE DISEÑO:
 * - **Memoria Blindada de Tamaño Fijo (`48 bytes` en NVS `"ignacio_ai"`):**
 *   Nunca crea registros infinitos; consolida hábitos diarios mediante poda exponencial
 *   (`habit = habit * 0.85 + today_activity`) una vez por día calendario y guarda cada
 *   10 minutos o antes de dormir para sobrevivir a apagones bruscos de batería.
 * - **Personalidad inspirada en Ignacio Warnes:**
 *   Independiente y curioso en solitario (`CURIOUS`), sereno ante otros robots (`ALERT`),
 *   fiel al reencontrarse contigo tras horas apagado (`EXCITED`/`LOVE`) y eufórico en
 *   San Juan / Carnaval (`PARTY`).
 * - **Evolución del Lenguaje (Niveles 1 al 4):**
 *   * Nivel 1: Balbuceos afectivos tipo mascota (`"Arf-yip!"`, `"*sniff*"`, `"Grrr..."`).
 *   * Nivel 2: Palabras y saludos cortos (`"Hola!"`, `"Mas mimos"`, `"Que sueno..."`).
 *   * Nivel 3 y 4: Frases combinatorias dinámicas usando el **nombre real del dueño**.
 */

#pragma once

#include <stdbool.h>
#include <stdint.h>
#include "eyes_ui.h"

/** @brief Contextos emocionales/situacionales para generar frases o balbuceos. */
typedef enum
{
    AI_CONTEXT_GREETING_BACK = 0, /**< Reencuentro tras estar apagado varias horas */
    AI_CONTEXT_CARESS_HAPPY,      /**< Caricia normal recibida */
    AI_CONTEXT_CARESS_LOVE,       /**< Muchos mimos / cariño intenso */
    AI_CONTEXT_DIZZY_TICKLES,     /**< Sobreestimulación por toques muy rápidos */
    AI_CONTEXT_ANGRY_NIGHT,       /**< Despertado bruscamente en horario nocturno */
    AI_CONTEXT_IDLE_EXPLORE,      /**< Pensamiento espontáneo mientras explora solo */
    AI_CONTEXT_SLEEPY,            /**< Cansancio o llegada de la hora de dormir */
    AI_CONTEXT_BAND_MEET,         /**< Encuentro o fiesta con otros robots */
    AI_CONTEXT_STUDY_START,       /**< Inicio de sesión de Estudio / Trabajo en PC */
    AI_CONTEXT_STUDY_EYE20,       /**< Recordatorio visual/postural cada 20 min */
    AI_CONTEXT_STUDY_DONE,        /**< Fin de sesión de enfoque (hora de descansar) */
    AI_CONTEXT_WAKEUP_DAY,        /**< Despertar en horario diurno */
    AI_CONTEXT_WAKEUP_NIGHT,      /**< Despertar nocturno con hora local */
    AI_CONTEXT_ENCOUNTER_DETECTED,/**< Primer compañero detectado por ESP-NOW */
    AI_CONTEXT_ENCOUNTER_HELLO    /**< Saludo directo a otro robot */
} ai_speech_context_t;

/** @brief Inicializa el cerebro, carga los 48 bytes desde NVS y evalúa si te extrañó. */
void robot_ai_init(void);

/** @brief Registra una interacción positiva (caricia, juego o música) y actualiza rutina horaria. */
void robot_ai_record_interaction(uint8_t bond_gain, bool fast_tap);

/** @brief Consume una sola vez el hito de vínculo de 200 o 600 puntos, si está pendiente. */
bool robot_ai_take_evolution_milestone(uint16_t *out_bond);

/** @brief Registra un encuentro en banda con otros robots. */
void robot_ai_record_band_session(void);

/** @brief Registra un bloque de enfoque completado como hito de aprendizaje. */
void robot_ai_record_study_session(void);

/** @brief Indica si las caricias suaves han moldeado una personalidad más tierna. */
bool robot_ai_is_tender_personality(void);

/** @brief Indica si las interacciones rápidas han moldeado una personalidad juguetona. */
bool robot_ai_is_playful_personality(void);

/** @brief Tick periódico (llamar cada ~30 s desde `robot_life`) para reloj biológico y autoguardado. */
void robot_ai_periodic_tick(void);

/** @brief Fuerza el guardado inmediato en NVS (llamar antes de dormir o reiniciar). */
void robot_ai_flush_memory(void);

/** @brief Devuelve el nivel actual de vínculo (`1` a `4`). */
uint8_t robot_ai_get_level(void);

/** @brief Devuelve el puntaje bruto de vínculo (`0` a `1000`) y edad en minutos. */
void robot_ai_get_stats(uint16_t *out_bond, uint32_t *out_awake_mins, uint8_t *out_level);

/** @brief Indica si la hora actual corresponde al horario de sueño configurado por el dueño. */
bool robot_ai_is_night_sleep_hours(void);

/** @brief Indica si hoy es fecha especial (Carnaval o víspera/noche de San Juan: 23-24 Junio). */
bool robot_ai_is_fireworks_festival(void);

/** @brief Decide el estado autónomo en solitario (`CURIOUS` vs `NEUTRAL`) según rutina del dueño. */
eyes_state_t robot_ai_choose_autonomous_mood(void);

/**
 * @brief Genera y muestra en la franja amarilla una frase o balbuceo acorde al nivel y contexto.
 * @param ctx Contexto emocional (`ai_speech_context_t`).
 * @param duration_ms Duración en pantalla (`0` = fijo).
 */
void robot_ai_speak(ai_speech_context_t ctx, uint32_t duration_ms);
/**
 * @brief Permite fijar manualmente el puntaje de vínculo (`0..1000`) y guardarlo en NVS
 *        (usado por la consola de desarrollador para probar niveles 1 al 4 al instante).
 */
void robot_ai_set_bond_for_test(uint16_t new_bond);

/** @brief Restablece vínculo, hábitos y hitos a la memoria inicial y lo guarda en NVS. */
void robot_ai_reset_memory(void);