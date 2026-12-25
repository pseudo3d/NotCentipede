#include "screens.h"
#include "anim.h"
#include "be.h"
#include "blit.h"
#include "cicn.h"
#include "game.h"
#include "input.h"
#include "palette.h"
#include "pict.h"
#include "prefs.h"
#include "resfile.h"
#include "settings.h"
#include "sheets.h"
#include "sound.h"
#include "text.h"
#include "timing.h"
#include "video.h"

#include <SDL3/SDL.h>
#include <stdio.h>
#include <string.h>


/* Sounds these screens play (snd IDs). */
enum {
    SND_FUNKY_FADE = 128,   /* FunkyFade */
    SND_INTRO_LOGO = 143,   /* the Apeiron logo; also ScoreContest */
    SND_AMBROSIA = 144,     /* the Ambrosia logo; a high score stored */
    SND_CLEAR_ASK = 145,    /* the clear-scores dialog opens */
    SND_GAME_OVER = 150,
    SND_NOTHING = 138,      /* a title click on nothing (G_dc0c) */
    SND_KEY = 130,          /* a title-screen key shortcut (G_dc04) */
    SND_SETTING = 134,      /* a volume or music setting changed (G_dc1c) */
    SND_CLEARED = 132,      /* the scores were cleared (G_dc14) */
    SND_HIGH_SCORE = 136,   /* the score made the hall of fame (G_dc20) */
    SND_NO_HIGH_SCORE = 148,/* (G_dc38) */
    SND_HELP = 163,         /* Instructions opens (G_dc70) */
    SND_HELP_PAGE = 165,    /* the next help page (G_dc78) */
    SND_ABOUT = 135         /* the About box opens (G_dc18) */
};

/* STR# 133, the title screen's strings (1-based). */
enum {
    STR_COPYRIGHT = 1, STR_LICENSED = 2, STR_COPIES = 3, STR_NAME = 6, STR_SCORE = 7,
    STR_BUTTON0 = 8, STR_WAVE = 14, STR_SELECTOR0 = 15, STR_VOLUME0 = 23, STR_MUSIC0 = 29
};

static int quit;
static int highlight = -1; /* G_dd0c: the hall-of-fame slot just entered */
static Palette title_pal;  /* clut 129 */
static ColorIcon button_up, button_down, left_up, left_down; /* cicn 1000-1003 */
static Image8 title_logo, title_art; /* PICT 400, 402 */
static int have_logo, have_art;

static Surface screen(void) { return surface_of_screen(); }

/* Port testing aid: save the screen after this many presents, then quit. */
static int snap_presents = -1;
static const char *snap_file;

void screens_snapshot_after(int presents, const char *path)
{
    snap_presents = presents;
    snap_file = path;
}

static void snap_check(void)
{
    if (snap_presents > 0 && --snap_presents == 0) {
        int rc = video_save_ppm(snap_file);
        printf("screen snapshot -> %s (%s)\n", snap_file, rc == 0 ? "ok" : "failed");
        quit = 1;
    }
}

static void present(void)
{
    video_present();
    snap_check();
}

int screens_quit(void) { return quit || game.quit; }

/* ---------- small helpers ---------- */

static void pump(void)
{
    if (!input_poll()) quit = 1;
    present();
    wait_until_tick(tick_count() + 1);
}

static uint32_t play(int16_t id, int priority)
{
    const Sound *s = game_sound(id);
    return s ? sound_simple_play(s, priority, 128) : 0;
}

/* Waits (pumping events) until a sound ends, at most max_ticks. */
static void wait_sound(uint32_t ref, int max_ticks)
{
    uint32_t start = tick_count();
    while (ref && sound_is_playing(ref) && !quit && (int)(tick_count() - start) < max_ticks) pump();
}

/* A click, Space or Return since the last call: Button() in the original. */
static int skip_pressed(void)
{
    int x, y, k, hit = input_take_click(&x, &y);
    while ((k = input_take_key()) != 0)
        if (k == SDLK_SPACE || k == SDLK_RETURN || k == SDLK_ESCAPE || k == SDLK_KP_ENTER) hit = 1;
    return hit;
}

/* Waits ticks, returning 1 early if the player skips. */
static int delay_skippable(int ticks)
{
    uint32_t start = tick_count();
    while ((int)(tick_count() - start) < ticks && !quit) {
        if (skip_pressed()) return 1;
        pump();
    }
    return quit;
}

static uint8_t color_of(const Palette *pal, int r, int g, int b)
{
    return palette_nearest(pal, (RGB8){(uint8_t)r, (uint8_t)g, (uint8_t)b});
}

static uint8_t current_color(int r, int g, int b)
{
    Palette p;
    video_get_palette(&p);
    return color_of(&p, r, g, b);
}

/* GetIndString into a Pascal string buffer. */
static int ind_string(int16_t id, int index, uint8_t *out)
{
    out[0] = 0;
    ResData r;
    if (res_get(FOURCC("STR#"), id, &r) != 0 || r.size < 2) return -1;
    int n = be16(r.data);
    uint32_t p = 2;
    for (int i = 1; i <= n && p < r.size; i++) {
        int len = r.data[p];
        if (p + 1 + len > r.size) return -1;
        if (i == index) {
            memcpy(out, r.data + p, 1u + len);
            return 0;
        }
        p += 1u + len;
    }
    return -1;
}

static void draw_pstr(const uint8_t *p) { text_draw(screen(), p + 1, p[0]); }
static int pstr_width(const uint8_t *p) { return text_width(p + 1, p[0]); }

static void draw_str(int16_t id, int index)
{
    uint8_t s[256];
    ind_string(id, index, s);
    draw_pstr(s);
}

static void hline(int x0, int x1, int y, uint8_t c) { blit_fill(screen(), (IRect){x0, y, x1, y + 1}, c); }
static void vline(int x, int y0, int y1, uint8_t c) { blit_fill(screen(), (IRect){x, y0, x + 1, y1}, c); }

/* ---------- palettes and fades ---------- */

static void set_palette(const Palette *p) { video_set_palette(p); }

/* FadeToClut / FadeToColor: blends the shown palette to the target over
 * ticks ticks. */
static void fade_to(const Palette *target, int ticks)
{
    Palette from, now;
    video_get_palette(&from);
    now = *target;
    uint32_t start = tick_count();
    for (int t = 1; t <= ticks && !quit; t++) {
        for (int i = 0; i < 256; i++) {
            now.color[i].r = (uint8_t)(from.color[i].r + (target->color[i].r - from.color[i].r) * t / ticks);
            now.color[i].g = (uint8_t)(from.color[i].g + (target->color[i].g - from.color[i].g) * t / ticks);
            now.color[i].b = (uint8_t)(from.color[i].b + (target->color[i].b - from.color[i].b) * t / ticks);
        }
        video_set_palette(&now);
        if (!input_poll()) quit = 1;
        present();
        wait_until_tick(start + (uint32_t)t);
    }
    video_set_palette(target);
}

static void solid(Palette *p, int r, int g, int b)
{
    p->count = 256;
    for (int i = 0; i < 256; i++) p->color[i] = (RGB8){(uint8_t)r, (uint8_t)g, (uint8_t)b};
}

static void fade_to_color(int ticks, int r, int g, int b)
{
    Palette p;
    solid(&p, r, g, b);
    fade_to(&p, ticks);
}

static void set_black(void)
{
    Palette p;
    solid(&p, 0, 0, 0);
    set_palette(&p);
}

/* FunkyFade: a whoosh, a flash to white and down to black. (The original's
 * HueScale tint before the flash is left out.) */
static void funky_fade(void)
{
    uint32_t ref = play(SND_FUNKY_FADE, 3);
    uint32_t start = tick_count();
    while ((int)(tick_count() - start) < 5 && !quit) pump();
    fade_to_color(30, 255, 255, 255);
    fade_to_color(30, 0, 0, 0);
    wait_sound(ref, 120);
}

/* DrawPictInWindow: clears the screen to black and centers the picture. */
static int draw_pict_centered(int16_t id, const Palette *pal)
{
    blit_fill(screen(), (IRect){0, 0, SCREEN_W, SCREEN_H}, color_of(pal, 0, 0, 0));
    Image8 img;
    if (pict_load(id, &img) != 0) return -1;
    image_remap(&img, pal);
    blit_copy(screen(), (SCREEN_W - img.width) / 2, (SCREEN_H - img.height) / 2, &img,
              (IRect){0, 0, img.width, img.height}, 0);
    image_free(&img);
    return 0;
}

static void draw_pict_at(int16_t id, const Palette *pal, int x, int y)
{
    Image8 img;
    if (pict_load(id, &img) != 0) return;
    image_remap(&img, pal);
    blit_copy(screen(), x, y, &img, (IRect){0, 0, img.width, img.height}, 0);
    image_free(&img);
}

/* ---------- setup ---------- */

int screens_init(void)
{
    if (palette_load_clut(129, &title_pal) != 0) return -1;
    int bad = 0;
    bad |= cicn_load(1000, &title_pal, &button_up);
    bad |= cicn_load(1001, &title_pal, &button_down);
    bad |= cicn_load(1002, &title_pal, &left_up);
    bad |= cicn_load(1003, &title_pal, &left_down);
    if ((have_logo = pict_load(400, &title_logo) == 0)) image_remap(&title_logo, &title_pal);
    if ((have_art = pict_load(402, &title_art) == 0)) image_remap(&title_art, &title_pal);
    return bad ? -1 : 0;
}

void screens_free(void)
{
    cicn_free(&button_up);
    cicn_free(&button_down);
    cicn_free(&left_up);
    cicn_free(&left_down);
    if (have_logo) image_free(&title_logo);
    if (have_art) image_free(&title_art);
    have_logo = have_art = 0;
}

/* ---------- the title screen ---------- */

#define BUTTON_X 410
#define BUTTON_Y 26
#define BUTTON_STEP 34
#define SELECTOR_Y 263
#define SELECTOR_STEP 39
#define SELECTOR_SPAN 120

static IRect button_rect(int i)
{
    return (IRect){BUTTON_X, BUTTON_Y + BUTTON_STEP * i, BUTTON_X + 32, BUTTON_Y + BUTTON_STEP * i + 32};
}

/* Selector arrows: 2*i is the left (down) arrow of row i, 2*i+1 the right. */
static IRect arrow_rect(int a)
{
    int x = BUTTON_X + (a & 1) * SELECTOR_SPAN, y = SELECTOR_Y + SELECTOR_STEP * (a >> 1);
    return (IRect){x, y, x + 32, y + 32};
}

static int in_rect(IRect r, int x, int y) { return x >= r.left && x < r.right && y >= r.top && y < r.bottom; }

static void draw_selector_value(int i)
{
    IRect r = arrow_rect(2 * i);
    /* Clear the space between the arrows (InvalRect of it in the original). */
    blit_fill(screen(), (IRect){r.right, r.top + 5, r.left + SELECTOR_SPAN, r.bottom - 5}, color_of(&title_pal, 0, 0, 0));
    text_font(FONT_GENEVA);
    text_size(9);
    text_face(FACE_BOLD);
    text_color(color_of(&title_pal, 255, 255, 255));
    uint8_t s[256];
    ind_string(133, i == 1 ? STR_MUSIC0 + prefs_music() : STR_VOLUME0 + prefs_volume(), s);
    int w = pstr_width(s);
    text_move_to(r.left + (SELECTOR_SPAN - w) / 2 + 16, r.bottom - 12);
    draw_pstr(s);
}

/* UpdateTitleScreen. */
static void draw_title(void)
{
    Surface scr = screen();
    const uint8_t black = color_of(&title_pal, 0, 0, 0), white = color_of(&title_pal, 255, 255, 255);
    const uint8_t blue = color_of(&title_pal, 117, 117, 255), gray = color_of(&title_pal, 117, 117, 117);
    const uint8_t yellow = color_of(&title_pal, 252, 243, 5);
    /* On a 640x480 screen the whole window is the title area, painted black
     * (the gold ppat 400 only shows around it on larger monitors). */
    blit_fill(scr, (IRect){0, 0, SCREEN_W, SCREEN_H}, black);
    hline(0, 380, 150, blue);
    hline(0, 380, SCREEN_H - 75, blue);
    vline(380, 0, SCREEN_H, blue);
    hline(380, SCREEN_W, 250, blue);
    hline(380, SCREEN_W, 345, blue);
    if (have_logo) blit_copy(scr, 0, 0, &title_logo, (IRect){0, 0, title_logo.width, title_logo.height}, 0);

    text_font(FONT_GENEVA);
    text_size(9);
    text_face(FACE_PLAIN);
    text_color(white);
    text_move_to(2, 148);
    text_draw_c(scr, "1.0.3");

    /* The six buttons. */
    text_font(FONT_NEW_YORK);
    text_size(18);
    for (int i = 0; i < 6; i++) {
        IRect r = button_rect(i);
        cicn_draw(scr, r.left, r.top, &button_up);
        text_move_to(r.right + 7, r.bottom - 9);
        draw_str(133, STR_BUTTON0 + i);
    }

    /* Sound volume and music, each with a left and right arrow. */
    for (int i = 0; i < 2; i++) {
        IRect r = arrow_rect(2 * i);
        text_font(FONT_GENEVA);
        text_size(9);
        text_face(FACE_BOLD);
        text_color(blue);
        text_move_to(r.left - 10, r.top - 2);
        draw_str(133, STR_SELECTOR0 + i);
        cicn_draw(scr, r.left, r.top, &left_up);
        cicn_draw(scr, r.left + SELECTOR_SPAN, r.top, &button_up);
        draw_selector_value(i);
    }

    /* The licence lines. Apeiron is freeware now, so the port says so in
     * place of the registered name (the original shows "NOT REGISTERED"). */
    text_font(FONT_GENEVA);
    text_size(9);
    text_face(FACE_BOLD);
    text_color(blue);
    text_move_to(10, SCREEN_H - 50);
    draw_str(133, STR_LICENSED);
    text_color(white);
    text_move(10, 0);
    text_draw_c(scr, "Freeware");
    text_color(blue);
    text_move_to(10, SCREEN_H - 38);
    draw_str(133, STR_COPIES);
    text_color(white);
    text_move_to(2, SCREEN_H - 2);
    draw_str(133, STR_COPYRIGHT);

    /* The hall of fame. */
    text_font(FONT_NEW_YORK);
    text_size(18);
    text_face(FACE_UNDERLINE);
    text_color(yellow);
    text_move_to(12, 185);
    draw_str(133, STR_NAME);
    text_move_to(232, 185);
    draw_str(133, STR_SCORE);
    text_move_to(315, 185);
    draw_str(133, STR_WAVE);
    text_face(FACE_PLAIN);
    for (int i = 0; i < HALL_SIZE; i++) {
        int y = (i + 1) * 20 + 185;
        text_color(i == highlight ? white : gray);
        uint8_t name[256];
        memcpy(name, prefs_name(i), 256);
        while (name[0] > 1 && 20 + pstr_width(name) > 212) {
            name[0] -= 2; /* drop one character and end with an ellipsis */
            name[name[0]] = 0xC9;
            if (name[0] == 0) break;
        }
        text_move_to(20, y);
        draw_pstr(name);
        char num[16];
        snprintf(num, sizeof num, "%ld", (long)prefs_score(i));
        text_move_to(282 - text_width_c(num), y);
        text_draw_c(scr, num);
        snprintf(num, sizeof num, "%d", prefs_wave(i));
        text_move_to(365 - text_width_c(num), y);
        text_draw_c(scr, num);
    }
    if (have_art) blit_copy(scr, 381, 346, &title_art, (IRect){0, 0, title_art.width, title_art.height}, 0);
}

/* TrackCIcon: shows the pressed icon while the button is held over it.
 * Returns 1 if the button was released inside. */
static int track_icon(IRect r, const ColorIcon *up, const ColorIcon *down)
{
    int inside = 1, x, y;
    cicn_draw(screen(), r.left, r.top, down);
    while (input_mouse_button() && !quit) {
        input_mouse(&x, &y);
        int now = in_rect(r, x, y);
        if (now != inside) {
            inside = now;
            cicn_draw(screen(), r.left, r.top, inside ? down : up);
        }
        pump();
    }
    cicn_draw(screen(), r.left, r.top, up);
    return inside && !quit;
}

static void clear_scores(void);
static void help(void);
static void about(void);
static void zappa(void);
static void controls(void);

/* The buttons, by index: Play, Instructions, Controls, Clear Scores, About,
 * Quit. Returns TITLE_PLAY/TITLE_QUIT, or -1 to stay on the title screen. */
static int title_action(int b)
{
    switch (b) {
    case 0: return TITLE_PLAY;
    case 1: help(); return -1;
    case 3: clear_scores(); return -1;
    case 4: about(); return -1;
    case 5: return TITLE_QUIT;
    case 2: controls(); return -1;
    default: return -1;
    }
}

/* TitleClick. */
static int title_click(int x, int y)
{
    for (int i = 0; i < 6; i++) {
        IRect r = button_rect(i);
        /* Port: the label next to a button is clickable too. */
        IRect hit = {r.left, r.top, SCREEN_W - 4, r.bottom};
        if (in_rect(hit, x, y)) return track_icon(r, &button_up, &button_down) ? title_action(i) : -1;
    }
    for (int a = 0; a < 4; a++) {
        IRect r = arrow_rect(a);
        if (!in_rect(r, x, y)) continue;
        if (!track_icon(r, (a & 1) ? &button_up : &left_up, (a & 1) ? &button_down : &left_down)) return -1;
        switch (a) {
        case 0: prefs_set_volume(prefs_volume() == 0 ? 5 : prefs_volume() - 1); break;
        case 1: prefs_set_volume(prefs_volume() == 5 ? 0 : prefs_volume() + 1); break;
        default: prefs_set_music(!prefs_music()); break;
        }
        draw_selector_value(a >> 1);
        prefs_save();
        prefs_apply();
        play(SND_SETTING, 3);
        return -1;
    }
    play(SND_NOTHING, 2);
    return -1;
}

/* DoKey on the title screen: the menu shortcuts. */
static int title_key(int key)
{
    switch (key) {
    case 'p': play(SND_KEY, 2); return TITLE_PLAY;
    case 'q': play(SND_KEY, 2); return TITLE_QUIT;
    case 'z': play(SND_KEY, 2); clear_scores(); return -1;
    case SDLK_ESCAPE: return TITLE_QUIT; /* port addition */
    case 'a': play(SND_KEY, 2); about(); return -1;
    case 'i': play(SND_KEY, 2); help(); return -1;
    case 'x': play(SND_KEY, 2); zappa(); return -1;
    case 'c': play(SND_KEY, 2); controls(); return -1;
    case SDLK_SPACE: return -1; /* the original toggled the menu bar */
    default: play(SND_NOTHING, 2); return -1;
    }
}

int screens_title(void)
{
    input_capture_mouse(0);
    input_flush();
    for (;;) {
        if (quit) return TITLE_QUIT;
        int x, y, key, r = -1;
        if (input_take_click(&x, &y)) r = title_click(x, y);
        while (r < 0 && (key = input_take_key()) != 0) r = title_key(key);
        if (r >= 0) return r;
        pump();
    }
}

/* ---------- dialogs ---------- */

typedef struct {
    int x, y;        /* top-left of the content on the screen */
    int w, h;
    uint8_t white, black;
} Dialog;

static IRect at(const Dialog *d, int l, int t, int r, int b) { return (IRect){d->x + l, d->y + t, d->x + r, d->y + b}; }

/* Whether (x, y) is inside a rounded rectangle with corner radius rad. */
static int in_round(IRect r, int rad, int x, int y)
{
    if (!in_rect(r, x, y)) return 0;
    if (rad <= 0) return 1;
    int cx = x < r.left + rad ? r.left + rad : x >= r.right - rad ? r.right - rad - 1 : x;
    int cy = y < r.top + rad ? r.top + rad : y >= r.bottom - rad ? r.bottom - rad - 1 : y;
    int dx = x - cx, dy = y - cy;
    return dx * dx + dy * dy <= rad * rad;
}

static void round_rect(IRect r, int rad, int thick, uint8_t c, int fill)
{
    Surface s = screen();
    IRect in = {r.left + thick, r.top + thick, r.right - thick, r.bottom - thick};
    for (int y = r.top; y < r.bottom; y++)
        for (int x = r.left; x < r.right; x++) {
            if (x < 0 || y < 0 || x >= s.width || y >= s.height || !in_round(r, rad, x, y)) continue;
            if (fill || !in_round(in, rad - thick, x, y)) s.pixels[y * s.pitch + x] = c;
        }
}

static void frame_rect(IRect r, uint8_t c) { round_rect(r, 0, 1, c, 0); }

/* A dBoxProc window: white, a black outline and a thicker black band. */
static void dialog_open(Dialog *d, int w, int h)
{
    d->w = w;
    d->h = h;
    d->x = (SCREEN_W - w) / 2;
    d->y = (SCREEN_H - h) / 3; /* CenterWindow leaves a third above, two below */
    d->white = current_color(255, 255, 255);
    d->black = current_color(0, 0, 0);
    IRect outer = at(d, -8, -8, w + 8, h + 8);
    blit_fill(screen(), outer, d->white);
    frame_rect(outer, d->black);
    round_rect(at(d, -5, -5, w + 5, h + 5), 0, 2, d->black, 0);
}

static void dialog_font(void)
{
    text_font(FONT_CHICAGO);
    text_size(12);
    text_face(FACE_PLAIN);
}

static void draw_button(const Dialog *d, IRect r, const char *label, int pressed)
{
    round_rect(r, 5, 1, pressed ? d->black : d->white, 1);
    round_rect(r, 5, 1, d->black, 0);
    dialog_font();
    text_color(pressed ? d->white : d->black);
    int asc = text_ascent(), h = asc + text_descent();
    text_move_to(r.left + (r.right - r.left - text_width_c(label)) / 2, r.top + (r.bottom - r.top - h) / 2 + asc);
    text_draw_c(screen(), label);
}

static void draw_default_ring(const Dialog *d, IRect r) { round_rect(r, 8, 3, d->black, 0); }

/* A static text item, word-wrapped, with returns as line breaks. */
static void draw_static_text(const Dialog *d, IRect r, const uint8_t *s, int len)
{
    dialog_font();
    text_color(d->black);
    int line_h = text_ascent() + text_descent() + text_leading(), y = r.top + text_ascent();
    int i = 0;
    while (i < len && y - text_ascent() < r.bottom) {
        int end = i, last_space = -1;
        while (end < len && s[end] != '\r') {
            if (s[end] == ' ') last_space = end;
            if (text_width(s + i, end - i + 1) > r.right - r.left) break;
            end++;
        }
        int brk = end;
        if (end < len && s[end] != '\r' && last_space > i) brk = last_space;
        text_move_to(r.left, y);
        text_draw(screen(), s + i, brk - i);
        i = brk;
        if (i < len && (s[i] == '\r' || s[i] == ' ')) i++;
        y += line_h;
    }
}

static void draw_icon_item(const Dialog *d, IRect r)
{
    Palette p;
    video_get_palette(&p);
    ColorIcon icon;
    if (cicn_load(128, &p, &icon) != 0) return;
    cicn_draw(screen(), r.left, r.top, &icon);
    cicn_free(&icon);
    (void)d;
}

/* The text of a DITL item (static or edit text). */
static int ditl_text(int16_t id, int item, uint8_t *out)
{
    ResData r;
    out[0] = 0;
    if (res_get(FOURCC("DITL"), id, &r) != 0 || r.size < 2) return -1;
    int n = be16s(r.data) + 1;
    uint32_t p = 2;
    for (int i = 1; i <= n && p + 14 <= r.size; i++) {
        int len = r.data[p + 13];
        if (p + 14 + len > r.size) return -1;
        if (i == item) {
            out[0] = (uint8_t)len;
            memcpy(out + 1, r.data + p + 14, (size_t)len);
            return 0;
        }
        p += 14u + len + (len & 1);
    }
    return -1;
}

/* Tracks a push button while the mouse is held. Returns 1 if released over it. */
static int track_button(const Dialog *d, IRect r, const char *label)
{
    int inside = 1, x, y;
    draw_button(d, r, label, 1);
    while (input_mouse_button() && !quit) {
        input_mouse(&x, &y);
        int now = in_rect(r, x, y);
        if (now != inside) {
            inside = now;
            draw_button(d, r, label, inside);
        }
        pump();
    }
    draw_button(d, r, label, 0);
    return inside && !quit;
}

/* ClearScores: DLOG/DITL 160, Cancel being the default button. */
static void clear_scores(void)
{
    uint32_t ref = play(SND_CLEAR_ASK, 3);
    Dialog d;
    dialog_open(&d, 286, 86);
    IRect cancel = at(&d, 145, 62, 209, 82), clear = at(&d, 216, 62, 280, 82);
    draw_button(&d, cancel, "Cancel", 0);
    draw_button(&d, clear, "Clear", 0);
    draw_default_ring(&d, at(&d, 141, 58, 213, 86));
    draw_icon_item(&d, at(&d, 10, 10, 42, 42));
    uint8_t msg[256];
    ditl_text(160, 5, msg);
    draw_static_text(&d, at(&d, 57, 10, 286, 43), msg + 1, msg[0]);
    input_flush();
    int choice = 0; /* 1 cancel, 2 clear */
    while (!choice && !quit) {
        int x, y, k;
        if (input_take_click(&x, &y)) {
            if (in_rect(cancel, x, y) && track_button(&d, cancel, "Cancel")) choice = 1;
            else if (in_rect(clear, x, y) && track_button(&d, clear, "Clear")) choice = 2;
        }
        while ((k = input_take_key()) != 0)
            if (k == SDLK_RETURN || k == SDLK_KP_ENTER || k == SDLK_ESCAPE) choice = 1;
        pump();
    }
    wait_sound(ref, 180);
    if (choice == 2) {
        highlight = -1;
        prefs_clear();
        prefs_save();
        play(SND_CLEARED, 3);
    }
    draw_title();
}

/* EnterHighScore: DLOG/DITL 161. The name field starts with the last name
 * entered, all selected, as SelectDialogItemText does. */
static void enter_high_score(int slot)
{
    highlight = slot;
    Dialog d;
    dialog_open(&d, 349, 116);
    IRect ok = at(&d, 276, 91, 344, 111), field = at(&d, 61, 58, 318, 74);
    draw_button(&d, ok, "OK", 0);
    draw_default_ring(&d, at(&d, 272, 87, 348, 115));
    draw_icon_item(&d, at(&d, 15, 15, 47, 47));
    uint8_t msg[256];
    ditl_text(161, 4, msg);
    draw_static_text(&d, at(&d, 56, 15, 331, 47), msg + 1, msg[0]);
    frame_rect((IRect){field.left - 3, field.top - 3, field.right + 3, field.bottom + 3}, d.black);

    uint8_t name[256];
    memcpy(name, prefs_last_name(), 256);
    int selected = name[0] > 0, done = 0;
    input_flush();
    input_text(1);
    uint32_t start = tick_count();
    while (!done && !quit) {
        uint8_t typed[64];
        int n = input_take_text(typed, (int)sizeof typed);
        dialog_font();
        for (int i = 0; i < n; i++) {
            if (selected) { name[0] = 0; selected = 0; }
            if (name[0] < 255 && text_width(name + 1, name[0]) + text_width(typed + i, 1) < field.right - field.left - 2)
                name[++name[0]] = typed[i];
        }
        int k, x, y;
        while ((k = input_take_key()) != 0) {
            if (k == SDLK_RETURN || k == SDLK_KP_ENTER || k == SDLK_ESCAPE) done = 1;
            else if (k == SDLK_BACKSPACE || k == SDLK_DELETE) {
                if (selected) { name[0] = 0; selected = 0; }
                else if (name[0] > 0) name[0]--;
            }
        }
        if (input_take_click(&x, &y)) {
            if (in_rect(ok, x, y) && track_button(&d, ok, "OK")) done = 1;
            else if (in_rect(field, x, y)) selected = 0;
        }
        /* Redraw the field: the text, its selection or a blinking caret. */
        blit_fill(screen(), field, d.white);
        dialog_font();
        int w = text_width(name + 1, name[0]), base = field.top + text_ascent();
        if (selected && name[0]) {
            blit_fill(screen(), (IRect){field.left, field.top, field.left + w, field.bottom}, d.black);
            text_color(d.white);
        } else {
            text_color(d.black);
        }
        text_move_to(field.left, base);
        text_draw(screen(), name + 1, name[0]);
        if (!selected && ((tick_count() - start) / 30) % 2 == 0)
            vline(field.left + w, field.top, field.bottom - 1, d.black);
        pump();
    }
    input_text(0);
    uint32_t ref = play(SND_AMBROSIA, 3);
    prefs_insert(slot, name + 1, name[0], game.score, game.wave);
    prefs_save();
    wait_sound(ref, 300);
}

/* ---------- the intro, a new game, game over ---------- */

void screens_intro(void)
{
    Palette logo_pal, intro_pal;
    set_black();
    funky_fade();
    if (quit) return;
    if (palette_load_clut(999, &logo_pal) == 0 && draw_pict_centered(999, &logo_pal) == 0) {
        uint32_t ref = play(SND_AMBROSIA, 3);
        fade_to(&logo_pal, 30);
        uint32_t start = tick_count();
        while (ref && sound_is_playing(ref) && !quit && tick_count() - start < 600) {
            if (skip_pressed()) break;
            pump();
        }
        funky_fade();
    }
    if (quit || palette_load_clut(889, &intro_pal) != 0 || draw_pict_centered(889, &intro_pal) != 0) return;
    uint32_t ref = play(SND_INTRO_LOGO, 3);
    delay_skippable(30);
    fade_to(&intro_pal, 30);
    /* Cycle colors 1-246 every 3 ticks until the sound ends (at most 180
     * steps) or the player clicks. */
    Palette p = intro_pal;
    int skipped = 0;
    for (int step = 0; step < 180 && !quit && !skipped; step++) {
        RGB8 first = p.color[1];
        memmove(&p.color[1], &p.color[2], 245 * sizeof(RGB8));
        p.color[246] = first;
        set_palette(&p);
        uint32_t t = tick_count();
        while (tick_count() - t < 3 && !quit) {
            if (skip_pressed()) { skipped = 1; break; }
            pump();
        }
        if (!sound_is_playing(ref)) break;
    }
    if (skipped) sound_halt(0, NULL);
    input_flush();
    funky_fade();
    sound_halt(0, NULL);
    highlight = -1;
    set_palette(&title_pal);
    draw_title();
}

void screens_begin_game(void)
{
    prefs_apply();
    game.music = (uint8_t)prefs_music();
    funky_fade();
    set_black();
    Image8 panel;
    if (pict_load(401, &panel) == 0) {
        image_remap(&panel, game.palette);
        blit_copy(screen(), 432, 0, &panel, (IRect){0, 0, panel.width, panel.height}, 0);
        image_free(&panel);
    }
    new_game();
    game.weapons_changed = 1;
    anim_composite_frame();
    input_flush();
    fade_to(game.palette, 30);
}

/* The game-over picture and its eight-frame animation. */
static void draw_game_over(const Palette *pal, int frames)
{
    draw_pict_centered(888, pal);
    for (int i = 0; i < frames; i++) draw_pict_at((int16_t)(900 + i), pal, 225, 99);
}

void screens_game_over(void)
{
    sound_halt(0, NULL);
    Palette over_pal;
    if (palette_load_clut(888, &over_pal) != 0) over_pal = title_pal;
    funky_fade();
    set_black();
    draw_game_over(&over_pal, 0);
    uint32_t ref = play(SND_GAME_OVER, 3);
    input_flush();
    fade_to(&over_pal, 60);
    int skipped = delay_skippable(60);
    for (int i = 0; i < 8 && !skipped && !quit; i++) {
        skipped = delay_skippable(8);
        draw_pict_at((int16_t)(900 + i), &over_pal, 225, 99);
    }
    if (skipped) sound_halt(0, NULL);
    wait_sound(ref, 600);

    highlight = -1;
    int slot = prefs_rank(game.score);
    if (slot < 0 || game.cheated) {
        play(SND_NO_HIGH_SCORE, 3);
    } else {
        play(SND_HIGH_SCORE, 3);
        enter_high_score(slot);
    }
    if (quit) return;
    funky_fade();
    set_black();
    draw_title();
    fade_to(&title_pal, 20);
    input_flush();
}

/* ---------- Instructions (DoHelp, AboutWindow*) ---------- */

/* The demo sprites' procedures (the original's GenericFrameProc and
 * friends). Their move procedure, GenericMoveProc, does nothing. */
static void generic_frame(Sprite *s) { if (++s->face > s->frames) s->face = 1; }
static void no_frame(Sprite *s) { (void)s; }
static void mush_frame(Sprite *s) { s->face += 4; if (s->face > s->frames) s->face = 5; }
static void gecko_frame(Sprite *s) { if (++s->face > 8) s->face = 1; }
static void head_frame(Sprite *s) { if (++s->face > 14) s->face = 1; }
static void link_frame(Sprite *s) { if (++s->face > 45) s->face = 32; }

/* MakeASprite. */
static void make_demo(int sheet, SpriteProc frame, int x, int y, int face)
{
    Sprite *s = anim_new_sprite(&sheets[sheet], FOURCC("demo"), game.play);
    if (!s) return;
    s->frame_proc = frame;
    s->face = face;
    s->g34 = 2;
    s->x = FIX(x);
    s->y = FIX(y);
    s->top = (int16_t)y;
    s->left = (int16_t)x;
}

static void make_coin(void);

/* BounceMoveProc: a yummie bouncing in the left margin until it settles. */
static void bounce_move(Sprite *s)
{
    s->dy += 0x10000;
    s->y += s->dy;
    s->x += s->dx;
    Fixed y = s->y, x = s->x;
    if (FIX_INT(y) + s->height > 479) {
        s->y = FIX(480 - s->height);
        int v = FIX_INT(s->dy);
        if (v < 4 && s->dy >= 0) {
            anim_hide(s);
            s->dead = 1;
            make_coin();
        } else {
            s->dy = (v - 1) * -0x10000;
        }
    }
    if (y < 0) s->y = 0;
    if (x < 0) { s->dx = -s->dx; s->x = 0; }
    if (FIX_INT(x) > 48) { s->dx = -s->dx; s->x = FIX(48); }
}

/* MakeCoin. */
static void make_coin(void)
{
    Sprite *s = anim_new_sprite(&sheets[SHEET_YUMMIE], FOURCC("demo"), game.play);
    if (!s) return;
    s->move = bounce_move;
    s->frame_proc = generic_frame;
    s->dx = fast_random(70) << 12;
    if (fast_random(2) == 0) s->dx = -s->dx;
    s->dy = (fast_random(20) + 10) * -0x8000;
    s->face = fast_random(s->frames) + 1;
    s->g34 = 2;
    s->x = FIX(fast_random(48));
    s->y = FIX(fast_random(300));
    s->top = (int16_t)FIX_INT(s->y);
    s->left = (int16_t)FIX_INT(s->x);
}

/* CreateSprites: the creatures each page describes, down its left margin. */
static void create_help_sprites(int page)
{
    if (page == 0) {
        make_demo(SHEET_SHOOTER, generic_frame, 24, 54, 1);
        make_demo(SHEET_SHOT, generic_frame, 30, 106, 1);
        make_demo(SHEET_MUSHROOM, no_frame, 24, 163, 5);
        make_demo(SHEET_PEDE, link_frame, 6, 225, 38);
        make_demo(SHEET_PEDE, link_frame, 22, 225, 33);
        make_demo(SHEET_PEDE, head_frame, 38, 225, 1);
        make_demo(SHEET_FLEA, generic_frame, 24, 285, 1);
        make_demo(SHEET_SCORPION, generic_frame, 20, 330, 1);
        make_demo(SHEET_GECKO, gecko_frame, 12, 380, 1);
        make_demo(SHEET_FODDER, generic_frame, 22, 440, 1);
    } else if (page == 1) {
        make_demo(SHEET_MULTIPLIER, no_frame, 24, 54, 1);
        make_demo(SHEET_MUSHROOM, mush_frame, 24, 112, 1);
        make_demo(SHEET_YUMMIE, generic_frame, 24, 163, 1);
    } else {
        int n = fast_random(10) + 5;
        for (int i = 0; i < n; i++) make_coin();
    }
}

/* AboutWindowUpdate: the page picture over black, its sprites, and a fade
 * in from black. The play area's background takes the left part of the page
 * so the sprites animate over it. */
static void show_help_page(int page)
{
    anim_dispose_all();
    set_black();
    const uint8_t black = color_of(game.palette, 0, 0, 0);
    blit_fill(screen(), (IRect){0, 0, SCREEN_W, SCREEN_H}, black);
    Image8 pg;
    if (pict_load_into((int16_t)(4000 + page), game.palette, &pg) == 0) {
        blit_copy(screen(), 0, 0, &pg, (IRect){0, 0, pg.width, pg.height}, 0);
        image_free(&pg);
    }
    IRect a = anim_area();
    Image8 *bg = anim_background();
    Surface scr = screen();
    for (int y = 0; y < bg->height; y++)
        memcpy(bg->pixels + y * bg->width, scr.pixels + (a.top + y) * scr.pitch + a.left, (size_t)bg->width);
    create_help_sprites(page);
    anim_animate_frame();
    anim_composite_frame();
    fade_to(game.palette, 20);
}

static void help(void)
{
    play(SND_HELP, 2);
    funky_fade();
    int page = 0;
    show_help_page(page);
    input_flush();
    while (!quit) {
        if (!input_poll()) { quit = 1; break; }
        int x, y, k, next = input_take_click(&x, &y), leave = 0;
        while ((k = input_take_key()) != 0) {
            if (k == SDLK_ESCAPE) leave = 1; /* port addition: straight back to the title */
            else next = 1;
        }
        if (next || leave) {
            play(SND_HELP_PAGE, 3);
            funky_fade();
            if (leave || ++page > 2) break;
            show_help_page(page);
            input_flush();
            continue;
        }
        anim_animate_frame();
        anim_composite_frame();
        snap_check();
    }
    anim_dispose_all();
    if (quit) return;
    set_black();
    draw_title();
    fade_to(&title_pal, 20);
    input_flush();
}

/* ---------- About (DoAbout, AboutFilter, DrawCredit) ---------- */

static void draw_credit(const Dialog *d, IRect box, int index)
{
    blit_fill(screen(), box, d->white); /* TETextBox erases its box */
    uint8_t s[256];
    if (ind_string(150, index, s) != 0) return;
    text_font(FONT_CHICAGO);
    text_size(12);
    text_face(FACE_CONDENSE);
    text_color(d->black);
    text_move_to(box.left, box.top + text_ascent());
    draw_pstr(s);
    text_face(FACE_PLAIN);
}

static void draw_dialog_pict(int16_t id, int x, int y)
{
    Palette p;
    video_get_palette(&p);
    Image8 img;
    if (pict_load_into(id, &p, &img) != 0) return;
    blit_copy(screen(), x, y, &img, (IRect){0, 0, img.width, img.height}, 0);
    image_free(&img);
}

/* DLOG/DITL 150: the logo, the credits picture, a line of small print, OK,
 * and a box where the credits (STR# 150) change every two seconds. */
static void draw_about(Dialog *d)
{
    dialog_open(d, 268, 284);
    draw_dialog_pict(151, d->x + 77, d->y + 15);
    draw_dialog_pict(150, d->x + 46, d->y + 84);
    draw_dialog_pict(153, d->x + 2, d->y + 274);
    draw_button(d, at(d, 197, 260, 264, 280), "OK", 0);
    draw_default_ring(d, at(d, 193, 256, 268, 284));
}

static void about(void)
{
    Dialog d;
    draw_about(&d);
    IRect ok = at(&d, 197, 260, 264, 280), box = at(&d, 118, 225, 268, 241);
    play(SND_ABOUT, 3);
    input_flush();
    uint32_t last = tick_count() - 121;
    int index = 1, done = 0;
    while (!done && !quit) {
        if (tick_count() - last > 120) {
            draw_credit(&d, box, index);
            if (++index > 62) index = 1;
            last = tick_count();
        }
        int x, y, k;
        if (input_take_click(&x, &y) && in_rect(ok, x, y) && track_button(&d, ok, "OK")) done = 1;
        while ((k = input_take_key()) != 0)
            if (k == SDLK_RETURN || k == SDLK_KP_ENTER || k == SDLK_ESCAPE) done = 1;
        pump();
    }
    draw_title();
}

/* ---------- the X key (ZappaTribute) ---------- */

/* DLOG/DITL 162 ("Jim"): PICT 5555, a poem set in Geneva, and OK. */
static void draw_zappa(Dialog *d)
{
    dialog_open(d, 233, 357);
    draw_dialog_pict(5555, d->x + 5, d->y + 4);
    draw_button(d, at(d, 83, 333, 151, 353), "OK", 0);
    draw_default_ring(d, at(d, 79, 329, 155, 357));
}

static void zappa(void)
{
    Dialog d;
    draw_zappa(&d);
    IRect ok = at(&d, 83, 333, 151, 353);
    input_flush();
    int done = 0;
    while (!done && !quit) {
        int x, y, k;
        if (input_take_click(&x, &y) && in_rect(ok, x, y) && track_button(&d, ok, "OK")) done = 1;
        while ((k = input_take_key()) != 0)
            if (k == SDLK_RETURN || k == SDLK_KP_ENTER || k == SDLK_ESCAPE) done = 1;
        pump();
    }
    draw_title();
}

/* ---------- Controls ---------- */

/* The original's Controls button opened InputSprocket's configuration
 * dialog. The port has its own, in the same Mac dialog style: mouse speed,
 * keyboard and gamepad speed, and the keys for moving and firing. */

#define CTRL_W 320
#define CTRL_H 262
#define ROW_Y(i) (96 + 22 * (i))

static const char *ACTION_LABELS[5] = {"Move left:", "Move right:", "Move up:", "Move down:", "Fire:"};

static void draw_label(const Dialog *d, int x, int y, const char *s)
{
    dialog_font();
    text_color(d->black);
    text_move_to(d->x + x, d->y + y);
    text_draw_c(screen(), s);
}

static void draw_value(const Dialog *d, IRect r, const char *s)
{
    blit_fill(screen(), r, d->white);
    dialog_font();
    text_color(d->black);
    text_move_to(r.left + (r.right - r.left - text_width_c(s)) / 2, r.bottom - 4);
    text_draw_c(screen(), s);
}

static const char *key_name(int scancode)
{
    const char *n = SDL_GetScancodeName((SDL_Scancode)scancode);
    return n && *n ? n : "?";
}

static IRect minus_rect(const Dialog *d, int row) { return at(d, 150, row - 14, 174, row + 4); }
static IRect plus_rect(const Dialog *d, int row) { return at(d, 266, row - 14, 290, row + 4); }
static IRect value_rect(const Dialog *d, int row) { return at(d, 176, row - 14, 264, row + 4); }
static IRect key_rect(const Dialog *d, int i) { return at(d, 150, ROW_Y(i) - 14, 290, ROW_Y(i) + 4); }

static void draw_controls_values(const Dialog *d)
{
    char buf[32];
    SDL_snprintf(buf, sizeof buf, "%d%%", mouse_speed_percent[settings.mouse_speed]);
    draw_value(d, value_rect(d, 40), buf);
    SDL_snprintf(buf, sizeof buf, "%d", settings.key_speed);
    draw_value(d, value_rect(d, 66), buf);
    for (int i = 0; i < 5; i++) draw_button(d, key_rect(d, i), key_name(settings.keys[i]), 0);
}

static void draw_controls(Dialog *d)
{
    dialog_open(d, CTRL_W, CTRL_H);
    text_font(FONT_CHICAGO);
    text_size(12);
    text_face(FACE_BOLD);
    text_color(d->black);
    text_move_to(d->x + 16, d->y + 20);
    text_draw_c(screen(), "Controls");
    draw_label(d, 16, 40, "Mouse speed:");
    draw_label(d, 16, 66, "Key speed:");
    for (int row = 40; row <= 66; row += 26) {
        draw_button(d, minus_rect(d, row), "-", 0);
        draw_button(d, plus_rect(d, row), "+", 0);
    }
    for (int i = 0; i < 5; i++) draw_label(d, 16, ROW_Y(i), ACTION_LABELS[i]);
    text_font(FONT_GENEVA);
    text_size(9);
    text_face(FACE_PLAIN);
    text_color(d->black);
    text_move_to(d->x + 16, d->y + 216);
    text_draw_c(screen(), "The arrow keys, the mouse button and a gamepad");
    text_move_to(d->x + 16, d->y + 228);
    text_draw_c(screen(), "always work too. Click a key to change it.");
    draw_button(d, at(d, 16, 236, 96, 256), "Defaults", 0);
    draw_button(d, at(d, 236, 236, 304, 256), "OK", 0);
    draw_default_ring(d, at(d, 232, 232, 308, 260));
    draw_controls_values(d);
}

/* Waits for a key for an action; Escape keeps the old one. */
static void rebind(const Dialog *d, int i)
{
    IRect r = key_rect(d, i);
    draw_button(d, r, "Press a key", 1);
    input_flush();
    while (!quit) {
        int k = input_take_key(), x, y;
        if (k == SDLK_ESCAPE) break;
        if (k) {
            SDL_Scancode sc = SDL_GetScancodeFromKey((SDL_Keycode)k, NULL);
            if (sc != SDL_SCANCODE_UNKNOWN) settings.keys[i] = sc;
            break;
        }
        if (input_take_click(&x, &y)) break;
        pump();
    }
    draw_button(d, r, key_name(settings.keys[i]), 0);
}

static void controls(void)
{
    Dialog d;
    draw_controls(&d);
    IRect ok = at(&d, 236, 236, 304, 256), defaults = at(&d, 16, 236, 96, 256);
    input_flush();
    int done = 0;
    while (!done && !quit) {
        int x, y, k, changed = 0;
        if (input_take_click(&x, &y)) {
            if (in_rect(ok, x, y)) done = track_button(&d, ok, "OK");
            else if (in_rect(defaults, x, y) && track_button(&d, defaults, "Defaults")) {
                settings_defaults(&settings);
                changed = 1;
            } else if (in_rect(minus_rect(&d, 40), x, y) && track_button(&d, minus_rect(&d, 40), "-")) {
                if (settings.mouse_speed > 0) settings.mouse_speed--;
                changed = 1;
            } else if (in_rect(plus_rect(&d, 40), x, y) && track_button(&d, plus_rect(&d, 40), "+")) {
                if (settings.mouse_speed < MOUSE_SPEEDS - 1) settings.mouse_speed++;
                changed = 1;
            } else if (in_rect(minus_rect(&d, 66), x, y) && track_button(&d, minus_rect(&d, 66), "-")) {
                if (settings.key_speed > KEY_SPEED_MIN) settings.key_speed--;
                changed = 1;
            } else if (in_rect(plus_rect(&d, 66), x, y) && track_button(&d, plus_rect(&d, 66), "+")) {
                if (settings.key_speed < KEY_SPEED_MAX) settings.key_speed++;
                changed = 1;
            } else {
                for (int i = 0; i < 5; i++)
                    if (in_rect(key_rect(&d, i), x, y)) { rebind(&d, i); changed = 1; }
            }
        }
        while ((k = input_take_key()) != 0)
            if (k == SDLK_RETURN || k == SDLK_KP_ENTER || k == SDLK_ESCAPE) done = 1;
        if (changed) {
            draw_controls_values(&d);
            play(SND_SETTING, 3);
        }
        pump();
    }
    settings_apply();
    settings_save();
    draw_title();
}

/* ---------- testing ---------- */

int screens_snapshot(const char *which, const char *path)
{
    Palette p;
    if (strcmp(which, "title") == 0 || strcmp(which, "clear") == 0) {
        highlight = 2;
        set_palette(&title_pal);
        draw_title();
        if (which[0] == 'c') {
            Dialog d;
            dialog_open(&d, 286, 86);
            draw_button(&d, at(&d, 145, 62, 209, 82), "Cancel", 0);
            draw_button(&d, at(&d, 216, 62, 280, 82), "Clear", 0);
            draw_default_ring(&d, at(&d, 141, 58, 213, 86));
            draw_icon_item(&d, at(&d, 10, 10, 42, 42));
            uint8_t msg[256];
            ditl_text(160, 5, msg);
            draw_static_text(&d, at(&d, 57, 10, 286, 43), msg + 1, msg[0]);
        }
    } else if (strcmp(which, "gameover") == 0 || strcmp(which, "entry") == 0) {
        if (palette_load_clut(888, &p) != 0) return -1;
        set_palette(&p);
        draw_game_over(&p, 8);
        if (which[0] == 'e') {
            Dialog d;
            dialog_open(&d, 349, 116);
            draw_button(&d, at(&d, 276, 91, 344, 111), "OK", 0);
            draw_default_ring(&d, at(&d, 272, 87, 348, 115));
            draw_icon_item(&d, at(&d, 15, 15, 47, 47));
            uint8_t msg[256];
            ditl_text(161, 4, msg);
            draw_static_text(&d, at(&d, 56, 15, 331, 47), msg + 1, msg[0]);
            IRect field = at(&d, 61, 58, 318, 74);
            frame_rect((IRect){field.left - 3, field.top - 3, field.right + 3, field.bottom + 3}, d.black);
            const uint8_t *name = prefs_last_name();
            dialog_font();
            blit_fill(screen(), (IRect){field.left, field.top, field.left + text_width(name + 1, name[0]), field.bottom}, d.black);
            text_color(d.white);
            text_move_to(field.left, field.top + text_ascent());
            text_draw(screen(), name + 1, name[0]);
        }
    } else if (strncmp(which, "help", 4) == 0) {
        int page = which[4] ? which[4] - '1' : 0;
        if (page < 0 || page > 2) return -1;
        show_help_page(page);
        for (int i = 0; i < 20; i++) { anim_animate_frame(); anim_composite_frame(); }
    } else if (strcmp(which, "about") == 0) {
        highlight = -1;
        set_palette(&title_pal);
        draw_title();
        Dialog d;
        draw_about(&d);
        draw_credit(&d, at(&d, 118, 225, 268, 241), 3);
    } else if (strcmp(which, "controls") == 0) {
        highlight = -1;
        set_palette(&title_pal);
        draw_title();
        Dialog d;
        draw_controls(&d);
    } else if (strcmp(which, "zappa") == 0) {
        highlight = -1;
        set_palette(&title_pal);
        draw_title();
        Dialog d;
        draw_zappa(&d);
    } else if (strcmp(which, "intro") == 0 || strcmp(which, "logo") == 0) {
        int16_t id = which[0] == 'i' ? 889 : 999;
        if (palette_load_clut(id, &p) != 0) return -1;
        set_palette(&p);
        draw_pict_centered(id, &p);
    } else {
        return -1;
    }
    return video_save_ppm(path);
}
