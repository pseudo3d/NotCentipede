#include "anim.h"
#include "timing.h"
#include "video.h"

#include <stdlib.h>
#include <string.h>

static struct {
    IRect area;           /* play area on screen */
    Image8 background;    /* play-area-sized, game palette */
    Layer *layers;
    int ticks_per_frame;
    uint32_t last_frame;
    uint8_t transparent;
    int open;
} st;

/* ---------- sprite sheets ---------- */

int sheet_load(SpriteSheet *s, int16_t pict_id, int frames, IRect frame, int stride, const Palette *pal)
{
    memset(s, 0, sizeof *s);
    if (pict_load(pict_id, &s->image) != 0) return -1;
    if (pal) image_remap(&s->image, pal);
    s->top = (int16_t)frame.top;
    s->left = (int16_t)frame.left;
    s->bottom = (int16_t)frame.bottom;
    s->right = (int16_t)frame.right;
    s->frames = frames;
    s->stride = stride;
    s->pict_id = pict_id;
    return 0;
}

int sheet_load_single(SpriteSheet *s, int16_t pict_id, const Palette *pal)
{
    Image8 probe;
    if (pict_load(pict_id, &probe) != 0) return -1;
    IRect r = {0, 0, probe.width, probe.height};
    int stride = probe.width + 1;
    image_free(&probe);
    return sheet_load(s, pict_id, 1, r, stride, pal);
}

void sheet_free(SpriteSheet *s)
{
    image_free(&s->image);
    memset(s, 0, sizeof *s);
}

/* ---------- stage ---------- */

int anim_open(IRect area, int ticks_per_frame, const Palette *pal)
{
    anim_close();
    int w = area.right - area.left, h = area.bottom - area.top;
    if (w <= 0 || h <= 0) return -1;
    st.background.pixels = calloc((size_t)w * h, 1);
    if (!st.background.pixels) return -1;
    st.background.width = w;
    st.background.height = h;
    st.background.complete = 1;
    if (pal) st.background.palette = *pal;
    st.transparent = pal ? palette_nearest(pal, (RGB8){255, 255, 255}) : 0;
    /* The original paints both buffers black (ForeColor 33 = black). */
    uint8_t black = pal ? palette_nearest(pal, (RGB8){0, 0, 0}) : 255;
    memset(st.background.pixels, black, (size_t)w * h);
    st.area = area;
    st.ticks_per_frame = ticks_per_frame;
    st.last_frame = tick_count();
    st.open = 1;
    return 0;
}

void anim_dispose_all(void)
{
    for (Layer *l = st.layers; l; l = l->next)
        while (l->sprites) anim_dispose_sprite(l, l->sprites);
}

void anim_close(void)
{
    if (!st.open) return;
    anim_dispose_all();
    while (st.layers) {
        Layer *n = st.layers->next;
        free(st.layers);
        st.layers = n;
    }
    image_free(&st.background);
    memset(&st, 0, sizeof st);
}

Layer *anim_new_layer(uint32_t kind)
{
    Layer *l = calloc(1, sizeof *l);
    if (!l) return NULL;
    l->kind = kind;
    Layer **p = &st.layers;
    while (*p) p = &(*p)->next;
    *p = l;
    return l;
}

Sprite *anim_new_sprite(const SpriteSheet *sheet, uint32_t kind, Layer *layer)
{
    Sprite *s = calloc(1, sizeof *s);
    if (!s) return NULL;
    s->sheet = sheet;
    s->kind = kind;
    s->old_visible = 1;
    s->visible = 1;
    s->width = sheet ? sheet->right : 0;
    s->height = sheet ? sheet->bottom : 0;
    s->frames = sheet ? sheet->frames : 0;
    s->old_face = 1;
    s->face = 1;
    s->dirty = 1;
    s->redraw = 4;
    /* Appended at the end of the layer's list, as ATNewSprite does. */
    if (!layer->sprites) {
        layer->sprites = s;
    } else {
        Sprite *t = layer->sprites;
        while (t->next) t = t->next;
        t->next = s;
        s->prev = t;
    }
    return s;
}

void anim_dispose_sprite(Layer *layer, Sprite *s)
{
    if (!layer || !s) return;
    if (layer->sprites == s) layer->sprites = s->next;
    if (s->prev) s->prev->next = s->next;
    if (s->next) s->next->prev = s->prev;
    free(s->user);
    free(s);
}

IRect anim_face_rect(const SpriteSheet *sh, int face)
{
    if (face > sh->frames) face = 1;
    /* Frames step by the frame rectangle's right edge, which equals the stride
     * for every sheet with more than one frame. */
    int left = sh->left + (face - 1) * sh->right;
    return (IRect){left, sh->top, left + (sh->right - sh->left), sh->top + (sh->bottom - sh->top)};
}

void anim_animate_frame(void)
{
    for (Layer *l = st.layers; l; l = l->next) {
        Sprite *s = l->sprites;
        while (s) {
            if (!s->dead) {
                /* As AnimateFrame: the frame (animation) procedure at +0x08
                 * always, the move procedure at +0x0C only while visible. */
                if (s->frame_proc) s->frame_proc(s);
                if (s->move && s->visible) s->move(s);
            }
            s->left = (int16_t)((uint32_t)(s->x + 1) >> 16);
            s->top = (int16_t)((uint32_t)(s->y + 1) >> 16);
            s->right = (int16_t)(s->left + s->width - 1);
            s->bottom = (int16_t)(s->top + s->height - 1);
            Sprite *next = s->next;
            if (s->dead) {
                if (!s->dying) s->dying = 1;
                else anim_dispose_sprite(l, s);
            }
            s = next;
        }
    }
}

void anim_composite_frame(void)
{
    Surface screen = surface_of_screen();
    IRect a = st.area;
    /* Background, then every visible sprite clipped to the play area. */
    IRect whole = {0, 0, st.background.width, st.background.height};
    blit_copy(screen, a.left, a.top, &st.background, whole, 0);
    Surface play = {screen.pixels + a.top * screen.pitch + a.left, a.right - a.left, a.bottom - a.top, screen.pitch};
    for (Layer *l = st.layers; l; l = l->next)
        for (Sprite *s = l->sprites; s; s = s->next) {
            if (!s->sheet || !s->visible || s->dying) continue;
            /* The frame's top-left lands at the sprite's integer position: the
             * original offsets frame 1's rectangle by (x - left, y - top). */
            IRect src = anim_face_rect(s->sheet, s->face);
            int X = FIX_INT(s->x), Y = FIX_INT(s->y);
            const Image8 *img = &s->sheet->image;
            /* Pixels matching the background color (white) are skipped. */
            for (int y = src.top; y < src.bottom; y++) {
                int py = Y + (y - src.top);
                if (y < 0 || y >= img->height || py < 0 || py >= play.height) continue;
                const uint8_t *in = img->pixels + y * img->width;
                uint8_t *out = play.pixels + py * play.pitch;
                for (int x = src.left; x < src.right; x++) {
                    int px = X + (x - src.left);
                    if (x < 0 || x >= img->width || px < 0 || px >= play.width) continue;
                    if (in[x] != st.transparent) out[px] = in[x];
                }
            }
        }
    /* Remember this frame's state, as the original does for its dirty rectangles. */
    for (Layer *l = st.layers; l; l = l->next)
        for (Sprite *s = l->sprites; s; s = s->next) {
            s->old_x = s->x;
            s->old_y = s->y;
            s->drawn = 1;
            s->old_visible = s->visible;
            s->old_face = s->face;
            if (s->redraw) s->redraw--;
        }
    video_present();
    wait_until_tick(st.last_frame + (uint32_t)st.ticks_per_frame);
    st.last_frame = tick_count();
}

Sprite *anim_collision_check(const Sprite *s, const Layer *layer)
{
    for (Sprite *t = layer->sprites; t; t = t->next) {
        if (t == s || s->dead || t->dead || !t->visible || !s->visible || !t->old_visible ||
            !s->old_visible || !t->sheet || !s->sheet)
            continue;
        /* SectRect on the half-open bounding boxes. */
        if (t->left < s->right && s->left < t->right && t->top < s->bottom && s->top < t->bottom) return t;
    }
    return NULL;
}

Image8 *anim_background(void) { return &st.background; }

Surface anim_background_surface(void) { return surface_of_image(&st.background); }

IRect anim_area(void) { return st.area; }

uint8_t anim_transparent_index(void) { return st.transparent; }
