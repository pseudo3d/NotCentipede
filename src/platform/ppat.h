/* Color pixel patterns ('ppat' resources), used for level backgrounds. */
#ifndef PPAT_H
#define PPAT_H

#include "pict.h"

#include <stdint.h>

/* Decodes a full-color (type 1) 'ppat' into an indexed image with its own palette. */
int ppat_load(int16_t id, Image8 *out);

#endif
