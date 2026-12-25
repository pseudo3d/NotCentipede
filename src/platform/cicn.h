/* Color icons ('cicn'): an indexed image with a 1-bit mask. */
#ifndef CICN_H
#define CICN_H
#include "blit.h"

typedef struct {
    Image8 image;   /* indices into the palette passed to cicn_load */
    uint8_t *mask;  /* width*height, 1 where the icon is opaque */
} ColorIcon;

int cicn_load(int16_t id, const Palette *pal, ColorIcon *out);
void cicn_free(ColorIcon *icon);
/* PlotCIcon: draws the icon's opaque pixels with its top-left at (x, y). */
void cicn_draw(Surface dst, int x, int y, const ColorIcon *icon);

#endif
