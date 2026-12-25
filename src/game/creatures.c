/* The creatures of the xtra layer and the power-ups, ported from the
 * Create* routines, their move and frame procedures, FleaDescentCheck,
 * the timers in StartLevel and GameHouseKeeping, and the xtra part of
 * ShotHitCheck.
 *
 * As in the original, hidden sprites stand still (their move procedures
 * run only while visible): a shot gecko or scorpion is hidden and waits,
 * out of play, until it is sent out again.
 */
#include "game_int.h"

#include "be.h"
#include "resfile.h"
#include "sheets.h"

#include <string.h>

static Fixed signed_speed(int base, int range, Fixed unit)
{
    Fixed v = (fast_random(range) + base) * unit;
    return fast_random(2) == 0 ? -v : v;
}

/* GenericFrameProc: loop through the frames. */
static void loop_frame(Sprite *s)
{
    if (++s->face > s->frames) s->face = 1;
}

/* ---------- flea: drops from the top planting mushrooms ---------- */

/* FleaMoveProc. g58 counts hits, g5a is the last row passed. */
static void flea_move(Sprite *s)
{
    if (s->dx != 0) {
        s->dy += 0x8000;
        if (FIX_INT(s->dy) > 16) s->dy = FIX(16);
    }
    s->y += s->dy;
    s->x += s->dx;
    int y = FIX_INT(s->y), x = FIX_INT(s->x);
    if (s->g5a != (y >> 4)) {
        s->g5a = (int16_t)(y >> 4);
        if (fast_random(4) == 0 && (y >> 4) < 29) {
            game_play(SND_FLEA_PLANT, 1);
            /* port: the original plants over an existing mushroom, orphaning it */
            if (!shroom_at(x >> 4, y >> 4) && (x >> 4) < GRID_COLS && y >= 0) plant_shroom(x >> 4, y >> 4);
            if (fast_random(10) == 0 && s->dx == 0) s->dy = FIX(8);
        }
    }
    if (y + s->height > 0x1e0) {
        if (s->dx == 0) {
            kill(s);
            game.fleas--;
            game.next_flea_at = game.frame + fast_random(360) + 120;
        } else {
            int v = FIX_INT(s->dy);
            if (v < 10 && s->dy >= 0) {
                kill(s);
                game.fleas--;
            } else if (v > 0) {
                s->y = FIX(0x1d0);
                s->dy = (v - 2) * -0x10000;
                game_play(SND_BOUNCE, 2);
            }
        }
    }
    if (y < 0) s->y = 0;
    if (s->x < 0) {
        s->x = 0;
        s->dx = -s->dx;
        game_play(SND_BOUNCE, 2);
    }
    if (x > 0x1a0) {
        s->x = FIX(0x1a0);
        s->dx = -s->dx;
        game_play(SND_BOUNCE, 2);
    }
}

/* CreateFlea: usually one; from wave 11, now and then a swarm of 3-12.
 * From wave 6 some bounce sideways instead of dropping. */
static void create_flea(void)
{
    int n = 1;
    if (fast_random(100) == 1) n = fast_random(10) + 3;
    if (game.wave < 11) n = 1;
    while (n--) {
        int bouncer = fast_random(15);
        int late = game.wave > 5;
        Sprite *s = anim_new_sprite(&sheets[SHEET_FLEA], FOURCC("flea"), game.xtra);
        if (!s) return;
        s->frame_proc = loop_frame;
        s->move = flea_move;
        s->g60 = 0;
        s->x = fast_random(27) << 20;
        s->y = 0;
        s->g58 = 0;
        s->g5a = -1;
        s->dx = 0;
        s->dy = FIX(5);
        if (fast_random(10) == 0) s->dy = FIX(8);
        if (late && bouncer == 1) {
            s->dx = signed_speed(20, 50, 0x1000);
            s->dy = 0;
        }
        s->top = FIX_INT(s->y);
        s->left = FIX_INT(s->x);
        game.fleas++;
    }
}

/* ---------- gecko: runs across turning mushrooms poisonous ---------- */

static void gecko_move(Sprite *s)
{
    s->x -= s->dx;
    int x = FIX_INT(s->x);
    Sprite *m = shroom_at((int16_t)(x + 10) >> 4, (int16_t)(FIX_INT(s->y) + 10) >> 4);
    if (m && m->face > 4) {
        m->face = 1;
        m->g5e = 1;
        m->g60 = 1;
        game_play(SND_FLEA_PLANT, 2);
    }
    if (x < 1) {
        anim_hide(s);
        s->x = 0;
    }
}

/* GeckoFrameProc. */
static void gecko_frame(Sprite *s)
{
    if (++s->face > 8) s->face = 1;
}

/* ---------- scorpion: zigzags across the bottom eating mushrooms ---------- */

static void scorpion_move(Sprite *s)
{
    if (fast_random(game.score < 5000 ? 30 : 18) == 1) {
        if (fast_random(2) == 0) s->dy = -s->dy;
        s->g58 = fast_random(4) == 0; /* pause sideways movement */
    }
    if (!s->g58) s->x += s->dx;
    s->y += s->dy;
    int x = FIX_INT(s->x), y = FIX_INT(s->y);
    if (s->x < 0) {
        anim_hide(s);
        s->x = 0;
        game.scorpion_at = game.frame + fast_random(360) + 180;
    }
    if (x + s->width > 0x1af) {
        anim_hide(s);
        /* The original parks it at the screen's right edge, less its height. */
        s->x = (640 - s->height) * 0x10000;
        game.scorpion_at = game.frame + fast_random(360) + 180;
    }
    if (y < game.scorpion_top << 4) {
        s->dy = -s->dy;
        s->y = game.scorpion_top << 20;
    }
    if (y + s->height > 0x1e0) {
        s->dy = -s->dy;
        s->y = (0x1e0 - s->height) * 0x10000;
    }
    int col = clampi((x + 12) >> 4, 0, 26), row = clampi((y + 12) >> 4, 0, 29);
    if (game.shroom[col][row] && s->visible) {
        pluck_shroom(col, row);
        game_play(fast_random(2) == 0 ? SND_MUNCH_1 : SND_MUNCH_2, 2);
    }
}

/* ScorpianFrameProc. */
static void scorpion_frame(Sprite *s)
{
    if (++s->face > 20) s->face = 1;
}

/* ---------- yummies (power-ups) ---------- */

static void yummie_move(Sprite *s)
{
    if (s->dx != 0) s->dy += 0x10000;
    s->y += s->dy;
    s->x += s->dx;
    Fixed y = s->y, x = s->x;
    if (FIX_INT(y) + s->height > 0x1df) {
        s->y = (0x1e0 - s->height) * 0x10000;
        if (s->dx == 0) {
            kill(s);
            game_play(SND_GONE, 2);
        } else {
            int v = FIX_INT(s->dy);
            if (v < 4 && s->dy >= 0) {
                kill(s);
                game_play(SND_GONE, 2);
            } else {
                s->dy = (v - 1) * -0x10000;
                game_play(SND_YUMMIE_HIT, 2);
            }
        }
    }
    if (y < 0) {
        s->y = 1;
        s->dy = s->dy < 1 ? -s->dy : s->dy;
        s->dx = 1; /* sic: a tiny sideways speed, which switches on gravity */
    }
    if (x < 0 || FIX_INT(x) > 0x1a0) {
        kill(s);
        game_play(SND_GONE, 2);
    }
}

/* CreateYummie: usually one falling power-up; now and then a shower of 3-15. */
void create_yummie(const Sprite *at)
{
    int scatter = fast_random(7) == 1;
    int n = 1;
    if (fast_random(20) == 1) {
        n = fast_random(13) + 3;
        scatter = 1;
    }
    while (n--) {
        Sprite *s = anim_new_sprite(&sheets[SHEET_YUMMIE], FOURCC("yumy"), game.xtra);
        if (!s) return;
        s->x = at->x;
        s->y = at->y;
        s->frame_proc = loop_frame;
        s->move = yummie_move;
        s->face = fast_random(s->frames) + 1;
        s->g60 = 0;
        s->g5e = 1;
        if (scatter) {
            s->dx = signed_speed(0, 70, 0x1000);
            s->dy = (fast_random(20) + 10) * -0x8000;
        } else {
            s->dy = FIX(4);
            s->dx = 0;
        }
        s->top = at->top;
        s->left = at->left;
        s->bottom = at->bottom;
        s->right = at->right;
    }
}

/* ---------- the shield (MakeInvincible) ---------- */

static void shield_move(Sprite *s)
{
    s->x = game.shooter->x;
    s->y = game.shooter->y;
}

/* ShieldFrameProc: lasts 1800 frames, warning for the last 180. */
static void shield_frame(Sprite *s)
{
    if (++s->face > s->frames) s->face = 1;
    if (game.frame - game.shield_from > 0x654 && !game.tallying) {
        const Sound *w = game_sound(SND_SHIELD_ENDING);
        if (w && !sound_is_playing(game.shield_warning)) game.shield_warning = sound_simple_play(w, 3, 128);
    }
    if (game.frame - game.shield_from > 0x708 && !game.tallying) {
        game.shielded = 0;
        game.weapons_changed = 1;
        kill(s);
        game.shield = NULL;
        game_play(SND_GONE, 2);
    }
}

static void create_shield(void)
{
    Sprite *s = anim_new_sprite(&sheets[SHEET_SHIELD], FOURCC("shel"), game.play);
    game.shield = s;
    if (!s) return;
    s->frame_proc = shield_frame;
    s->move = shield_move;
    s->x = game.shooter->x;
    s->y = game.shooter->y - FIX(5);
    s->top = FIX_INT(s->y);
    s->left = FIX_INT(s->x);
}

/* MakeInvincible. */
static void make_invincible(void)
{
    game.shield_from = game.frame;
    if (!game.shielded) {
        game.shielded = 1;
        create_shield();
    }
}

/* WasteShrooms: blow up every mushroom below row 18. */
static void waste_shrooms(void)
{
    Sprite *next;
    for (Sprite *s = game.shrm->sprites; s; s = next) {
        next = s->next;
        int row = s->y >> 20;
        if (row > 18 && !s->dead) {
            create_explosion(s, SHEET_BLAST);
            pluck_shroom(s->x >> 20, row);
            game_play(SND_FODDER, 3);
        }
    }
}

/* GameHouseKeeping, touching a yummie: one of seven effects at random. */
void collect_yummie(Sprite *y)
{
    kill(y);
    int r = fast_random(7);
    if (r != 2) game_play(SND_POWER_UP, 3);
    switch (r) {
    case 0: game.follow_shots = 1; break; /* shots steer with the shooter */
    case 1: game.ghost = 1; break;        /* move through mushrooms */
    case 2:                               /* extra life */
        if (game.lives < 8) {
            game.lives++;
            game_play(SND_EXTRA_LIFE, 3);
        } else {
            game_play(SND_GONE, 3);
        }
        break;
    case 3: /* rapid fire: up to 10 shots, one every 9 frames */
        game.power_shot = 1;
        game.shot_delay = 9;
        game.max_shots = 10;
        break;
    case 4: make_invincible(); break;
    case 5: waste_shrooms(); break;
    case 6: game.keep_powers = 1; break;  /* power-ups survive the next death */
    }
    game.weapons_changed = 1;
}

/* ---------- the timed extras ---------- */

/* MultMoveProc / PsychMoveProc: 300 frames, then gone (even if collected). */
static void timed_move(Sprite *s)
{
    if (++s->g34 == 300) {
        game_play(SND_GONE, 3);
        kill(s);
    }
}

/* PsychFrameProc: step through the mushroom colors. */
static void psych_frame(Sprite *s)
{
    s->face += 4;
    if (s->face > s->frames) s->face = 5;
}

static void random_empty_cell(int *col, int *row)
{
    do {
        *col = fast_random(27);
        *row = fast_random(20);
    } while (game.shroom[*col][*row]);
}

/* CreatePsychadelic: a color-cycling mushroom; shoot it for psychedelic mode. */
static void create_psychadelic(void)
{
    Sprite *s = anim_new_sprite(&sheets[SHEET_MUSHROOM], FOURCC("psyc"), game.xtra);
    if (!s) return;
    int col, row;
    random_empty_cell(&col, &row);
    s->left = (int16_t)(col << 4);
    s->top = (int16_t)(row << 4);
    s->right = (int16_t)(s->left + 16);
    s->bottom = (int16_t)(s->top + 16);
    s->x = col << 20;
    s->y = row << 20;
    s->frame_proc = psych_frame;
    s->move = timed_move;
    s->face = 5;
    s->g60 = 0;
    s->g34 = 0;
    s->g5e = 1;
}

/* CreateMultiplier: x2 to x5 for this wave's bonus. */
static void create_multiplier(void)
{
    Sprite *s = anim_new_sprite(&sheets[SHEET_MULTIPLIER], FOURCC("mult"), game.xtra);
    if (!s) return;
    int col, row;
    random_empty_cell(&col, &row);
    s->left = (int16_t)(col << 4);
    s->top = (int16_t)(row << 4);
    s->right = (int16_t)(s->left + 14);
    s->bottom = (int16_t)(s->top + 14);
    s->x = col << 20;
    s->y = row << 20;
    s->frame_proc = NULL; /* MultFrameProc does nothing */
    s->move = timed_move;
    s->face = fast_random(4) + 1;
    s->g60 = 0;
    s->g34 = 0;
    s->g5e = 1;
}

/* FodderMoveProc: crawls across eating mushrooms, wandering up and down. */
static void fodder_move(Sprite *s)
{
    s->x += s->dx;
    s->y += s->dy;
    int x = FIX_INT(s->x), y = FIX_INT(s->y);
    int col = (int16_t)(x + 10) >> 4, row = (int16_t)(y + 10) >> 4;
    if (col < 26 && col >= 0 && row >= 0 && row < GRID_ROWS && game.shroom[col][row]) {
        create_explosion(game.shroom[col][row], SHEET_BLAST);
        pluck_shroom(col, row);
        game_play(SND_FODDER, 2);
    }
    if (fast_random(10) == 1) {
        static const Fixed DY[3] = {-0x30000, 0, 0x30000};
        s->dy = DY[fast_random(3)];
    }
    if (x + s->width > 0x1b0 || s->x < 0) {
        game_play(SND_GONE, 3);
        kill(s);
    }
    if (s->y < 0) {
        s->y = 0;
        s->dy = 0;
    }
    if (y + s->height > 0x1e0) {
        s->y = 0x1e0 - s->height; /* sic: not shifted to 16.16, so it jumps to the top */
        s->dy = 0;
    }
}

/* CreateFodder: one crawler, or rarely a herd of 2-9. */
static void create_fodder(void)
{
    int n = 1;
    if (fast_random(50) == 1) n = fast_random(8) + 2;
    while (n--) {
        Sprite *s = anim_new_sprite(&sheets[SHEET_FODDER], FOURCC("fodr"), game.xtra);
        if (!s) return;
        int x = 0;
        int row = fast_random(23);
        s->dx = (fast_random(4) + 2) * 0x10000;
        if (fast_random(2) == 1) {
            x = 0x1b0 - s->width;
            s->dx = -s->dx;
        }
        s->x = FIX(x);
        s->left = (int16_t)x;
        s->top = (int16_t)(row << 4);
        s->right = (int16_t)(s->left + 20);
        s->bottom = (int16_t)(s->top + 20);
        s->y = row << 20;
        s->frame_proc = loop_frame;
        s->move = fodder_move;
        s->face = 1;
        s->g60 = 0;
        s->g5e = 1;
    }
}

/* ---------- uprooted mushrooms, ricochets, flak ---------- */

/* RootMoveProc: hops around under gravity until it falls off the bottom. */
static void root_move(Sprite *s)
{
    s->dy += 0x10000;
    s->y += s->dy;
    s->x += s->dx;
    if (FIX_INT(s->y) > 0x1d0) {
        s->y = 0;
        kill(s);
    }
    if (s->y < 0) s->y = 0;
    if (s->x < 0) {
        s->x = 0;
        s->dx = -s->dx;
    }
    if (FIX_INT(s->x) > 0x1a0) {
        s->x = FIX(0x1a0);
        s->dx = -s->dx;
    }
}

void create_uproot(const Sprite *m)
{
    Sprite *s = anim_new_sprite(&sheets[SHEET_MUSHROOM], FOURCC("root"), game.xtra);
    if (!s) return;
    s->x = m->x;
    s->y = m->y;
    s->left = FIX_INT(s->x);
    s->top = FIX_INT(s->y);
    s->frame_proc = NULL;
    s->move = root_move;
    s->face = m->face;
    s->g60 = 0;
    s->g5a = 0;
    s->dx = signed_speed(10, 30, 0x1000);
    s->dy = (fast_random(20) + 10) * -0x8000;
    s->g5e = 1;
}

/* RicochetMoveProc: a shot bounced back down at the player. */
static void ricochet_move(Sprite *s)
{
    s->y += s->dy;
    if (FIX_INT(s->y) + s->height > 0x1df) {
        anim_hide(s);
        s->y = 0;
    }
}

void create_ricochet(const Sprite *shot)
{
    Sprite *s = anim_new_sprite(&sheets[SHEET_RICOCHET], FOURCC("shot"), game.xtra);
    if (!s) return;
    s->x = shot->x;
    s->y = shot->y;
    s->frame_proc = NULL;
    s->move = ricochet_move;
    s->face = 1;
    s->g60 = 0;
    s->g5e = 1;
    s->dy = fast_random(6) * 0x10000 + 0x80000;
    s->top = shot->top;
    s->left = shot->left;
    s->bottom = shot->bottom;
    s->right = shot->right;
}

/* FlakMoveProc / FlakFrameProc: debris flung out when the player dies. */
static void flak_move(Sprite *s)
{
    s->dy += 0x2000;
    s->x += s->dx;
    s->y += s->dy;
    if (s->x < 0 || s->y < 0 || FIX_INT(s->x) > 0x1a8 || FIX_INT(s->y) > 0x1d8) kill(s);
}

static void flak_frame(Sprite *s)
{
    if (++s->face - s->g34 > 6) s->face = s->g34;
}

void create_flak(const Sprite *at)
{
    for (int n = fast_random(20) + 10; n; n--) {
        Sprite *s = anim_new_sprite(&sheets[SHEET_FLAK], FOURCC("flak"), game.expl);
        if (!s) return;
        s->x = at->x;
        s->y = at->y;
        s->left = FIX_INT(s->x);
        s->top = FIX_INT(s->y);
        s->frame_proc = flak_frame;
        s->move = flak_move;
        s->g60 = 0;
        s->face = fast_random(16) * 6 + 1;
        s->g34 = s->face; /* the original keeps the first frame at +0x58 */
        s->dx = random_speed();
        s->dy = random_speed();
        s->g5e = 1;
    }
}

/* ---------- level start and housekeeping ---------- */

/* Random tick (frame) for an event: 1 in `odds`, within base + n seconds. */
static int32_t maybe_at(int odds, int seconds)
{
    if (fast_random(odds) != 1) return 0;
    return game.frame + fast_random(seconds) * 60 + 120;
}

void creatures_start_level(void)
{
    game.fleas = 0;
    game.psych_at = maybe_at(10, 30);
    game.mult_at = maybe_at(3, 30);
    game.fodder_at = maybe_at(3, 30);
    game.gecko_at = maybe_at(4, 20);
    if (game.shroom_color < 3) game.gecko_at = 0;
    if (game.test_extras) {
        /* Port testing aid: everything timed arrives within a few seconds. */
        game.psych_at = game.frame + 100;
        game.mult_at = game.frame + 140;
        game.fodder_at = game.frame + 60;
        game.gecko_at = game.frame + 80;
        game.scorpion_at = game.frame + 120;
    }

    /* The gecko and scorpion exist all wave, hidden until their time. */
    Sprite *g = anim_new_sprite(&sheets[SHEET_GECKO], FOURCC("geck"), game.xtra);
    game.gecko = g;
    if (g) {
        g->frame_proc = gecko_frame;
        g->move = gecko_move;
        g->visible = 0;
        g->g60 = 0;
    }
    Sprite *s = anim_new_sprite(&sheets[SHEET_SCORPION], FOURCC("scor"), game.xtra);
    game.scorpion = s;
    if (s) {
        s->frame_proc = scorpion_frame;
        s->move = scorpion_move;
        s->visible = 0;
        s->g60 = 0;
        s->g34 = 2;
    }
}

/* Part of StartLevel that runs after the shooter exists. */
void creatures_after_shooter(void)
{
    if (game.shielded) create_shield();
}

/* FleaDescentCheck: release the scorpion, the gecko and fleas when due. */
static void flea_descent_check(void)
{
    Sprite *sc = game.scorpion, *ge = game.gecko;
    if (sc && game.scorpion_at - 30 < game.frame && !sc->visible) {
        const Sound *w = game_sound(SND_SCORPION_COMING);
        if (w && !sound_is_playing(game.scorpion_warning)) game.scorpion_warning = sound_simple_play(w, 3, 128);
    }
    if (sc && game.scorpion_at < game.frame && !sc->visible) {
        int row = fast_random(28 - game.scorpion_top);
        int from_left = game.wave % 2 == 0 ? fast_random(4) == 0 : fast_random(4) != 0;
        Fixed v = game.score < 5000 ? FIX(3) : FIX(4);
        sc->x = from_left ? 0 : 0x1980000;
        sc->dx = from_left ? v : -v;
        sc->dy = v;
        sc->y = (game.scorpion_top + row) << 20;
        sc->g58 = 0;
        anim_show(sc);
    }
    if (ge && !ge->visible && !ge->g60 && game.gecko_at < game.frame && game.gecko_at != 0) {
        game_play(SND_GECKO_COMING, 3);
        game.gecko_at = 0;
        ge->x = FIX(0x186);
        ge->y = fast_random(17) << 20;
        ge->dx = game.score > 20000 ? FIX(5) : FIX(3);
        if (fast_random(4) == 1) ge->dx = FIX(3);
        anim_show(ge);
    }
    if (game.low_shrooms < game.flea_threshold && game.next_flea_at < game.frame && game.fleas == 0 &&
        game.shroom_color != 0) {
        game.flea_points = 200;
        game_play(SND_FLEA_COMING, 3);
        create_flea();
    }
}

void creatures_housekeeping(void)
{
    if (game.psych_at && game.psych_at < game.frame) {
        game.psych_at = 0;
        game_play(SND_PSYCH_APPEARS, 3);
        create_psychadelic();
    }
    if (game.mult_at && game.mult_at < game.frame) {
        game.mult_at = 0;
        game_play(SND_MULT_BONUS, 3);
        create_multiplier();
    }
    if (game.fodder_at && game.fodder_at < game.frame) {
        game.fodder_at = 0;
        game_play(SND_FODDER_APPEARS, 3);
        create_fodder();
    }
    /* The scorpion's highest row and the flea threshold rise with the score. */
    int32_t sc = game.score;
    game.scorpion_top = sc < 80000 ? 18 : sc < 100000 ? 19 : sc < 120000 ? 20 : sc < 140000 ? 21
                      : sc < 160000 ? 22 : sc < 180000 ? 23 : 18;
    if (sc < 20000) game.flea_threshold = 5;
    else if (sc < 120000) game.flea_threshold = 9;
    else if (sc < 140000) game.flea_threshold = 15;
    else game.flea_threshold = (int16_t)((sc - 140000) / 30000 + 16);
}

/* Called by game.c's housekeeping after update_score and firing. */
void creatures_descent(void) { flea_descent_check(); }

/* ---------- ShotHitCheck, the xtra layer ---------- */

int shot_hit_xtra(Sprite *shot, int consume)
{
    Sprite *o = anim_collision_check(shot, game.xtra);
    if (!o) return 0;
    uint32_t k = o->kind;
    if (k == FOURCC("flea")) {
        spend_shot(shot, consume);
        if (o->g58 < 1) {
            /* The first hit only speeds it up. */
            o->g58++;
            game_play(SND_FLEA_HIT, 2);
            if (o->dx == 0) o->dy = FIX(8);
        } else {
            game_play(SND_FLEA_KILL, 3);
            game_play(SND_PEDE_HIT, 2);
            game.score += game.flea_points * game.multiplier;
            create_explosion(o, SHEET_FLEA_SPLAT);
            create_points(o, game.flea_points * game.multiplier);
            kill(o);
            game.fleas--;
            game.flea_points <<= 1; /* each flea in a swarm is worth double */
            game.next_flea_at = game.frame + 10;
        }
    }
    if (k == FOURCC("mult")) {
        game_play(SND_MULT, 3);
        game.mult_collected = (int16_t)(o->face + 1);
        game.weapons_changed = 1;
        spend_shot(shot, consume);
        anim_hide(o);
    }
    if (k == FOURCC("geck")) {
        game_play(SND_GECKO_KILL, 3);
        spend_shot(shot, consume);
        game.score += game.multiplier * 1000;
        create_explosion(o, SHEET_GECKO_BLAST);
        create_points(o, game.multiplier * 1000);
        anim_hide(o);
    }
    if (k == FOURCC("psyc")) {
        spend_shot(shot, consume);
        game.psych_from = game.frame;
        game.psych_step_at = game.frame;
        game.psychedelic = 1;
        if (game.music) halt_music();
        game.multiplier = 10;
        anim_hide(o);
        game_play(SND_PSYCH, 3);
    }
    if (k == FOURCC("yumy")) {
        /* Shooting a yummie knocks it back up. */
        game_play(SND_YUMMIE_HIT, 3);
        o->dy = -0xa0000;
        o->dx = signed_speed(10, 40, 0x1000);
        spend_shot(shot, consume);
    }
    if (k == FOURCC("fodr")) {
        int v = (fast_random(6) + 1) * 500;
        create_bonus_points(o, v);
        create_explosion(o, SHEET_BLAST);
        game_play(SND_FODDER, 3);
        game_play(SND_TALLY_DONE, 3);
        game.bonus += v; /* fodder pays into the wave bonus, not the score */
        kill(o);
        spend_shot(shot, consume);
    }
    if (k == FOURCC("root")) {
        if (++o->g5a < 3) {
            game_play(SND_POP, 3);
            o->dy = -0x50000;
            o->dx = signed_speed(10, 30, 0x1000);
        } else {
            game_play(SND_ROOT_KILL, 3);
            int v = game.multiplier * (o->face < 5 ? 9000 : 3000);
            game.score += v;
            create_points(o, v);
            kill(o);
        }
        spend_shot(shot, consume);
    }
    if (k == FOURCC("scor")) {
        game_play(SND_SCORPION_KILL, 3);
        game_play(SND_PEDE_HIT, 2);
        create_explosion(o, SHEET_SCORPION_BLAST);
        spend_shot(shot, consume);
        /* Worth more the closer it was: 1500 less 10 a pixel, at least 300. */
        int d = game.shooter->top - o->top;
        if (d < 0) d = -d;
        int v = (1500 - 10 * d) / 100 * 100;
        if (v < 300) v = 300;
        game.score += v * game.multiplier;
        game.scorpion_at = game.frame + fast_random(360) + 360;
        create_points(o, v * game.multiplier);
        anim_hide(o);
        o->x = o->y = 0;
    }
    return 1;
}

/* ---------- cheat codes (DoKey while paused) ---------- */

/* Each key typed while paused goes through ROT13 into a ten-key buffer,
 * newest first. A code matches when the buffer, read backwards, spells one
 * of the ROT13'd strings in STR# 132 (HECTOR, SQUISH, NALA, ...). Codes are
 * upper case, which the Caps Lock pause makes natural. Using one marks the
 * game as cheated, which keeps it out of the hall of fame. */
void cheat_key(uint8_t c)
{
    if (c >= 'A' && c <= 'Z') c = (uint8_t)(c - 13 < 'A' ? c + 13 : c - 13);
    else if (c >= 'a' && c <= 'z') c = (uint8_t)(c - 13 < 'a' ? c + 13 : c - 13);
    memmove(game.cheat_buf + 1, game.cheat_buf, sizeof game.cheat_buf - 1);
    game.cheat_buf[0] = c;
    ResData r;
    if (res_get(FOURCC("STR#"), 132, &r) != 0 || r.size < 2) return;
    int n = be16(r.data);
    uint32_t p = 2;
    for (int code = 0; code < n && code < 11 && p < r.size; code++) {
        int len = r.data[p];
        const uint8_t *str = r.data + p; /* Pascal string: str[1..len] */
        p += 1u + len;
        if (p > r.size || len > (int)sizeof game.cheat_buf) break;
        int k = 0;
        while (k < len && game.cheat_buf[k] == str[len - k]) k++;
        if (k < len) continue;
        game.cheated = 1;
        game_play(SND_TALLY_DONE, 2);
        switch (code) {
        case 0: game.lives = (int16_t)(game.lives + 5); break;  /* HECTOR */
        case 1:                                                 /* SQUISH: rapid fire */
            game.power_shot = 1;
            game.shot_delay = 9;
            game.max_shots = 10;
            game.weapons_changed = 1;
            break;
        case 2: game.weapons_changed = 1; make_invincible(); break; /* NALA: the shield */
        case 3: game.wave = (int16_t)(game.wave + 11); game.pede_count = 0; break; /* MORRISON */
        case 4: game.weapons_changed = 1; game.follow_shots = 1; break; /* NICE BOX */
        case 5: game.weapons_changed = 1; game.ghost = 1; break;  /* DJARUM */
        case 6: game.bonus += 5000; break;                       /* USMC */
        case 7: waste_shrooms(); break;                          /* NUKE EM */
        case 8: game.score += 50000; break;                      /* PERNTS */
        case 9: game.cheated = 0; break;                         /* SCUMDOG: forgiven */
        case 10: game.keep_powers = 1; break;                    /* SNAPPLE */
        }
    }
}
