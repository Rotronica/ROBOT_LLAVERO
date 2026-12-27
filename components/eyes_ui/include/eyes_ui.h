/**
 * @file eyes_ui.h
 * @brief Interfaz pública de la pantalla de ojos expresivos de Ignacio.
 *
 * ARQUITECTURA MODULAR:
 * - Estados emocionales base (0..7): Delegados a `eyes_organic_anims.h`, donde cada
 *   estado ejecuta 4 micro-gestos aleatorios definidos en `anims/eyes_anim_*.h`.
 * - Estados de Encuentro / Banda (8..11): Delegados a `eyes_encounter_anims.h`.
 */

#pragma once

#include <stdbool.h>
#include "lvgl.h"

/**
 * @brief Catálogo completo de expresiones faciales disponibles en la pantalla OLED.
 */
typedef enum
{
    EYES_STATE_NEUTRAL = 0, /**< Ojos normales: parpadeo simple, doble parpadeo, mirada lateral y relajación */
    EYES_STATE_HAPPY,       /**< Ojos felices: doble salto, guiño izq/der y sonrisa amplia */
    EYES_STATE_SAD,         /**< Ojos tristes: suspiro profundo, mirada cabizbaja, puchero y parpadeo lento */
    EYES_STATE_ANGRY,       /**< Ojos enfadados: temblor rápido, ceño bajo, resoplido y mirada fulminante */
    EYES_STATE_LOVE,        /**< Ojos de corazón: latido simple, doble (lub-dub), alternado y flotación */
    EYES_STATE_DIZZY,       /**< Ojos mareados: pulsación alternada, vaivén, desfase vertical y bizquera */
    EYES_STATE_SLEEP,       /**< Ojos cerrados: respiración suave, ronquido, sobresalto REM y descanso */
    EYES_STATE_CURIOUS,     /**< Ojos curiosos: escaneo horizontal, ceja izq/der levantada y acercamiento */
    EYES_STATE_RADAR,       /**< Encuentro FAR: visor estrecho escaneando señal RSSI */
    EYES_STATE_ALERT,       /**< Encuentro MEDIUM: ojos grandes de sorpresa con salto */
    EYES_STATE_EXCITED,     /**< Encuentro NEAR: sonrisa vibrante de emoción previa a tocar */
    EYES_STATE_PARTY,       /**< Encuentro FOUND / Banda: Diablito bailando + fuegos artificiales */
    EYES_STATE_COUNT        /**< Centinela interno de conteo de estados (no usar como estado activo) */
} eyes_state_t;

/**
 * @brief Construye la pantalla LVGL de ojos, los widgets base y los temporizadores de animación.
 * @note Debe llamarse una sola vez durante la inicialización de la interfaz gráfica.
 */
void eyes_ui_create(void);

/**
 * @brief Carga la pantalla de ojos en el display OLED activo.
 */
void eyes_ui_show(void);

/**
 * @brief Cambia la expresión facial del robot y reinicia la geometría para el nuevo estado.
 * @param state Nuevo estado deseado (`eyes_state_t`). Se ignora si coincide con el actual.
 */
void eyes_ui_set_state(eyes_state_t state);

/**
 * @brief Consulta el estado emocional o visual actualmente activo en pantalla.
 * @return Estado actual (`eyes_state_t`).
 */
eyes_state_t eyes_ui_get_state(void);
