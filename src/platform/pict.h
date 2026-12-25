/* QuickDraw PICT decoding into 8-bit indexed images.
 *
 * Supports version 1 and 2 pictures: (Pack)BitsRect pixmaps and bitmaps at 1,
 * 2, 4 or 8 bits per pixel, text (drawn with text.h's bitmap fonts), lines,
 * and rectangle and oval shapes. Patterns are treated as solid and round
 * rectangles are drawn square. An unsupported opcode stops decoding; the
 * image keeps what was drawn so far and `complete` is 0.
 */
#ifndef PICT_H
#define PICT_H

#include "palette.h"

#include <stdint.h>

typedef struct {
    int width, height;
    uint8_t *pixels;  /* width*height palette indices, row-major */
    Palette palette;  /* colors of the indices, from the picture's own table */
    int complete;     /* 1 if every opcode was understood */
    int stop_opcode;  /* first unsupported opcode, when complete is 0 */
} Image8;

/* Decodes PICT data. Returns 0 on success (possibly incomplete), -1 on failure. */
int pict_decode(const uint8_t *data, uint32_t size, Image8 *out);

/* Loads and decodes a 'PICT' resource from the open chain. */
int pict_load(int16_t id, Image8 *out);
/* The same, drawing straight into the given palette (as DrawPicture does on
 * an 8-bit screen), so text and shapes get its nearest colors. */
int pict_decode_into(const uint8_t *data, uint32_t size, const Palette *pal, Image8 *out);
int pict_load_into(int16_t id, const Palette *pal, Image8 *out);

/* Rewrites the image's indices to the nearest colors of pal, and adopts pal. */
void image_remap(Image8 *img, const Palette *pal);

void image_free(Image8 *img);

#endif
