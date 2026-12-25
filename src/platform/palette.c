#include "palette.h"
#include "be.h"
#include "resfile.h"

#include <string.h>

int palette_parse_ctab(const uint8_t *p, uint32_t avail, Palette *out)
{
    if (avail < 8) return -1;
    uint16_t flags = be16(p + 4);
    int n = be16(p + 6) + 1;
    if (n > 256 || avail < 8u + 8u * n) return -1;
    memset(out, 0, sizeof *out);
    out->count = 256;
    for (int i = 0; i < n; i++) {
        const uint8_t *e = p + 8 + 8 * i;
        /* Device tables (flag 0x8000) are indexed by position, others by the value field. */
        int idx = (flags & 0x8000) ? i : (be16(e) & 0xFF);
        out->color[idx] = (RGB8){e[2], e[4], e[6]};
    }
    return 8 + 8 * n;
}

int palette_load_clut(int16_t id, Palette *out)
{
    ResData r;
    if (res_get(FOURCC("clut"), id, &r) != 0) return -1;
    return palette_parse_ctab(r.data, r.size, out) < 0 ? -1 : 0;
}

uint8_t palette_nearest(const Palette *pal, RGB8 c)
{
    int best = 0;
    long best_d = -1;
    for (int i = 0; i < pal->count; i++) {
        long dr = pal->color[i].r - c.r, dg = pal->color[i].g - c.g, db = pal->color[i].b - c.b;
        long d = dr * dr + dg * dg + db * db;
        if (best_d < 0 || d < best_d) {
            best_d = d;
            best = i;
            if (d == 0) break;
        }
    }
    return (uint8_t)best;
}
