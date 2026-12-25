/* Color tables ('clut' resources and the tables inside PICTs). */
#ifndef PALETTE_H
#define PALETTE_H

#include <stdint.h>

typedef struct {
    uint8_t r, g, b;
} RGB8;

typedef struct {
    int count;      /* entries in use, 1..256 */
    RGB8 color[256];
} Palette;

/* Parses a ColorTable (ctSeed, ctFlags, ctSize, entries). Returns bytes read, or -1. */
int palette_parse_ctab(const uint8_t *p, uint32_t avail, Palette *out);

/* Loads a 'clut' resource from the open resource chain. Returns 0 on success. */
int palette_load_clut(int16_t id, Palette *out);

/* Index in pal whose color is closest to c (exact match when one exists). */
uint8_t palette_nearest(const Palette *pal, RGB8 c);

#endif
