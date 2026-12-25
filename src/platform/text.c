#include "text.h"
#include "be.h"
#include "resfile.h"

#include <string.h>


typedef struct {
    int family, size, found;
    const uint8_t *res;
    int first, last, kern, rect_h, ascent, descent, leading, row_bytes;
    const uint8_t *bits, *loc, *ow;
} Strike;

#define MAX_STRIKES 32
static Strike strikes[MAX_STRIKES];
static int nstrikes;

static int cur_family = FONT_GENEVA, cur_size = 12, cur_face;
static uint8_t cur_color = 255;
static int pen_x, pen_y;

/* Finds the NFNT (or FONT) ID the family's FOND lists for the size nearest
 * the one asked for, among its plain-style strikes. */
/* The family's FOND, by its classic number or, as later systems renumbered
 * some families (Chicago is 16383 in Mac OS 8), by name. */
static int find_fond(int family, ResData *r)
{
    static const char *names[] = {"Chicago", NULL, "New York", "Geneva"};
    if (res_get(FOURCC("FOND"), (int16_t)family, r) == 0) return 0;
    if (family >= 0 && family < 4 && names[family]) return res_get_named(FOURCC("FOND"), names[family], r, NULL);
    return -1;
}

static int fond_strike(int family, int size, int *got_size)
{
    ResData r;
    if (find_fond(family, &r) != 0 || r.size < 54) return -1;
    int n = be16s(r.data + 52) + 1, best = -1, best_d = 1 << 30;
    for (int i = 0; i < n && 54 + 6 * i + 6 <= (int)r.size; i++) {
        const uint8_t *a = r.data + 54 + 6 * i;
        int sz = be16s(a), style = be16s(a + 2), id = be16s(a + 4);
        if (style != 0 || sz == 0) continue; /* 0 = outline font */
        int d = sz > size ? (sz - size) * 2 + 1 : (size - sz) * 2; /* prefer a smaller strike on a tie */
        if (d < best_d) { best_d = d; best = id; *got_size = sz; }
    }
    return best;
}

static int parse_strike(Strike *s, const uint8_t *p, uint32_t size)
{
    if (size < 26) return -1;
    s->res = p;
    s->first = be16s(p + 2);
    s->last = be16s(p + 4);
    s->kern = be16s(p + 8);
    s->rect_h = be16s(p + 14);
    s->ascent = be16s(p + 18);
    s->descent = be16s(p + 20);
    s->leading = be16s(p + 22);
    s->row_bytes = be16s(p + 24) * 2;
    int nchars = s->last - s->first + 3; /* the glyphs, the missing-glyph symbol, and one end entry */
    uint32_t bits_size = (uint32_t)s->row_bytes * (uint32_t)s->rect_h;
    if (s->last < s->first || 26 + bits_size + 4u * (uint32_t)nchars > size) return -1;
    s->bits = p + 26;
    s->loc = s->bits + bits_size;
    s->ow = s->loc + 2 * nchars;
    return 0;
}

static const Strike *strike_for(int family, int size)
{
    for (int i = 0; i < nstrikes; i++)
        if (strikes[i].family == family && strikes[i].size == size) return strikes[i].found ? &strikes[i] : NULL;
    if (nstrikes == MAX_STRIKES) return NULL;
    Strike *s = &strikes[nstrikes++];
    memset(s, 0, sizeof *s);
    s->family = family;
    s->size = size;
    int got = 0, id = fond_strike(family, size, &got);
    ResData r;
    if (id >= 0 && (res_get(FOURCC("NFNT"), (int16_t)id, &r) == 0 ||
                    res_get(FOURCC("FONT"), (int16_t)id, &r) == 0))
        s->found = parse_strike(s, r.data, r.size) == 0;
    return s->found ? s : NULL;
}

static const Strike *current(void)
{
    const Strike *s = strike_for(cur_family, cur_size);
    if (!s && cur_family != FONT_NEW_YORK) s = strike_for(FONT_NEW_YORK, cur_size);
    return s;
}

int text_have_family(int family)
{
    ResData r;
    return find_fond(family, &r) == 0;
}

void text_font(int family) { cur_family = family; }
void text_size(int size) { cur_size = size; }
void text_face(int face) { cur_face = face; }
void text_color(uint8_t index) { cur_color = index; }
void text_move_to(int x, int y) { pen_x = x; pen_y = y; }
void text_move(int dx, int dy) { pen_x += dx; pen_y += dy; }
void text_pen(int *x, int *y) { *x = pen_x; *y = pen_y; }

/* Glyph index into the loc/ow tables, using the missing symbol when the
 * character is outside the font or has no glyph. */
static int glyph(const Strike *s, uint8_t c)
{
    int missing = s->last - s->first + 1;
    int g = c < s->first || c > s->last ? missing : c - s->first;
    if (be16(s->ow + 2 * g) == 0xFFFF) g = missing;
    return g;
}

static int advance(const Strike *s, uint8_t c)
{
    int g = glyph(s, c);
    uint16_t ow = be16(s->ow + 2 * g);
    if (ow == 0xFFFF) return 0;
    return (ow & 0xFF) + ((cur_face & FACE_BOLD) ? 1 : 0) - ((cur_face & FACE_CONDENSE) ? 1 : 0) +
           ((cur_face & FACE_EXTEND) ? 1 : 0);
}

int text_width(const uint8_t *str, int len)
{
    const Strike *s = current();
    if (!s) return 0;
    int w = 0;
    for (int i = 0; i < len; i++) w += advance(s, str[i]);
    return w;
}

int text_width_c(const char *str) { return text_width((const uint8_t *)str, (int)strlen(str)); }

static void plot(Surface d, int x, int y)
{
    if (x >= 0 && y >= 0 && x < d.width && y < d.height) d.pixels[y * d.pitch + x] = cur_color;
}

void text_draw(Surface dst, const uint8_t *str, int len)
{
    const Strike *s = current();
    if (!s) return;
    int start = pen_x;
    for (int i = 0; i < len; i++) {
        int g = glyph(s, str[i]);
        uint16_t ow = be16(s->ow + 2 * g);
        if (ow == 0xFFFF) continue;
        int col0 = be16(s->loc + 2 * g), col1 = be16(s->loc + 2 * g + 2);
        int ox = pen_x + s->kern + (ow >> 8), oy = pen_y - s->ascent;
        for (int y = 0; y < s->rect_h; y++) {
            const uint8_t *row = s->bits + y * s->row_bytes;
            for (int c = col0; c < col1; c++) {
                if (!(row[c >> 3] & (0x80 >> (c & 7)))) continue;
                int px = ox + c - col0, py = oy + y;
                if (cur_face & FACE_ITALIC) px += (s->ascent - y) / 2;
                plot(dst, px, py);
                if (cur_face & FACE_BOLD) plot(dst, px + 1, py);
            }
        }
        pen_x += advance(s, str[i]);
    }
    if (cur_face & FACE_UNDERLINE)
        for (int x = start; x < pen_x; x++) plot(dst, x, pen_y + 1);
}

void text_draw_c(Surface dst, const char *str) { text_draw(dst, (const uint8_t *)str, (int)strlen(str)); }

int text_ascent(void) { const Strike *s = current(); return s ? s->ascent : 0; }
int text_descent(void) { const Strike *s = current(); return s ? s->descent : 0; }
int text_leading(void) { const Strike *s = current(); return s ? s->leading : 0; }
