/* Drawing into 8-bit indexed surfaces: what the game did with CopyBits and
 * FillCRect. Rectangles are half-open: left/top inclusive, right/bottom not. */
#ifndef BLIT_H
#define BLIT_H

#include "pict.h"

#include <stdint.h>

typedef struct {
    uint8_t *pixels;
    int width, height, pitch;
} Surface;

typedef struct {
    int left, top, right, bottom;
} IRect;

Surface surface_of_screen(void);
Surface surface_of_image(Image8 *img);

/* Fills r with the pattern tiled from the surface origin, as FillCRect does. */
void blit_tile(Surface dst, IRect r, const Image8 *pattern);

/* Copies src rect s to (x, y). transparent: skip pixels of index 0 (white),
 * like CopyBits in transparent mode with a white background. */
void blit_copy(Surface dst, int x, int y, const Image8 *src, IRect s, int transparent);

void blit_fill(Surface dst, IRect r, uint8_t index);

#endif
