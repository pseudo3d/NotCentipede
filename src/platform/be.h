/* Big-endian reads. Classic Mac data is big-endian on every host. */
#ifndef BE_H
#define BE_H

#include <stdint.h>

static inline uint16_t be16(const uint8_t *p) { return (uint16_t)((p[0] << 8) | p[1]); }
static inline int16_t be16s(const uint8_t *p) { return (int16_t)be16(p); }
static inline uint32_t be32(const uint8_t *p)
{
    return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) | ((uint32_t)p[2] << 8) | p[3];
}

/* Four-character code from a string literal, e.g. FOURCC("PICT"). */
#define FOURCC(s) (((uint32_t)(s)[0] << 24) | ((uint32_t)(s)[1] << 16) | ((uint32_t)(s)[2] << 8) | (uint32_t)(s)[3])

#endif
