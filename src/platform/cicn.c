#include "cicn.h"
#include "be.h"
#include "resfile.h"

#include <stdlib.h>
#include <string.h>

/* Layout: PixMap (50 bytes), mask BitMap (14), icon BitMap (14), a handle
 * (4), then the mask bits, the 1-bit icon bits, the color table, and the
 * pixel data. */
int cicn_load(int16_t id, const Palette *pal, ColorIcon *out)
{
    memset(out, 0, sizeof *out);
    ResData r;
    if (res_get(((uint32_t)'c' << 24) | ((uint32_t)'i' << 16) | ((uint32_t)'c' << 8) | 'n', id, &r) != 0 ||
        r.size < 82)
        return -1;
    const uint8_t *p = r.data;
    int row_bytes = be16(p + 4) & 0x3FFF;
    int top = be16s(p + 6), left = be16s(p + 8), bottom = be16s(p + 10), right = be16s(p + 12);
    int depth = be16s(p + 32);
    int mask_rb = be16(p + 54), icon_rb = be16(p + 68);
    int w = right - left, h = bottom - top;
    if (w <= 0 || h <= 0 || (depth != 1 && depth != 2 && depth != 4 && depth != 8)) return -1;
    uint32_t off = 82;
    const uint8_t *mask = p + off;
    off += (uint32_t)mask_rb * h + (uint32_t)icon_rb * h;
    Palette own = {0};
    int ct = off < r.size ? palette_parse_ctab(p + off, r.size - off, &own) : -1;
    if (ct < 0) return -1;
    off += (uint32_t)ct;
    if (off + (uint32_t)row_bytes * h > r.size) return -1;
    const uint8_t *pix = p + off;
    out->image.width = w;
    out->image.height = h;
    out->image.pixels = malloc((size_t)w * h);
    out->mask = malloc((size_t)w * h);
    if (!out->image.pixels || !out->mask) { cicn_free(out); return -1; }
    uint8_t map[256];
    for (int i = 0; i < 256; i++) map[i] = palette_nearest(pal, own.color[i < own.count ? i : 0]);
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++) {
            int bit = x * depth;
            int v = (pix[y * row_bytes + (bit >> 3)] >> (8 - depth - (bit & 7))) & ((1 << depth) - 1);
            out->image.pixels[y * w + x] = map[v];
            out->mask[y * w + x] = (mask[y * mask_rb + (x >> 3)] >> (7 - (x & 7))) & 1;
        }
    out->image.palette = *pal;
    out->image.complete = 1;
    return 0;
}

void cicn_free(ColorIcon *icon)
{
    free(icon->image.pixels);
    free(icon->mask);
    memset(icon, 0, sizeof *icon);
}

void cicn_draw(Surface dst, int x, int y, const ColorIcon *icon)
{
    for (int j = 0; j < icon->image.height; j++) {
        int dy = y + j;
        if (dy < 0 || dy >= dst.height) continue;
        for (int i = 0; i < icon->image.width; i++) {
            int dx = x + i;
            if (dx < 0 || dx >= dst.width || !icon->mask[j * icon->image.width + i]) continue;
            dst.pixels[dy * dst.pitch + dx] = icon->image.pixels[j * icon->image.width + i];
        }
    }
}
