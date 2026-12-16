#pragma once
#include <stdbool.h>

/**
 * @file app_fsm.h
 * @brief Máquina de estados finitos (FSM) de la aplicación.
 *
 * Este módulo es el "director de orquesta". Su única responsabilidad es
 * decidir qué pantalla se muestra (ojos, menú, reproductor) y cómo
 * reaccionar a las pulsaciones del botón.
 *
 * NOTA: No contiene lógica de vida (eso es robot_life), ni de audio
 * (eso es robot_audio), ni de sueño (eso es robot_sleep). Solo navega.
 */

/* ============================================================
 * ESTADOS DE LA APLICACIÓN
 * ============================================================ */
typedef enum
{
    APP_STATE_IGNACIO = 0, /* Pantalla principal: los ojos del robot */
    APP_STATE_MENU,        /* Menú de opciones (navegable) */
    APP_STATE_MUSIC,       /* Reproductor de música de la Diablada */
    APP_STATE_SETTINGS,    // <-- Nuevo estado

} app_state_t;

/* ============================================================
 * FUNCIONES DE INICIALIZACIÓN
 * ============================================================ */

/**
 * @brief Inicializa la FSM, crea las pantallas y muestra el splash.
 *
 * Se llama UNA SOLA VEZ desde main.c después de display_init().
 * Internamente inicializa robot_life y muestra el logo de inicio.
 */
void app_fsm_init(void);

/* ============================================================
 * CALLBACKS DEL BOTÓN
 * ============================================================ */

/**
 * @brief Maneja una pulsación corta del botón.
 *
 * Comportamiento según el estado actual:
 * - En OJOS: Acaricia al robot (delega en robot_life).
 * - En MENU: Navega a la siguiente opción (con sonido de clic).
 * - En MUSIC: Cambia a la siguiente canción.
 */
void app_fsm_on_short_press(void);

/**
 * @brief Maneja una pulsación larga del botón.
 *
 * Comportamiento según el estado actual:
 * - En OJOS: Entra al menú.
 * - En MENU: Confirma la opción seleccionada (entra a Música, etc.).
 * - En MUSIC: Sale del reproductor y vuelve a los ojos.
 */
void app_fsm_on_long_press(void);

/* ============================================================
 * FUNCIONES AUXILIARES (Para otros módulos)
 * ============================================================ */

/**
 * @brief Fuerza el estado de la FSM a la pantalla de ojos.
 *
 * Se usa principalmente al despertar del Light Sleep (desde robot_life)
 * para asegurar que el robot siempre vuelva a los ojos y no se quede
 * atrapado en el menú o en el reproductor.
 */
void app_fsm_force_eyes_state(void);