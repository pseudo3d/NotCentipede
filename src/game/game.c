/* Apeiron's game logic: state, levels, the mushroom field, the shooter and
 * its shots. Each function notes the original it was ported from.
 *
 * Not yet ported (later chunks): the centipede, fleas, scorpions, geckos and
 * the other extras, power-ups, the side-panel displays, palette effects,
 * pausing and the end-of-game screens.
 */
#include "game.h"
#include "game_int.h"
#include "panel.h"

#include "be.h"
#include "input.h"
#include "ppat.h"
#include "resfile.h"
#include "sheets.h"
#include "timing.h"
#include "video.h"

#include <stdlib.h>
#include <string.h>

Game game;

/* ---------- random numbers (FastRandom) ---------- */

static uint32_t rng_state = 0x2545F491u;

void fast_random_seed(uint32_t seed) { rng_state = seed ? seed : 0x2545F491u; }

int fast_random(int n)
{
    if (n <= 0) return 0;
    rng_state ^= rng_state << 13;
    rng_state ^= rng_state >> 17;
    rng_state ^= rng_state << 5;
    return (int)(rng_state % (uint32_t)n);
}

/* ---------- sounds (LoadApeironSounds, ST_SimplePlay) ---------- */

enum { MAX_SOUNDS = 64 };
static Sound sounds[MAX_SOUNDS];
static int sound_count;

int game_load_sounds(void)
{
    int n = res_count(FOURCC("snd "));
    for (int i = 0; i < n && sound_count < MAX_SOUNDS; i++) {
        int16_t id;
        if (res_id_at(FOURCC("snd "), i, &id) != 0) continue;
        if (sound_load(id, &sounds[sound_count]) == 0) sound_count++;
    }
    return sound_count;
}

const Sound *game_sound(int16_t id)
{
    for (int i = 0; i < sound_count; i++)
        if (sounds[i].id == id) return &sounds[i];
    return NULL;
}

/* The original passes volume 0x100 (full) everywhere; the mixer's full is 128. */
void game_play(int16_t id, int priority)
{
    const Sound *s = game_sound(id);
    if (s) sound_simple_play(s, priority, 128);
}

/* ---------- small sprite effects ---------- */

void kill(Sprite *s)
{
    anim_hide(s);
    s->dead = 1;
}

/* ScumMoveProc / ScumFrameProc: particles that fall and fade over 12 frames. */
static void scum_move(Sprite *s)
{
    s->dy += 0x8000;
    s->x += s->dx;
    s->y += s->dy;
    if (s->x < 0 || s->y < 0 || FIX_INT(s->x) > 0x1ac || FIX_INT(s->y) > 0x1dc) kill(s);
}

static void scum_frame(Sprite *s)
{
    if (++s->face > 12) {
        s->face = 1;
        kill(s);
    }
}

Fixed random_speed(void)
{
    Fixed v = (fast_random(20) + 2) * 0x4000;
    return fast_random(2) == 0 ? -v : v;
}

/* CreateScumSplash: 1-5 particles from a point. */
void create_scum_splash(int x, int y)
{
    for (int n = fast_random(5) + 1; n; n--) {
        Sprite *s = anim_new_sprite(&sheets[SHEET_SCUM], FOURCC("scum"), game.expl);
        if (!s) return;
        s->x = FIX(x);
        s->y = FIX(y);
        s->frame_proc = scum_frame;
        s->move = scum_move;
        s->g60 = 0;
        s->left = (int16_t)x;
        s->top = (int16_t)y;
        /* The original draws both speeds before negating (two calls each). */
        s->dx = random_speed();
        s->dy = random_speed();
        s->g5e = 1;
    }
}

/* PointsMoveProc: drift for 20 frames. g58 counts the frames. */
static void points_move(Sprite *s)
{
    s->y -= s->dy;
    s->x -= s->dx;
    if (++s->g58 == 20) kill(s);
    if (s->y < 0) {
        s->y = 0;
        kill(s);
    }
    if (s->x < 0) {
        s->x = 0;
        kill(s);
    }
    if (FIX_INT(s->x) > 0x1a8) {
        s->x = 0x1a0; /* sic: the original stores 0x1a0, not 0x1a0 << 16 */
        kill(s);
    }
}

/* CreatePoints: one digit sprite per decimal digit, fanning out as they rise. */
static void create_digits(const Sprite *at, int value, int sheet)
{
    int16_t digit[16];
    int n = 0;
    while ((int16_t)value > 0 && n < 16) {
        digit[n++] = (int16_t)(value % 10 + 1);
        value /= 10;
    }
    int spread = ((n - 1) >> 1) * 2;
    if (n % 2 == 0) spread++;
    while (n > 0) {
        n--;
        Sprite *s = anim_new_sprite(&sheets[sheet], FOURCC("scor"), game.expl);
        if (!s) return;
        s->x = at->x + at->width * 0x8000;
        s->y = at->y + at->height * 0x8000;
        s->left = FIX_INT(s->x);
        s->top = FIX_INT(s->y);
        s->frame_proc = NULL; /* PointsFrameProc does nothing */
        s->move = points_move;
        s->face = digit[n];
        s->g60 = 0;
        s->g58 = 0;
        s->dx = spread << 16;
        s->dy = 0x10000;
        s->g5e = 1;
        spread -= 2;
    }
}

/* CreatePoints / CreateBonusPoints: the same, in blue or red digits. */
void create_points(const Sprite *at, int value) { create_digits(at, value, SHEET_POINTS); }
void create_bonus_points(const Sprite *at, int value) { create_digits(at, value, SHEET_POINTS_BONUS); }

/* ExploFrameProc: play the sheet once. */
static void explo_frame(Sprite *s)
{
    if (++s->face > s->frames) {
        s->face = s->frames;
        kill(s);
    }
}

/* CreateExplosion: an explosion sheet played over a sprite, kept in the play area. */
void create_explosion(const Sprite *at, int sheet)
{
    Sprite *s = anim_new_sprite(&sheets[sheet], FOURCC("expl"), game.expl);
    if (!s) return;
    s->x = at->x;
    s->y = at->y;
    s->frame_proc = explo_frame;
    s->move = NULL; /* ExploMoveProc does nothing */
    s->face = 1;
    s->g60 = 0;
    s->g5e = 1;
    s->g34 = 4;
    s->top = at->top;
    s->left = at->left;
    s->bottom = at->bottom;
    s->right = at->right;
    if (s->left + s->width > 0x1b0) {
        s->left = (int16_t)(0x1b0 - s->width);
        s->x = FIX(s->left);
    }
    if (s->top + s->height > 0x1e0) {
        s->top = (int16_t)(0x1e0 - s->height);
        s->y = FIX(s->top);
    }
}

/* ---------- the mushroom field ---------- */

/* PlantShroom. */
void plant_shroom(int col, int row)
{
    Sprite *s = anim_new_sprite(&sheets[SHEET_MUSHROOM], FOURCC("shrm"), game.shrm);
    if (!s) return;
    s->x = FIX(col * 16);
    s->y = FIX(row * 16);
    s->g34 = 1;
    s->g38 = 2;
    s->g5e = 1;
    s->move = NULL;       /* ShroomMoveProc does nothing */
    s->frame_proc = NULL; /* nor ShroomFrameProc */
    s->face = (game.shroom_color + 1) * 4 + 1;
    game.shroom[col][row] = s;
    if (row > 17) game.low_shrooms++;
}

/* PluckShroom(col, row). */
void pluck_shroom(int col, int row)
{
    Sprite *s = game.shroom[col][row];
    if (s) kill(s);
    game.shroom[col][row] = NULL;
    if (row > 17) game.low_shrooms--;
}

/* CreateShroomField: 30 mushrooms in random empty cells, never the bottom row. */
static void create_shroom_field(void)
{
    memset(game.shroom, 0, sizeof game.shroom);
    game.low_shrooms = 0;
    for (int n = 0; n < 30;) {
        int col = fast_random(GRID_COLS);
        int row = fast_random(GRID_ROWS - 1);
        if (game.shroom[col][row]) continue;
        plant_shroom(col, row);
        n++;
    }
}

Sprite *shroom_at(int col, int row)
{
    if (col < 0 || row < 0 || col >= GRID_COLS || row >= GRID_ROWS) return NULL;
    return game.shroom[col][row];
}

/* ---------- the shooter ---------- */

/* ShooterMoveProc: move by half the accumulated input, at most 13 pixels a
 * frame, tilt with horizontal speed, and stop against mushrooms. */
static void shooter_move(Sprite *s)
{
    game.shooter_moved = 1;
    int mx = game.input_h >> 1;
    if (mx > 13) mx = 13;
    if (mx < -13) mx = -13;
    game.input_h = (int16_t)(game.input_h - mx);
    int my = game.input_v >> 1;
    if (my > 13) my = 13;
    if (my < -13) my = -13;
    game.input_v = (int16_t)(game.input_v - my);
    int x = FIX_INT(s->x) + mx;
    int y = FIX_INT(s->y) + my;

    game.shooter_face = (int16_t)(s->face + mx / 2);
    if (game.shooter_face < 1) game.shooter_face = (int16_t)(game.shooter_face + s->frames);
    if (game.shooter_face > s->frames) game.shooter_face = (int16_t)(game.shooter_face - s->frames);

    const IRect b = game.shooter_bounds;
    for (int pass = 0; pass < 2; pass++) {
        if (x > b.right) { game.input_h = 0; x = b.right; }
        if (x < b.left) { game.input_h = 0; x = b.left; }
        if (y > b.bottom) { game.input_v = 0; y = b.bottom; }
        if (y < b.top) { game.input_v = 0; y = b.top; }
        if (pass == 1 || game.ghost) break;
        /* Mushrooms block movement; test the cells under two points of each edge. */
        if (mx < 0) {
            int c = x >> 4;
            if (shroom_at(c, (y + 4) >> 4) || shroom_at(c, (y + 12) >> 4)) {
                x = (c + 1) * 16 - 2;
                game.input_h = 0;
            }
        }
        if (mx > 0) {
            int c = x >> 4;
            if (shroom_at(c + 1, (y + 4) >> 4) || shroom_at(c + 1, (y + 12) >> 4)) {
                x = c * 16 + 2;
                game.input_h = 0;
            }
        }
        if (my < 0) {
            int r = y >> 4;
            if (shroom_at((x + 4) >> 4, r) || shroom_at((x + 12) >> 4, r)) {
                y = (r + 1) * 16 - 2;
                game.input_v = 0;
            }
        }
        if (my > 0) {
            int r = y >> 4;
            if (shroom_at((x + 4) >> 4, r + 1) || shroom_at((x + 12) >> 4, r + 1)) {
                y = r * 16 + 2;
                game.input_v = 0;
            }
        }
    }
    s->x = FIX(x);
    s->y = FIX(y);
}

/* ShooterFrameProc. */
static void shooter_frame(Sprite *s) { s->face = game.shooter_face; }

/* ---------- shots ---------- */

/* ShotMoveProc: 16 pixels up a frame; it reaches the top, is drawn there
 * once (old_y becomes 0), and dies on the next frame. */
static void shot_move(Sprite *s)
{
    if (game.follow_shots) s->x = game.shooter->x + FIX(8);
    int y = FIX_INT(s->y) - 16;
    if (y < 0) {
        y = 0;
        if (s->old_y == 0) {
            kill(s);
            game.shots--;
        }
    }
    s->x = FIX(FIX_INT(s->x));
    s->y = FIX(y);
}

/* ShotFrameProc: cycle through the frames. */
static void shot_frame(Sprite *s)
{
    if (++s->face > s->frames) s->face = 1;
}

/* ShroomShotCheck: fire while the button is held, up to max_shots at once. */
static void shroom_shot_check(void)
{
    if (game.shots >= game.max_shots || game.frame - game.last_shot <= game.shot_delay || !game.fire) return;
    game.shots++;
    game.last_shot = game.frame;
    Sprite *s = anim_new_sprite(&sheets[SHEET_SHOT], FOURCC("shot"), game.play);
    if (!s) return;
    s->frame_proc = shot_frame;
    s->move = shot_move;
    s->x = game.shooter->x + FIX(8);
    s->y = game.shooter->y - FIX(5);
    s->top = FIX_INT(s->y);
    s->left = FIX_INT(s->x);
    game_play(game.power_shot ? SND_SHOT_POWERED : SND_SHOT, 2);
}

static int shot_hit_pede(Sprite *shot, int consume);

void spend_shot(Sprite *shot, int consume)
{
    if (!consume) return;
    kill(shot);
    game.shots--;
}

/* ShotHitCheck, mushroom part: find the mushroom under the shot's tip (or
 * its middle), splash, and damage it; the fourth hit plucks it. The parts
 * for the centipede and the extras come with those creatures. */
static void shot_hit_check(Sprite *shot, int consume)
{
    int x = shot->x;
    int y = FIX_INT(shot->y);
    int col = x >> 20;
    if (col > 26) col = 26;
    if (col < 1) col = 0;
    int row = (y + 15) >> 4;
    if (row > 29) row = 29;
    if (row < 1) row = 0;
    Sprite *m = game.shroom[col][row];
    if (!m) {
        col = (int16_t)(x >> 20);
        row = (int16_t)((y + 7) >> 4);
        m = shroom_at(col, row);
    }
    if (!m || !shot->visible) {
        if (!shot_hit_pede(shot, consume)) shot_hit_xtra(shot, consume);
        return;
    }

    create_scum_splash(x >> 16, y);
    spend_shot(shot, consume);
    game_play(SND_SHROOM_HIT, 2);
    if (m->face % 4 == 0) {
        /* Last damage state: the next hit removes it. */
        if (m->visible) {
            if (fast_random(15) == 0) {
                game_play(SND_YUMMIE_APPEAR, 3);
                create_yummie(m);
            }
            int shown = game.multiplier;
            if (m->face < 5) shown *= 5;
            create_points(m, shown);
            pluck_shroom(col, row);
            game.score += game.multiplier;
        }
        return;
    }
    int uproot_odds = 50 - game.wave;
    if (uproot_odds < 10) uproot_odds = 10;
    if (m->face % 4 == 1 && fast_random(uproot_odds) == 1 && game.wave > 11) {
        game_play(SND_UPROOT, 3);
        create_uproot(m);
        pluck_shroom(col, row);
        return;
    }
    int ricochet_odds = 70 - game.wave;
    if (ricochet_odds < 20) ricochet_odds = 20;
    if (fast_random(ricochet_odds) == 1 && game.wave > 22 && row < 19) {
        game_play(SND_RICOCHET, 3);
        create_ricochet(shot);
        return;
    }
    m->old_face = m->face;
    m->face++;
    m->g5e = 1;
    m->g60 = 1;
}

/* ---------- the centipede ---------- */

/* A segment's path data (the 0x8c-byte block at sprite +0x58). Each segment
 * records where it has been; the segment behind replays that record, one
 * entry a frame, so it follows exactly the same path 16/speed frames later. */
enum { DIR_LEFT = 1, DIR_RIGHT = 2, DIR_UP = 3, DIR_DOWN = 4 };
typedef struct {
    int16_t read, write; /* +0x00, +0x02: indexes into path */
    struct {
        int32_t x, y;    /* pixels */
        uint8_t dir, next_dir;
        int16_t target;
    } path[10];          /* +0x04 */
    Sprite *leader;      /* +0x7C the segment ahead (NULL for a head) */
    Sprite *follower;    /* +0x80 the segment behind */
    uint8_t dir;         /* +0x84 current direction */
    uint8_t next_dir;    /* +0x85 direction to take at the next turn */
    int16_t target;      /* +0x86 row (y) a vertical move stops at */
    int16_t anim;        /* +0x88 animation step */
    uint8_t poisoned;    /* +0x8A ate a poison mushroom: dive to the bottom */
} PedeData;

/* The area a segment may occupy (G_db3c: the play area less one 17-pixel frame). */
static IRect pede_bounds(void)
{
    IRect a = anim_area();
    int h = sheets[SHEET_PEDE].bottom, w = sheets[SHEET_PEDE].right;
    return (IRect){0, 0, a.right - a.left - w, a.bottom - a.top + 1 - h};
}

int clampi(int v, int lo, int hi) { return v < lo ? lo : v > hi ? hi : v; }

static void path_record(PedeData *d, int x, int y)
{
    d->path[d->write].x = x;
    d->path[d->write].y = y;
    d->path[d->write].dir = d->dir;
    d->path[d->write].next_dir = d->next_dir;
    d->path[d->write].target = d->target;
    if (++d->write > 9) d->write = 0;
}

/* Turn from a horizontal move to the queued vertical one, queueing `then`. */
static void turn(PedeData *d, int then, int y)
{
    d->dir = d->next_dir;
    d->next_dir = (uint8_t)then;
    d->target = (int16_t)(d->dir == DIR_DOWN ? y + 16 : y - 16);
}

/* A mushroom in the first color group (faces 1-4) is poisonous. */
static void check_poison(PedeData *d, const Sprite *m)
{
    if (m && m->face < 5 && m->face > 0) {
        if (!d->poisoned) game_play(SND_POISON, 3);
        d->poisoned = 1;
    }
}

/* PedeMoveProc. */
static void pede_move(Sprite *s)
{
    PedeData *d = s->user;
    IRect b = pede_bounds();
    int x = FIX_INT(s->x), y = FIX_INT(s->y);
    game.pede[clampi((x + 8) >> 4, 0, GRID_COLS - 1)][clampi((y + 8) >> 4, 0, GRID_ROWS - 1)] = NULL;

    if (s->kind == FOURCC("pbod") && d->leader) {
        /* Replay the leader's path. */
        PedeData *l = d->leader->user;
        y = clampi(l->path[l->read].y, b.top, b.bottom);
        x = clampi(l->path[l->read].x, b.left, b.right);
        d->dir = l->path[l->read].dir;
        d->next_dir = l->path[l->read].next_dir;
        d->target = l->path[l->read].target;
        if (++l->read > 9) l->read = 0;
        path_record(d, x, y);
    }
    if (s->kind == FOURCC("phed")) {
        int speed = game.pede_speed;
        if (d->poisoned) d->dir = DIR_DOWN;
        int row = clampi(y >> 4, 0, GRID_ROWS - 1);
        switch (d->dir) {
        case DIR_UP:
            y -= speed;
            if (y < game.shooter_bounds.top) {
                y = game.shooter_bounds.top;
                d->dir = d->next_dir;
                d->next_dir = DIR_DOWN;
            } else if (y < d->target) {
                y = d->target;
                d->dir = d->next_dir;
                d->next_dir = DIR_UP;
            }
            break;
        case DIR_LEFT:
        case DIR_RIGHT: {
            int left = d->dir == DIR_LEFT;
            int y0 = y;
            x += left ? -speed : speed;
            Sprite *m = game.shroom[clampi(left ? x >> 4 : (x + 16) >> 4, 0, GRID_COLS - 1)][row];
            int back = left ? DIR_RIGHT : DIR_LEFT;
            if (left ? x < b.left : x > b.right) {
                x = left ? b.left : b.right;
                turn(d, back, y0);
            } else if (!m || m->kind != FOURCC("shrm")) {
                /* Bumping a segment coming the other way: both turn. */
                Sprite *o = anim_collision_check(s, game.pede_layer);
                if (o && o != d->follower && ((PedeData *)o->user)->dir == back) {
                    PedeData *od = o->user;
                    x = left ? FIX_INT(o->x) + o->width : FIX_INT(o->x) - o->width;
                    if (left && x > b.right) x = b.right;
                    if (!left && x < 0) x = 0;
                    turn(d, back, y0);
                    turn(od, left ? DIR_LEFT : DIR_RIGHT, y0);
                }
            } else {
                check_poison(d, m);
                turn(d, back, y0);
            }
            break;
        }
        case DIR_DOWN: {
            y += speed;
            int r = y >> 4;
            check_poison(d, game.shroom[clampi(x >> 4, 0, GRID_COLS - 1)][clampi(r, 0, GRID_ROWS - 1)]);
            if (d->poisoned) {
                d->target = (int16_t)r; /* sic: a row number, not a y; unused while poisoned */
                d->next_dir = DIR_RIGHT;
            }
            if (y > b.bottom) {
                y = b.bottom;
                d->dir = d->next_dir;
                if (!d->poisoned) {
                    d->next_dir = DIR_UP;
                } else {
                    d->dir = DIR_UP;
                    d->next_dir = DIR_RIGHT;
                    d->target = (int16_t)(b.bottom - 16);
                }
                /* The first head to reach the bottom starts the side feed. */
                if (!game.side_feed && !d->poisoned) {
                    game.side_feed = 1;
                    game.side_feed_at = game.frame;
                }
                d->poisoned = 0;
            } else if (d->target < y && !d->poisoned) {
                y = d->target;
                d->dir = d->next_dir;
                d->next_dir = DIR_DOWN;
            }
            break;
        }
        }
        path_record(d, x, y);
    }
    game.pede[clampi((x + 8) >> 4, 0, GRID_COLS - 1)][clampi((y + 8) >> 4, 0, GRID_ROWS - 1)] = s;
    s->x = FIX(x);
    s->y = FIX(y);
}

/* PedeFrameProc: heads use frames 1-31, bodies 32-62; a group per direction. */
static void pede_frame(Sprite *s)
{
    PedeData *d = s->user;
    int base = 0, count = 0;
    switch (d->dir) {
    case DIR_UP:
    case DIR_DOWN: base = 29; count = 3; break;
    case DIR_LEFT: base = 15; count = 14; break;
    case DIR_RIGHT: base = 1; count = 14; break;
    }
    if (s->kind == FOURCC("pbod")) base += 31;
    int step = d->anim + 1;
    if (step > count) step = 1;
    d->anim = (int16_t)step;
    s->face = base + step - 1;
}

static Sprite *new_segment(uint32_t kind, int x, int y)
{
    Sprite *s = anim_new_sprite(&sheets[SHEET_PEDE], kind, game.pede_layer);
    PedeData *d = s ? calloc(1, sizeof *d) : NULL;
    if (!d) {
        if (s) anim_dispose_sprite(game.pede_layer, s);
        return NULL;
    }
    s->user = d;
    d->dir = DIR_RIGHT;
    d->next_dir = DIR_DOWN;
    d->anim = 1;
    s->x = FIX(x);
    s->y = FIX(y);
    s->left = (int16_t)x;
    s->top = (int16_t)y;
    s->right = (int16_t)(x + s->width);
    s->bottom = (int16_t)(y + s->height);
    s->move = pede_move;
    s->frame_proc = pede_frame;
    game.pede_count++;
    game.pede[clampi((x + 8) >> 4, 0, GRID_COLS - 1)][clampi((y + 8) >> 4, 0, GRID_ROWS - 1)] = s;
    return s;
}

/* StartLevel's centipede: a chain of 11 - n segments entering at the top,
 * plus n separate heads, n growing by one each wave (mod 11). */
static void create_centipede(void)
{
    int heads = (game.wave - 1) % 11;
    int x = (fast_random(3) + 14) * 16;
    int face = 1;
    Sprite *prev = NULL;
    for (int i = 1; i <= 11 - heads; i++) {
        Sprite *s = new_segment(i == 1 ? FOURCC("phed") : FOURCC("pbod"), x, 0);
        if (!s) break;
        PedeData *d = s->user;
        s->face = face;
        if (++face > s->frames) face = 1;
        d->leader = prev;
        d->anim = (int16_t)(fast_random(14) + 1);
        /* Prime the path so the segment behind starts one segment-length back. */
        for (int k = 0; k < 16 / game.pede_speed; k++) path_record(d, x, 0);
        if (prev) ((PedeData *)prev->user)->follower = s;
        prev = s;
    }
    for (int i = 1; i <= heads; i++) {
        int col;
        do col = fast_random(GRID_COLS);
        while (game.pede[(col * 16 + 8) >> 4][0]);
        Sprite *s = new_segment(FOURCC("phed"), col * 16, 0);
        if (!s) break;
        ((PedeData *)s->user)->dir = fast_random(2) == 0 ? DIR_LEFT : DIR_RIGHT;
    }
}

/* HandleSideFeed: once a head has reached the bottom, new heads crawl in
 * from the sides, more often each time. */
static void handle_side_feed(void)
{
    if (game.frame - game.side_feed_at < game.side_feed_delay) return;
    game.side_feed_delay -= 4;
    if (game.side_feed_delay < 31) game.side_feed_delay = 30;
    game.side_feed_at = game.frame;
    game_play(SND_SIDE_FEED, 3);
    int x = fast_random(2) == 1 ? 0 : 0x1a0;
    Sprite *s = new_segment(FOURCC("phed"), x, 0x160);
    if (s) ((PedeData *)s->user)->dir = x == 0 ? DIR_RIGHT : DIR_LEFT;
}

/* ShotHitCheck, centipede part: score, explode, leave a mushroom, and split
 * the chain: the segment behind becomes a head. */
static int shot_hit_pede(Sprite *shot, int consume)
{
    Sprite *p = anim_collision_check(shot, game.pede_layer);
    if (!p) return 0;
    int points = game.multiplier * (p->kind == FOURCC("phed") ? 100 : 10);
    game.score += points;
    create_points(p, points);
    create_explosion(p, SHEET_PEDE_SPLAT);
    game_play(SND_PEDE_HIT, 2);
    int col = clampi((FIX_INT(p->x) + 8) >> 4, 0, GRID_COLS - 1);
    int row = clampi((FIX_INT(p->y) + 8) >> 4, 0, GRID_ROWS - 1);
    if (!game.shroom[col][row]) plant_shroom(col, row);
    spend_shot(shot, consume);

    PedeData *d = p->user;
    if (d->leader) ((PedeData *)d->leader->user)->follower = NULL;
    Sprite *f = d->follower;
    if (f) {
        PedeData *fd = f->user;
        int fy = FIX_INT(f->y);
        if (fy > 0x1df) fy = 0x1d0;
        f->y = FIX(fy);
        f->kind = FOURCC("phed");
        fd->leader = NULL; /* port: the original leaves this pointing at the dead segment */
        if (d->poisoned) {
            fd->dir = DIR_DOWN;
            fd->next_dir = DIR_RIGHT;
        }
        fd->target = (int16_t)(((fy >> 4) << 4) + 16);
        if (fd->target > 0x1df) fd->target = 0x1d0;
    }
    kill(p); /* the original only hides it */
    game.pede[col][row] = NULL;
    game.pede_count--;
    return 1;
}

/* ---------- levels ---------- */

/* SetLevelBackground: tile the wave's pattern behind the sprites. */
static void set_level_background(void)
{
    Image8 bg;
    IRect area = anim_area();
    Surface dst = anim_background_surface();
    if (ppat_load((int16_t)(128 + game.background), &bg) == 0) {
        image_remap(&bg, game.palette);
        blit_tile(dst, (IRect){0, 0, area.right - area.left, area.bottom - area.top}, &bg);
        image_free(&bg);
    } else {
        blit_fill(dst, (IRect){0, 0, area.right - area.left, area.bottom - area.top}, 255);
    }
}

static void dispose_layer(Layer *l)
{
    while (l->sprites) anim_dispose_sprite(l, l->sprites);
}

/* TransmogrifyClut: red <- green <- blue <- red. */
static void rotate_channels(const Palette *in, Palette *out)
{
    *out = *in;
    for (int i = 0; i < in->count; i++)
        out->color[i] = (RGB8){in->color[i].g, in->color[i].b, in->color[i].r};
}

void game_init_layers(const Palette *pal)
{
    game.palette = pal;
    rotate_channels(pal, &game.psych_pal[0]);
    rotate_channels(&game.psych_pal[0], &game.psych_pal[1]);
    game.psych_pal[2] = *pal;
    /* HueScale(1) / MapToHue: approximated as each color's brightness in red. */
    game.red_pal = *pal;
    for (int i = 0; i < pal->count; i++) {
        RGB8 c = pal->color[i];
        game.red_pal.color[i] = (RGB8){(uint8_t)((c.r * 30 + c.g * 59 + c.b * 11) / 100), 0, 0};
    }
    game.play = anim_new_layer(FOURCC("play"));
    game.pede_layer = anim_new_layer(FOURCC("pede"));
    game.shrm = anim_new_layer(FOURCC("shrm"));
    game.xtra = anim_new_layer(FOURCC("xtra"));
    game.expl = anim_new_layer(FOURCC("expl"));
    /* InitializeAnimation: the shooter stays inside the play area, in the
     * bottom 96 pixels, its frame (17 pixels with the border) kept inside. */
    IRect area = anim_area();
    int bottom = area.bottom - area.top + 1 - sheets[SHEET_SHOOTER].bottom;
    int right = area.right - area.left - sheets[SHEET_SHOOTER].right;
    game.shooter_bounds = (IRect){0, bottom - 96, right, bottom};
}

/* StartMusic / HaltMusic: the intro, then the loop forever. */
void start_music(void)
{
    const Sound *start = game_sound(1000), *loop = game_sound(1001);
    if (!game.music || !start) return;
    sound_halt(game.music_ref, NULL);
    game.music_ref = sound_play(start, 50, 128, 128, 1.0, loop);
}

void halt_music(void)
{
    if (game.music_ref) sound_halt(game.music_ref, NULL);
    game.music_ref = 0;
}

/* StartLevel. */
void start_level(void)
{
    game.shooter_moved = 0;
    game.shots = 0;
    game.frame = 0;
    game.last_shot = -50;
    game.dying = 0;
    game.multiplier = 1;
    game.bonus = 2000;
    game.bonus_tick = game.frame + 20;
    game.shown_bonus = 0;
    game.weapons_changed = 1;
    game.tallying = 0;
    game.side_feed = 0;
    if (game.side_feed_delay < 31) game.side_feed_delay = 240;
    game.side_feed_delay -= 3;
    if (game.psychedelic || game.flash) video_set_palette(game.palette);

    game.background = 0;
    for (game.shroom_color = game.wave; game.shroom_color > 11; game.shroom_color -= 11) game.background++;
    game.shroom_color--;
    while (game.background > 10) game.background -= 11;

    /* ResetAnimation: everything but the mushrooms goes. */
    dispose_layer(game.play);
    dispose_layer(game.xtra);
    dispose_layer(game.expl);
    game.shield = NULL;
    game.gecko = game.scorpion = NULL;
    game.pede_count = 0;
    for (Sprite *s = game.shrm->sprites; s; s = s->next) {
        if (s->face > 4) s->face = (game.shroom_color + 1) * 4 + 1;
        s->g5e = 1;
        s->g60 = 1;
    }
    memset(game.pede, 0, sizeof game.pede);
    game.pede_speed = (game.wave % 2 == 0) ? 3 : 5;
    if (game.score > 40000) game.pede_speed = 5;

    set_level_background();
    dispose_layer(game.pede_layer);
    /* The scorpion comes 4 seconds into the wave, a flea no sooner than 2. */
    game.scorpion_at = game.frame + 240;
    game.next_flea_at = game.frame + 120;
    game.psychedelic = 0;
    game.psych_phase = 0;
    creatures_start_level();
    create_centipede();
    /* StartLevel also calls InitOnTheFlyFade(30, the channel-rotated clut),
     * which only prepares a fade's start palette and per-step deltas. No code
     * in the game ever steps that fade (every use of the Monitor Tool's state
     * was checked), so it has no visible effect and is not ported. */

    Sprite *s = anim_new_sprite(&sheets[SHEET_SHOOTER], FOURCC("shtr"), game.play);
    game.shooter = s;
    if (s) {
        IRect area = anim_area();
        s->x = FIX((area.right - area.left) >> 1);
        s->y = FIX(area.bottom - area.top - 16);
        s->frame_proc = shooter_frame;
        s->move = shooter_move;
        game.shooter_face = 1;
    }
    game.input_h = 0;
    game.input_v = 0;
    creatures_after_shooter();
    start_music();
    /* TODO (screens chunk): the fade-in. */
}

/* NewGame (the part before GameLoop). */
void new_game(void)
{
    game.aborted = 0;
    game.cheated = 0;
    memset(game.cheat_buf, 0, sizeof game.cheat_buf);
    game.wave = 1;
    game.running = 1;
    game.lives = 3;
    game.score = 0;
    game.shown_score = 0;
    game.next_life_at = 0;
    game.max_shots = 1;
    game.shot_delay = 0;
    game.side_feed_delay = 0;
    game.follow_shots = game.ghost = game.power_shot = game.shielded = game.keep_powers = 0;
    game.scorpion_at = 0;
    game.next_flea_at = 0;
    game.shown_lives = -1;
    game.shown_wave = 0;
    panel_draw_score(0);
    game.psychedelic = 0;
    dispose_layer(game.shrm);
    create_shroom_field();
    start_level();
}

/* UpdateScore: count the shown score up toward the real one, give extra
 * lives, drain the bonus, and redraw whatever changed on the side panel. */
static void update_score(void)
{
    if (game.weapons_changed) {
        panel_draw_weapons();
        game.weapons_changed = 0;
    }
    if (game.score != game.shown_score) {
        int diff = game.score - game.shown_score;
        game.shown_score += diff < 50 ? 1 : diff < 250 ? 5 : diff < 500 ? 10 : diff < 2500 ? 50 : 1000;
        panel_draw_score(game.shown_score);
        if (game.score - game.next_life_at >= 20000) {
            game.next_life_at = game.score / 20000 * 20000;
            if (game.lives < 8) {
                game.lives++;
                game_play(SND_EXTRA_LIFE, 3);
            }
        }
    }
    if (game.lives != game.shown_lives) {
        panel_draw_lives(game.lives);
        game.shown_lives = game.lives;
    }
    /* The wave bonus drains by 10 every 20 frames while playing. */
    if (!game.tallying && game.bonus_tick < game.frame) {
        game.bonus_tick = game.frame + 20;
        game.bonus -= 10;
        if (game.bonus < 0) game.bonus = 0;
    }
    if (game.bonus != game.shown_bonus) {
        panel_draw_bonus(game.bonus);
        game.shown_bonus = (int16_t)game.bonus;
    }
}

/* GameHouseKeeping: the wave number counts up one a frame to the real one. */
static void update_wave_display(void)
{
    if (game.wave == game.shown_wave) return;
    game.shown_wave++;
    panel_draw_wave(game.shown_wave);
}

/* HandleInput: accumulate the trackball motion and read the button. */
static void handle_input(void)
{
    int dx, dy;
    input_take_motion(&dx, &dy);
    if (game.autoplay) {
        /* Test driver: line up under the lowest segment, keep low, fire. */
        Sprite *aim = NULL;
        for (Sprite *p = game.pede_layer->sprites; p; p = p->next)
            if (p->visible && !p->dead && (!aim || p->y > aim->y)) aim = p;
        int sx = game.shooter ? FIX_INT(game.shooter->x) : 0;
        int tx = aim ? FIX_INT(aim->x) : 208;
        dx = tx > sx + 2 ? 6 : tx < sx - 2 ? -6 : 0;
        dy = 4;
    }
    if (dx > 32000) dx = 32000;
    if (dx < -32000) dx = -32000;
    if (dy > 32000) dy = 32000;
    if (dy < -32000) dy = -32000;
    game.input_h = (int16_t)(game.input_h + dx);
    game.input_v = (int16_t)(game.input_v + dy);
    game.fire = (uint8_t)(input_fire() || game.autoplay);
}

/* The loop body CountOffShrooms and TallyBonus run while they wait:
 * the game keeps animating, but nothing new happens. */
static void idle_frame(void)
{
    if (!input_poll()) {
        game.running = 0;
        game.quit = 1;
    }
    game.frame++;
    update_score();
    handle_input();
    anim_animate_frame();
    anim_composite_frame();
}

/* CountOffShrooms: play the jingle, then restore each damaged mushroom
 * for 5 points apiece. */
static void count_off_shrooms(int16_t jingle)
{
    halt_music();
    const Sound *j = game_sound(jingle);
    if (j) {
        uint32_t ref = sound_simple_play(j, 3, 128);
        while (ref && sound_is_playing(ref) && !game.quit) idle_frame();
    }
    for (Sprite *s = game.shrm->sprites; s && !game.quit; s = s->next) {
        uint32_t start = tick_count();
        int full = (game.shroom_color + 1) * 4 + 1;
        uint32_t wait = 0;
        if (s->face != full) {
            s->face = (s->face < 5 && jingle == SND_LEVEL_END) ? 1 : full;
            create_scum_splash(FIX_INT(s->x), FIX_INT(s->y));
            game_play(SND_POP, 3);
            game.score += game.multiplier * 5;
            create_points(s, game.multiplier * 5);
            s->g5e = 1;
            s->g60 = 1;
            wait = 7;
        }
        while (tick_count() - start < wait && !game.quit) idle_frame();
    }
}

/* TallyBonus: apply a collected multiplier, then pour the bonus into the score. */
static void tally_bonus(void)
{
    int stage = 1, mult = 1;
    uint32_t ref = 0;
    int32_t last = game.frame;
    while (stage != 6 && !game.quit) {
        switch (stage) {
        case 1:
            if (game.mult_collected) {
                mult = game.mult_collected;
                const Sound *m = game_sound(SND_MULT_BONUS);
                ref = m ? sound_simple_play(m, 3, 128) : 0;
                game.mult_collected = 0;
            }
            stage = 2;
            break;
        case 2:
            if (!ref || !sound_is_playing(ref)) {
                stage = 3;
                ref = 0;
                if (mult != 1) {
                    const Sound *m = game_sound(SND_MULT);
                    ref = m ? sound_simple_play(m, 3, 128) : 0;
                    game.bonus *= mult;
                }
            }
            break;
        case 3:
            if (!ref || !sound_is_playing(ref)) stage = 4;
            break;
        case 4:
            if (game.frame - last > 2) {
                game.bonus -= 90;
                if (game.bonus < 0) game.bonus = 0;
                game.score += 90; /* sic: a full 90 even when less bonus was left */
                game_play(SND_TALLY_TICK, 3);
                last = game.frame;
            }
            if (game.bonus < 1) {
                const Sound *d = game_sound(SND_TALLY_DONE);
                ref = d ? sound_simple_play(d, 3, 128) : 0;
                stage = 5;
            }
            break;
        case 5:
            if (!ref || !sound_is_playing(ref)) stage = 6;
            break;
        }
        idle_frame();
        game.frame++; /* the original adds elapsed ticks: about two a frame */
    }
}

/* GameHouseKeeping's player collision. */
static void kill_player(void)
{
    video_set_palette(&game.red_pal);
    game.flash = 1;
    game.flash_at = game.frame;
    if (game.music) halt_music();
    game_play(SND_DEATH, 3);
    game.dying = 1;
    game.died_at = game.frame;
    create_explosion(game.shooter, SHEET_BLAST);
    create_flak(game.shooter);
    anim_hide(game.shooter);
}

static void check_player_hit(void)
{
    if (game.dying) return;
    if (anim_collision_check(game.shooter, game.pede_layer) && !game.shielded) kill_player();
    if (game.dying) return;
    Sprite *o = anim_collision_check(game.shooter, game.xtra);
    if (!o) return;
    if (o->kind == FOURCC("yumy")) collect_yummie(o);
    else if (o->kind != FOURCC("psyc") && !game.shielded) kill_player();
}

/* GameHouseKeeping's restart, three seconds after a death. */
static void check_restart(void)
{
    if (!game.dying || game.frame - game.died_at <= 180) return;
    if (!game.keep_powers) {
        game.follow_shots = game.ghost = game.power_shot = game.shielded = 0;
        game.shot_delay = 0;
        game.max_shots = 1;
    } else {
        game_play(SND_POWER_UP, 3);
    }
    game.keep_powers = 0;
    game.weapons_changed = 1;
    game.dying = 0;
    count_off_shrooms(SND_DEATH_END);
    game.lives--;
    anim_show(game.shooter);
    start_level();
}

/* The wave is over when no segment is left. */
static void next_wave(void)
{
    int32_t frame = game.frame;
    game.wave++;
    game.tallying = 1;
    anim_composite_frame();
    count_off_shrooms(SND_LEVEL_END);
    tally_bonus();
    /* StartLevel restarts the frame count: carry the shield's elapsed time over. */
    if (game.shielded) game.shield_from = -(frame - game.shield_from);
    game.tallying = 0;
    Fixed x = game.shooter->x, y = game.shooter->y;
    start_level();
    game.shooter->x = x;
    game.shooter->y = y;
    if (game.shield) {
        game.shield->x = x;
        game.shield->y = y;
    }
    /* The unregistered game stopped after wave 15; with registration free
     * for everyone, the port always plays on. */
}

/* PauseGame: Caps Lock (as the original) or P (port addition) pauses;
 * the music stops, the pause sound plays, and the mouse is let go. */
static void pause_game(int by_key)
{
    if (game.music) halt_music();
    game_play(SND_PAUSE, 3);
    if (game.capture_mouse) input_capture_mouse(0);
    video_set_title("Apeiron - paused (Caps Lock or P to resume)");
    /* Keys typed while paused go to the cheat codes. Paused with Caps Lock
     * (as the original), only Caps Lock resumes and P is just a letter;
     * paused with P (a port addition), P resumes. */
    while (input_take_key() != 0) {}
    int resume = 0;
    while (!resume) {
        if (!input_poll()) {
            game.running = 0;
            game.quit = 1;
            return;
        }
        if (!by_key && !input_caps_lock()) break;
        int key;
        while ((key = input_take_key()) != 0) {
            if (by_key && key == 'p') { resume = 1; break; }
            if (key >= 'a' && key <= 'z' && (input_caps_lock() || input_shift_down())) key -= 'a' - 'A';
            if (key >= 0x20 && key < 0x7F) cheat_key((uint8_t)key);
        }
        update_score(); /* show what a code changed */
        video_present();
        wait_until_tick(tick_count() + 2);
    }
    while (input_key_down(MACKEY_P)) {
        if (!input_poll()) break;
        wait_until_tick(tick_count() + 1);
    }
    if (game.capture_mouse) input_capture_mouse(1);
    int dx, dy;
    input_take_motion(&dx, &dy); /* forget movement made while paused */
    if (game.music && !game.psychedelic) start_music();
    game.input_h = game.input_v = 0;
    /* Redraw the side panel. */
    game.shown_lives = (int16_t)(game.lives - 1);
    game.shown_score = game.score - 1;
    game.shown_wave = (int16_t)(game.wave - 1);
    game.weapons_changed = 1;
    game.title_changed = 1;
}

static void check_pause(void)
{
    int p = input_key_down(MACKEY_P);
    int by_key = p && !game.p_was_down;
    game.p_was_down = (uint8_t)p;
    if (game.autoplay) return;
    if (by_key || input_caps_lock()) pause_game(by_key);
}

/* GameLoop's psychedelic mode: cycle the rotated palettes every 6 frames
 * for 15 seconds, then back to normal. */
static void psychedelic_step(void)
{
    if (!game.psychedelic || game.frame - game.psych_step_at <= 5) return;
    game.psych_step_at = game.frame;
    if (++game.psych_phase > 2) {
        game.psych_phase = 0;
        if (game.frame - game.psych_from > 900) {
            start_music();
            game.psychedelic = 0;
            game.multiplier = 1;
            game.psych_phase = 2;
        }
    }
    video_set_palette(&game.psych_pal[game.psych_phase]);
}

/* One pass of GameLoop. */
int game_frame(void)
{
    if (!game.running) return 0;
    game.frame++; /* GameLoop counts ticks... */
    if (input_key_down(MACKEY_ESCAPE)) { /* AbortGame */
        game.running = 0;
        game.aborted = 1;
    }
    anim_composite_frame();
    psychedelic_step();

    /* GameHouseKeeping */
    game.frame++; /* ...and frames, so the counter runs at about 60 Hz */
    if (game.flash && game.frame - game.flash_at > 20) {
        video_set_palette(game.palette);
        game.flash = 0;
    }
    if (game.side_feed) handle_side_feed();
    creatures_housekeeping();
    update_wave_display();
    update_score();
    if (!game.dying) shroom_shot_check();
    creatures_descent();
    check_pause();
    check_player_hit();
    check_restart();
    if (game.lives < 0 && !game.dying) game.running = 0;

    if (game.shooter_moved && (game.shots > 0 || game.shielded)) {
        for (Sprite *s = game.play->sprites; s; s = s->next) {
            if (s->kind == FOURCC("shot") && s->visible) shot_hit_check(s, 1);
            if (s->kind == FOURCC("shel") && s->visible) {
                /* The shield destroys what it touches and is never used up. */
                shot_hit_check(s, 0);
                anim_show(s);
                s->dead = 0;
            }
        }
        game.shooter_moved = 0;
    }
    if (game.running) handle_input();
    anim_animate_frame();
    if (game.running && game.pede_count < 1) next_wave();
    return game.running;
}
