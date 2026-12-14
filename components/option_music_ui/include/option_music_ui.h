#pragma once
#include <stdbool.h>

/** Crea la pantalla del reproductor de música. */
void option_music_ui_create(void);

/** Muestra la pantalla del reproductor. */
void option_music_ui_show(void);

/** Actualiza el título de la canción en pantalla. */
void option_music_ui_set_title(const char *title);

/** Actualiza el estado (Play/Pause). */
void option_music_ui_set_playing(bool playing);