/* The side panel's number and icon displays. */
#ifndef PANEL_H
#define PANEL_H

#include "palette.h"

#include <stdint.h>

int panel_load(const Palette *pal); /* the digit strip, PICT 1100 */
void panel_free(void);

void panel_draw_score(int32_t score);
void panel_draw_bonus(int32_t bonus);
void panel_draw_wave(int wave);
void panel_draw_lives(int lives);
void panel_draw_weapons(void);

#endif
