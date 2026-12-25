#include "ppat.h"
#include "be.h"
#include "resfile.h"

#include <stdlib.h>
#include <string.h>

int ppat_load(int16_t id, Image8 *out)
{
    memset(out, 0, sizeof *out);
    ResData r;
    if (res_get(FOURCC("ppat"), id, &r) != 0 || r.size < 28) return -1;
    const uint8_t *d = r.data;
    if (be16s(d) != 1) return -1; /* only full-color patterns */
    uint32_t map = be32(d + 2), pix = be32(d + 6);
    if (map + 50 > r.size) return -1;
    const uint8_t *pm = d + map;
    uint16_t rowbytes = be16(pm + 4) & 0x3FFF;
    int top = be16s(pm + 6), left = be16s(pm + 8), bottom = be16s(pm + 10), right = be16s(pm + 12);
    int pack = be16s(pm + 16), depth = be16s(pm + 32);
    uint32_t ctab = be32(pm + 42);
    int w = right - left, h = bottom - top;
    if (pack != 0 || (depth != 1 && depth != 2 && depth != 4 && depth != 8)) return -1;
    if (w <= 0 || h <= 0 || w > 4096 || h > 4096 || (uint64_t)pix + (uint64_t)rowbytes * h > r.size) return -1;
    if (ctab >= r.size || palette_parse_ctab(d + ctab, r.size - ctab, &out->palette) < 0) return -1;
    out->pixels = malloc((size_t)w * h);
    if (!out->pixels) return -1;
    out->width = w;
    out->height = h;
    for (int y = 0; y < h; y++) {
        const uint8_t *row = d + pix + (size_t)y * rowbytes;
        for (int x = 0; x < w; x++) {
            int bit = x * depth;
            out->pixels[y * w + x] = (uint8_t)((row[bit >> 3] >> (8 - depth - (bit & 7))) & ((1 << depth) - 1));
        }
    }
    out->complete = 1;
    return 0;
}
