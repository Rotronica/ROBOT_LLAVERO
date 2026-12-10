#pragma once
#include <stdbool.h>
#include "driver/gpio.h"

#define BUTTON_TOUCH GPIO_NUM_10

// Callback que se ejecutará al despertar del Light Sleep
typedef void (*robot_sleep_wakeup_cb_t)(void);

/**
 * @brief Entra en modo Light Sleep.
 * @param wakeup_cb Función a llamar justo al despertar (puede ser NULL).
 * @return true si despertó correctamente.
 */
bool robot_sleep_enter(robot_sleep_wakeup_cb_t wakeup_cb);