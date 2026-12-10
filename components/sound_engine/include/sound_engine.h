#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef struct
{
    uint32_t freq;     // Hz (0 = silencio)
    uint32_t duration; // ms
} sound_note_t;

void sound_engine_init(void);
void sound_engine_play(const sound_note_t *notes, size_t count);
void sound_engine_stop(void);
bool sound_engine_is_playing(void);