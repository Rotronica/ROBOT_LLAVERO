#pragma once
#include <stdbool.h>
#include "eyes_ui.h"

void robot_life_init(void);
bool robot_life_process_caress(void);
void robot_life_pause(void);
void robot_life_resume(void);
void robot_life_wakeup(void);