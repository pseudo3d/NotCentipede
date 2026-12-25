/* The side panel: score, bonus, lives, wave and the power-up icons.
 * Ported from CompileNumbers, DrawNum, DrawNumDisplay, DrawLives,
 * UpdateWeapons, DrawWeapon and DrawMult. Everything is drawn straight to
 * the screen, outside the play area, as the original does.
 */
#include "panel.h"

#include "game.h"
#include "sheets.h"
#include "video.h"

/* Positions (h, v) from CompileNumbers. Numbers are right-aligned: the last
 * digit's left edge is at h, and each earlier digit is one cell further left. */
enum {
    SCORE_H = 0x255, SCORE_V = 0x85,
    BONUS_H = 0x255, BONUS_V = 0xe9,
    LIVES_H = 0x255, LIVES_V = 0x154,
    WAVE_H = 0x21c, WAVE_V = 0x1b0,
    WEAPONS_H = 0x1ec, WEAPONS_V = 0x17e,
};

/* G_dbac: the digits 0-9 and a blank (index 10) cut from PICT 1100, 24x32 each. */
static SpriteSheet digits;
static int ready;

/* The single pictures, in LoadApeironSprites order (G_dbd8..dbf0). */
enum { ICON_LIFE, ICON_BLANK, ICON_FOLLOW, ICON_GHOST, ICON_RAPID, ICON_SHIELD, ICON_KEEP };

int panel_load(const Palette *pal)
{
    ready = sheet_load(&digits, 1100, 11, (IRect){1, 1, 25, 33}, 25, pal) == 0;
    return ready ? 0 : -1;
}

void panel_free(void)
{
    if (ready) sheet_free(&digits);
    ready = 0;
}

static void draw_frame(const SpriteSheet *sh, int face, int h, int v)
{
    IRect r = face ? anim_face_rect(sh, face) : (IRect){sh->left, sh->top, sh->right, sh->bottom};
    blit_copy(surface_of_screen(), h, v, &sh->image, r, 0); /* srcCopy: opaque */
}

/* DrawNum. */
static void draw_num(int d, int h, int v)
{
    if (ready && d >= 0 && d < 11) draw_frame(&digits, d + 1, h, v);
}

/* DrawNumDisplay: right to left from h; `blank` adds a blank cell on the
 * left, which wipes a digit left over from a longer number. */
static void draw_num_display(int n, int h, int v, int blank)
{
    int w = digits.right - digits.left;
    if (n == 0) {
        draw_num(0, h, v);
        h -= w;
    } else {
        while (n > 0) {
            draw_num(n % 10, h, v);
            h -= w;
            n /= 10;
        }
    }
    if (blank) draw_num(10, h, v);
}

void panel_draw_score(int32_t score)
{
    while (score > 9999999) score -= 9999999;
    draw_num_display(score, SCORE_H, SCORE_V, 0);
}

void panel_draw_bonus(int32_t bonus) { draw_num_display(bonus, BONUS_H, BONUS_V, 1); }

void panel_draw_wave(int wave)
{
    while (wave > 99) wave -= 99;
    draw_num_display(wave, WAVE_H, WAVE_V, wave < 10);
}

/* DrawLives: eight slots, right to left, filled up to the number of lives. */
void panel_draw_lives(int lives)
{
    int h = LIVES_H;
    for (int i = 0; i < 8; i++, h -= 20)
        draw_frame(&singles[i < lives ? ICON_LIFE : ICON_BLANK], 0, h, LIVES_V);
}

/* UpdateWeapons: the collected multiplier, then one icon per power-up. */
void panel_draw_weapons(void)
{
    int h = WEAPONS_H, v = WEAPONS_V;
    if (game.mult_collected) draw_frame(&sheets[SHEET_MULTIPLIER], game.mult_collected - 1, h, v);
    else draw_frame(&singles[ICON_BLANK], 0, h, v);
    const uint8_t on[5] = {game.follow_shots, game.ghost, game.power_shot, game.shielded, game.keep_powers};
    for (int i = 0; i < 5; i++)
        draw_frame(&singles[on[i] ? ICON_FOLLOW + i : ICON_BLANK], 0, h + 15 * (i + 1), v);
}
