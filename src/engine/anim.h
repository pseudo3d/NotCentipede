/* The sprite engine: a port of Ambrosia's Animation Tool ("AT" routines).
 *
 * Sprites live in layers; layers are drawn in creation order, sprites in list
 * order, later ones on top. Each frame, anim_animate_frame calls every live
 * sprite's frame procedure (and its move procedure if visible: a hidden
 * sprite keeps animating but stands still), then
 * anim_composite_frame draws the background and the visible sprites into the
 * play area of the screen, presents it and waits for the frame time.
 *
 * Coordinates are 16.16 fixed point, relative to the play area's top-left.
 * Original structure offsets are noted for reference against the decompile.
 */
#ifndef ANIM_H
#define ANIM_H

#include "blit.h"
#include "palette.h"
#include "pict.h"

#include <stdint.h>

typedef int32_t Fixed;
#define FIX(n) ((Fixed)((n) * 65536))
#define FIX_INT(f) ((int16_t)((uint32_t)(f) >> 16))

/* A compiled sprite sheet (CompileSprite): frames laid out left to right. */
typedef struct {
    Image8 image;                     /* +0x04 pixmap, remapped to the game palette */
    int16_t top, left, bottom, right; /* +0x08 frame 1's rectangle within the sheet */
    int frames;                       /* +0x14 */
    int stride;                       /* +0x18 */
    int16_t pict_id;                  /* +0x10 */
} SpriteSheet;

/* CompileSprite(device, pictID, frames, frameRect, stride, clut). */
int sheet_load(SpriteSheet *s, int16_t pict_id, int frames, IRect frame, int stride, const Palette *pal);
/* CompileSingleDraw(pictID): the whole picture as one frame. */
int sheet_load_single(SpriteSheet *s, int16_t pict_id, const Palette *pal);
void sheet_free(SpriteSheet *s);

typedef struct Sprite Sprite;
typedef struct Layer Layer;
typedef void (*SpriteProc)(Sprite *);

struct Sprite {
    const SpriteSheet *sheet; /* +0x00 */
    uint8_t dirty;            /* +0x04 */
    uint8_t redraw;           /* +0x05 frames of forced redraw (starts at 4) */
    SpriteProc frame_proc;    /* +0x08 animation: called every frame while alive */
    SpriteProc move;          /* +0x0C movement: called every frame while alive and visible */
    Fixed x, y;               /* +0x10, +0x14 */
    Fixed old_x, old_y;       /* +0x18, +0x1C */
    Fixed dx, dy;             /* +0x20, +0x24 velocity, used by move procedures */
    int32_t face;             /* +0x28 current frame, 1-based */
    int32_t old_face;         /* +0x2C */
    int32_t frames;           /* +0x30 */
    int32_t g34, g38;         /* +0x34, +0x38 game-specific */
    int16_t top, left, bottom, right; /* +0x3C bounding box (half-open), refreshed each frame */
    int32_t g44, g48;         /* +0x44, +0x48 game-specific */
    int32_t height;           /* +0x4C frame rectangle bottom */
    int32_t width;            /* +0x50 frame rectangle right */
    uint32_t kind;            /* +0x54 four-character type, e.g. 'shot' */
    int16_t g58, g5a;         /* +0x58, +0x5A game-specific */
    uint8_t dead;             /* +0x5C marked for disposal */
    uint8_t dying;            /* +0x5D dead for one frame: skip drawing, free next frame */
    uint8_t g5e;              /* +0x5E game-specific */
    uint8_t visible;          /* +0x5F */
    uint8_t g60;              /* +0x60 game-specific */
    uint8_t old_visible;      /* +0x61 */
    uint8_t drawn;            /* +0x62 */
    uint8_t g63;              /* +0x63 game-specific */
    Sprite *next;             /* +0x64 */
    Sprite *prev;             /* +0x68 */
    void *user;               /* port addition: heap data owned by the sprite (the original's +0x58
                                 pointer, e.g. a centipede segment's path); freed with it */
};

struct Layer {
    uint32_t kind;  /* four-character name: 'play', 'pede', 'shrm', 'xtra', 'expl' */
    uint8_t flag;   /* +0x04 */
    Sprite *sprites;
    Layer *next;
};

/* OpenAnimationTool: play area in screen coordinates, frame time in 60 Hz ticks,
 * and the palette whose white is the transparent color. */
int anim_open(IRect area, int ticks_per_frame, const Palette *pal);
void anim_close(void);

Layer *anim_new_layer(uint32_t kind);
Sprite *anim_new_sprite(const SpriteSheet *sheet, uint32_t kind, Layer *layer);
void anim_dispose_sprite(Layer *layer, Sprite *s);
void anim_dispose_all(void); /* every sprite in every layer */

static inline void anim_show(Sprite *s) { s->visible = 1; }
static inline void anim_hide(Sprite *s) { s->visible = 0; }

/* FindFaceRect: the sheet rectangle of a frame (frames past the end use frame 1). */
IRect anim_face_rect(const SpriteSheet *sheet, int face);

/* AnimateFrame: run move/frame procedures, refresh bounds, free dead sprites. */
void anim_animate_frame(void);

/* CompositeFrame: draw background and sprites to the screen, present, and
 * wait until the frame time has passed since the previous frame. */
void anim_composite_frame(void);

/* CollisionCheck: first live, visible sprite in layer (other than s) whose
 * bounding box overlaps s's, or NULL. */
Sprite *anim_collision_check(const Sprite *s, const Layer *layer);

/* The background the sprites are drawn over, the size of the play area.
 * Game code draws into it (SetPortToBackground). */
Image8 *anim_background(void);
Surface anim_background_surface(void);
IRect anim_area(void);

/* The 8-bit index used as transparent (white in the game palette). */
uint8_t anim_transparent_index(void);

#endif
