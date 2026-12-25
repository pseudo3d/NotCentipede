#include "pict.h"
#include "be.h"
#include "resfile.h"
#include "blit.h"
#include "text.h"

#include <stdlib.h>
#include <string.h>

typedef struct {
    const uint8_t *p, *end;
    int bad;
} Reader;

static int need(Reader *r, uint32_t n)
{
    if (r->bad || (uint32_t)(r->end - r->p) < n) { r->bad = 1; return 0; }
    return 1;
}
static uint16_t rd16(Reader *r) { if (!need(r, 2)) return 0; uint16_t v = be16(r->p); r->p += 2; return v; }
static uint32_t rd32(Reader *r) { if (!need(r, 4)) return 0; uint32_t v = be32(r->p); r->p += 4; return v; }
static void skip(Reader *r, uint32_t n) { if (need(r, n)) r->p += n; }

typedef struct { int16_t top, left, bottom, right; } Rect;
static Rect rd_rect(Reader *r)
{
    Rect x;
    x.top = (int16_t)rd16(r); x.left = (int16_t)rd16(r);
    x.bottom = (int16_t)rd16(r); x.right = (int16_t)rd16(r);
    return x;
}

/* PackBits: unpacks into dst (exactly n bytes). Returns bytes consumed, or -1. */
static int unpack_bits(const uint8_t *src, int srclen, uint8_t *dst, int n)
{
    int i = 0, o = 0;
    while (o < n && i < srclen) {
        int8_t c = (int8_t)src[i++];
        if (c >= 0) {
            int len = c + 1;
            if (i + len > srclen || o + len > n) return -1;
            memcpy(dst + o, src + i, len);
            i += len; o += len;
        } else if (c != -128) {
            int len = 1 - c;
            if (i >= srclen || o + len > n) return -1;
            memset(dst + o, src[i++], len);
            o += len;
        }
    }
    return o == n ? i : -1;
}

/* Draws one (Pack)BitsRect opcode into the output image. */
static int draw_bits(Reader *r, int op, Image8 *img, Rect frame, int *have_palette)
{
    if (op == 0x9A || op == 0x9B) return -1; /* DirectBits: not used by Apeiron */
    uint16_t rowbytes = rd16(r);
    int is_pixmap = rowbytes & 0x8000;
    rowbytes &= 0x3FFF;
    Rect bounds = rd_rect(r);
    int depth = 1;
    Palette pal;
    memset(&pal, 0, sizeof pal);
    pal.count = 2;
    pal.color[0] = (RGB8){255, 255, 255};
    pal.color[1] = (RGB8){0, 0, 0};
    if (is_pixmap) {
        skip(r, 18);              /* pmVersion, packType, packSize, hRes, vRes, pixelType */
        depth = rd16(r);          /* pixelSize */
        skip(r, 2 + 2 + 4 + 4 + 4); /* cmpCount, cmpSize, planeBytes, pmTable, pmReserved */
        if (r->bad) return -1;
        int used = palette_parse_ctab(r->p, (uint32_t)(r->end - r->p), &pal);
        if (used < 0) return -1;
        skip(r, used);
    }
    if (depth != 1 && depth != 2 && depth != 4 && depth != 8) return -1;
    Rect src = rd_rect(r), dst = rd_rect(r);
    rd16(r); /* transfer mode */
    if (op == 0x91 || op == 0x99) skip(r, rd16(r) - 2); /* mask region */
    if (r->bad) return -1;

    if (!*have_palette) { img->palette = pal; *have_palette = 1; }

    int bw = bounds.right - bounds.left, bh = bounds.bottom - bounds.top;
    if (bw <= 0 || bh <= 0 || rowbytes == 0) return -1;
    uint8_t *row = malloc(rowbytes);
    if (!row) return -1;
    int packed = (op == 0x98 || op == 0x99) && rowbytes >= 8;
    int ok = 0;
    for (int y = 0; y < bh; y++) {
        if (packed) {
            int len = rowbytes > 250 ? rd16(r) : (need(r, 1) ? *r->p++ : 0);
            if (!need(r, len) || unpack_bits(r->p, len, row, rowbytes) < 0) goto done;
            r->p += len;
        } else {
            if (!need(r, rowbytes)) goto done;
            memcpy(row, r->p, rowbytes);
            r->p += rowbytes;
        }
        int sy = bounds.top + y;
        if (sy < src.top || sy >= src.bottom) continue;
        int dy = dst.top + (sy - src.top) - frame.top;
        if (dy < 0 || dy >= img->height) continue;
        for (int x = 0; x < bw; x++) {
            int sx = bounds.left + x;
            if (sx < src.left || sx >= src.right) continue;
            int dx = dst.left + (sx - src.left) - frame.left;
            if (dx < 0 || dx >= img->width) continue;
            int bit = x * depth;
            int v = (row[bit >> 3] >> (8 - depth - (bit & 7))) & ((1 << depth) - 1);
            /* Indices are kept relative to the first table; later tables are remapped. */
            uint8_t idx = (uint8_t)v;
            if (memcmp(&pal, &img->palette, sizeof pal) != 0)
                idx = palette_nearest(&img->palette, pal.color[v]);
            img->pixels[dy * img->width + dx] = idx;
        }
    }
    ok = 1;
done:
    free(row);
    return ok ? 0 : -1;
}

/* The standard 8-bit Mac palette: a 6x6x6 color cube from white to black,
 * then ramps of red, green, blue and gray, then black. Used for pictures
 * that draw before (or without) any pixmap of their own. */
static void mac_system_palette(Palette *p)
{
    static const uint8_t cube[6] = {0xFF, 0xCC, 0x99, 0x66, 0x33, 0x00};
    static const uint8_t ramp[10] = {0xEE, 0xDD, 0xBB, 0xAA, 0x88, 0x77, 0x55, 0x44, 0x22, 0x11};
    int n = 0;
    p->count = 256;
    for (int r = 0; r < 6; r++)
        for (int g = 0; g < 6; g++)
            for (int b = 0; b < 6; b++)
                if (n < 215) p->color[n++] = (RGB8){cube[r], cube[g], cube[b]};
    for (int c = 0; c < 4; c++)
        for (int i = 0; i < 10; i++)
            p->color[n++] = (RGB8){(uint8_t)(c == 0 || c == 3 ? ramp[i] : 0), (uint8_t)(c == 1 || c == 3 ? ramp[i] : 0),
                                   (uint8_t)(c == 2 || c == 3 ? ramp[i] : 0)};
    p->color[255] = (RGB8){0, 0, 0};
}

/* The old QuickDraw color constants (ForeColor/BackColor, FgColor opcode). */
static RGB8 old_color(uint32_t c)
{
    switch (c) {
    case 30: return (RGB8){255, 255, 255};
    case 69: return (RGB8){252, 243, 5};
    case 137: return (RGB8){242, 8, 132};
    case 205: return (RGB8){221, 8, 6};
    case 273: return (RGB8){2, 171, 234};
    case 341: return (RGB8){0, 128, 17};
    case 409: return (RGB8){0, 0, 212};
    default: return (RGB8){0, 0, 0};
    }
}

typedef struct {
    Image8 *img;
    Rect frame;
    uint8_t fg, bk;
    int pen_w, pen_h;
    int pen_x, pen_y;   /* pen location, picture coordinates */
    int text_x, text_y; /* origin of the last text drawn */
    int font, size, face;
} DrawState;

static void put(DrawState *st, int x, int y, uint8_t c)
{
    x -= st->frame.left;
    y -= st->frame.top;
    if (x >= 0 && y >= 0 && x < st->img->width && y < st->img->height) st->img->pixels[y * st->img->width + x] = c;
}

static void fill_rect(DrawState *st, Rect r, uint8_t c)
{
    for (int y = r.top; y < r.bottom; y++)
        for (int x = r.left; x < r.right; x++) put(st, x, y, c);
}

static void frame_rect(DrawState *st, Rect r)
{
    fill_rect(st, (Rect){r.top, r.left, (int16_t)(r.top + st->pen_h), r.right}, st->fg);
    fill_rect(st, (Rect){(int16_t)(r.bottom - st->pen_h), r.left, r.bottom, r.right}, st->fg);
    fill_rect(st, (Rect){r.top, r.left, r.bottom, (int16_t)(r.left + st->pen_w)}, st->fg);
    fill_rect(st, (Rect){r.top, (int16_t)(r.right - st->pen_w), r.bottom, r.right}, st->fg);
}

/* Ovals: inside the ellipse inscribed in r (fill), or within a pen width of
 * its edge (frame). */
static int in_oval(Rect r, int x, int y, int inset)
{
    double cx = (r.left + r.right) / 2.0, cy = (r.top + r.bottom) / 2.0;
    double rx = (r.right - r.left) / 2.0 - inset, ry = (r.bottom - r.top) / 2.0 - inset;
    if (rx <= 0 || ry <= 0) return 0;
    double dx = (x + 0.5 - cx) / rx, dy = (y + 0.5 - cy) / ry;
    return dx * dx + dy * dy <= 1.0;
}

static void oval(DrawState *st, Rect r, uint8_t c, int frame)
{
    for (int y = r.top; y < r.bottom; y++)
        for (int x = r.left; x < r.right; x++)
            if (in_oval(r, x, y, 0) && (!frame || !in_oval(r, x, y, st->pen_w))) put(st, x, y, c);
}

/* A line with QuickDraw's pen: a pen-sized rectangle hanging below and to
 * the right of each point. */
static void line_to(DrawState *st, int x1, int y1)
{
    int x0 = st->pen_x, y0 = st->pen_y;
    int dx = abs(x1 - x0), dy = -abs(y1 - y0), sx = x0 < x1 ? 1 : -1, sy = y0 < y1 ? 1 : -1, err = dx + dy;
    for (;;) {
        fill_rect(st, (Rect){(int16_t)y0, (int16_t)x0, (int16_t)(y0 + st->pen_h), (int16_t)(x0 + st->pen_w)}, st->fg);
        if (x0 == x1 && y0 == y1) break;
        int e2 = 2 * err;
        if (e2 >= dy) { err += dy; x0 += sx; }
        if (e2 <= dx) { err += dx; y0 += sy; }
    }
    st->pen_x = x1;
    st->pen_y = y1;
}

static void draw_text(DrawState *st, Reader *r)
{
    if (!need(r, 1)) return;
    int n = *r->p++;
    if (!need(r, (uint32_t)n)) return;
    text_font(st->font);
    text_size(st->size);
    text_face(st->face);
    text_color(st->fg);
    text_move_to(st->text_x - st->frame.left, st->text_y - st->frame.top);
    text_draw(surface_of_image(st->img), r->p, n);
    r->p += n;
}

static RGB8 rd_rgb(Reader *r)
{
    uint16_t c[3] = {rd16(r), rd16(r), rd16(r)};
    return (RGB8){(uint8_t)(c[0] >> 8), (uint8_t)(c[1] >> 8), (uint8_t)(c[2] >> 8)};
}

static int pict_decode_impl(const uint8_t *data, uint32_t size, const Palette *fixed, Image8 *out)
{
    memset(out, 0, sizeof *out);
    Reader r = {data, data + size, 0};
    rd16(&r); /* picSize (unreliable for large pictures) */
    Rect frame = rd_rect(&r);
    int v2;
    if (r.bad) return -1;
    if (need(&r, 2) && r.p[0] == 0x11 && r.p[1] == 0x01) { v2 = 0; r.p += 2; }
    else if (rd16(&r) == 0x0011 && rd16(&r) == 0x02FF) v2 = 1;
    else return -1;
    out->width = frame.right - frame.left;
    out->height = frame.bottom - frame.top;
    if (out->width <= 0 || out->height <= 0 || out->width > 4096 || out->height > 4096) return -1;
    out->pixels = malloc((size_t)out->width * out->height);
    if (!out->pixels) return -1;
    int have_palette = 0;
    if (fixed) {
        out->palette = *fixed;
        have_palette = 1;
    } else {
        out->palette.count = 2;
        out->palette.color[0] = (RGB8){255, 255, 255};
        out->palette.color[1] = (RGB8){0, 0, 0};
    }
    /* Pictures start on a white background (index 0 in Mac tables). */
    memset(out->pixels, fixed ? palette_nearest(fixed, (RGB8){255, 255, 255}) : 0, (size_t)out->width * out->height);

    DrawState st = {out, frame, 0, 0, 1, 1, 0, 0, 0, 0, 0, 12, 0};
    int colors_ready = 0;
    RGB8 fg_rgb = {0, 0, 0}, bk_rgb = {255, 255, 255};
    Rect last_rect = {0, 0, 0, 0};

    for (;;) {
        uint16_t op;
        if (v2) {
            if ((r.p - data) & 1) skip(&r, 1);
            op = rd16(&r);
        } else {
            op = need(&r, 1) ? *r.p++ : 0xFF;
        }
        if (r.bad) break;
        /* Drawing needs a palette; a picture that draws before any pixmap of
         * its own gets the standard Mac palette. */
        if (op >= 0x20 && op < 0x90 && !colors_ready) {
            if (!have_palette) {
                mac_system_palette(&out->palette);
                have_palette = 1;
            }
            colors_ready = 1;
        }
        if (colors_ready) {
            st.fg = palette_nearest(&out->palette, fg_rgb);
            st.bk = palette_nearest(&out->palette, bk_rgb);
        }
        switch (op) {
        case 0x00FF: out->complete = 1; return 0;           /* OpEndPic (0xFF in version 1) */
        case 0x0000: case 0x001E: case 0x001C: case 0x0038: break;
        case 0x0C00: skip(&r, 24); break;                    /* HeaderOp */
        case 0x0001: skip(&r, rd16(&r) - 2); break;          /* Clip region */
        case 0x0002: case 0x0009: case 0x000A: skip(&r, 8); break; /* patterns: treated as solid */
        case 0x0003: st.font = (int16_t)rd16(&r); break;
        case 0x0004: st.face = need(&r, 1) ? *r.p++ : 0; break;
        case 0x0005: case 0x0008: case 0x0015: case 0x0016: case 0x00A0: skip(&r, 2); break;
        case 0x0006: case 0x000B: case 0x000C: skip(&r, 4); break;
        case 0x0007: st.pen_h = (int16_t)rd16(&r); st.pen_w = (int16_t)rd16(&r); break;
        case 0x000D: st.size = (int16_t)rd16(&r); break;
        case 0x000E: fg_rgb = old_color(rd32(&r)); break;
        case 0x000F: bk_rgb = old_color(rd32(&r)); break;
        case 0x0010: skip(&r, 8); break;
        case 0x0011: skip(&r, 1); break;
        case 0x001A: fg_rgb = rd_rgb(&r); break;
        case 0x001B: bk_rgb = rd_rgb(&r); break;
        case 0x001D: case 0x001F: skip(&r, 6); break;
        case 0x0020: {                                       /* Line */
            st.pen_y = (int16_t)rd16(&r); st.pen_x = (int16_t)rd16(&r);
            int y = (int16_t)rd16(&r), x = (int16_t)rd16(&r);
            line_to(&st, x, y);
            break;
        }
        case 0x0021: { int y = (int16_t)rd16(&r), x = (int16_t)rd16(&r); line_to(&st, x, y); break; }
        case 0x0022: {                                       /* ShortLine */
            st.pen_y = (int16_t)rd16(&r); st.pen_x = (int16_t)rd16(&r);
            if (!need(&r, 2)) break;
            int dh = (int8_t)r.p[0], dv = (int8_t)r.p[1];
            r.p += 2;
            line_to(&st, st.pen_x + dh, st.pen_y + dv);
            break;
        }
        case 0x0023: {
            if (!need(&r, 2)) break;
            int dh = (int8_t)r.p[0], dv = (int8_t)r.p[1];
            r.p += 2;
            line_to(&st, st.pen_x + dh, st.pen_y + dv);
            break;
        }
        case 0x0028: st.text_y = (int16_t)rd16(&r); st.text_x = (int16_t)rd16(&r); draw_text(&st, &r); break;
        case 0x0029: if (need(&r, 1)) st.text_x += *r.p++; draw_text(&st, &r); break;
        case 0x002A: if (need(&r, 1)) st.text_y += *r.p++; draw_text(&st, &r); break;
        case 0x002B:
            if (need(&r, 2)) { st.text_x += r.p[0]; st.text_y += r.p[1]; r.p += 2; }
            draw_text(&st, &r);
            break;
        case 0x0024: case 0x0025: case 0x0026: case 0x0027:
        case 0x002C: case 0x002D: case 0x002E: case 0x002F:
            skip(&r, rd16(&r));                              /* fontName, glyphState and the like */
            break;
        case 0x0030: case 0x0031: case 0x0032: case 0x0033: case 0x0034:
        case 0x0040: case 0x0041: case 0x0042: case 0x0043: case 0x0044:
        case 0x0050: case 0x0051: case 0x0052: case 0x0053: case 0x0054:
            last_rect = rd_rect(&r);
            /* fall through */
        case 0x0039: case 0x003A: case 0x003B: case 0x003C:
        case 0x0048: case 0x0049: case 0x004A: case 0x004B: case 0x004C:
        case 0x0058: case 0x0059: case 0x005A: case 0x005B: case 0x005C: {
            int verb = op & 7, is_oval = (op & 0xF0) == 0x50; /* 0 frame, 1 paint, 2 erase, 3 invert, 4 fill */
            uint8_t c = verb == 2 ? st.bk : st.fg;
            if (verb == 3) break;
            if (is_oval) oval(&st, last_rect, c, verb == 0);
            else if (verb == 0) frame_rect(&st, last_rect);
            else fill_rect(&st, last_rect, c); /* round rectangles are drawn square */
            break;
        }
        case 0x00A1: skip(&r, 2); skip(&r, rd16(&r)); break; /* LongComment */
        case 0x0090: case 0x0091: case 0x0098: case 0x0099:
            if (draw_bits(&r, op, out, frame, &have_palette) != 0) { out->stop_opcode = op; return 0; }
            colors_ready = 0; /* the palette may have just been set */
            break;
        default:
            out->stop_opcode = op;
            return 0;
        }
    }
    out->stop_opcode = -1;
    return 0;
}

int pict_decode(const uint8_t *data, uint32_t size, Image8 *out) { return pict_decode_impl(data, size, NULL, out); }

int pict_decode_into(const uint8_t *data, uint32_t size, const Palette *pal, Image8 *out)
{
    return pict_decode_impl(data, size, pal, out);
}

int pict_load(int16_t id, Image8 *out)
{
    ResData r;
    if (res_get(FOURCC("PICT"), id, &r) != 0) return -1;
    return pict_decode(r.data, r.size, out);
}

int pict_load_into(int16_t id, const Palette *pal, Image8 *out)
{
    ResData r;
    if (res_get(FOURCC("PICT"), id, &r) != 0) return -1;
    return pict_decode_into(r.data, r.size, pal, out);
}

void image_remap(Image8 *img, const Palette *pal)
{
    uint8_t map[256];
    for (int i = 0; i < 256; i++) map[i] = palette_nearest(pal, img->palette.color[i]);
    for (int i = 0; i < img->width * img->height; i++) img->pixels[i] = map[img->pixels[i]];
    img->palette = *pal;
}

void image_free(Image8 *img)
{
    free(img->pixels);
    img->pixels = NULL;
}
