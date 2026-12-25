/* apeiron-viewer: browse and test an extracted Apeiron data folder.
 *
 * Usage:
 *   apeiron-viewer <data-folder>                    interactive
 *   apeiron-viewer <data-folder> --dump <out>       every PICT and ppat as PPM images
 *   apeiron-viewer <data-folder> --dump-sounds <out> every snd as a WAV file
 *
 * Keys: Tab = next mode (pictures, backgrounds, sounds, input), Esc = quit.
 *   Pictures:    Left/Right = picture, Up/Down = palette ("own" = embedded colors)
 *   Backgrounds: Left/Right = pattern, tiled over the screen
 *   Sounds:      Left/Right = sound, Space/Return = play, M = music on/off,
 *                1-6 = master volume level, H = halt all
 *   Input:       move the mouse / arrows / WASD / gamepad; fire = click,
 *                Space or the gamepad's A button
 *   Sprites:     the sprite engine on the real play area: every sheet
 *                animating, bouncing coins, a steerable player that fires
 *                shots, and a live collision count in the title
 */
#include "anim.h"
#include "be.h"
#include "blit.h"
#include "sheets.h"
#include "input.h"
#include "palette.h"
#include "pict.h"
#include "ppat.h"
#include "resfile.h"
#include "sound.h"
#include "timing.h"
#include "video.h"

#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>
#include <stdio.h>
#include <string.h>

static const char *FILES[] = {"Apeiron.rsrc", "Apeiron_Sprites.rsrc", "Apeiron_Titles.rsrc",
                              "Apeiron_Sounds.rsrc", "Apeiron_Music.rsrc", "Apeiron_Scores.rsrc"};

enum { MODE_PICT, MODE_PPAT, MODE_SND, MODE_INPUT, MODE_SPRITES, MODE_COUNT };
static const char *MODE_NAMES[] = {"Pictures", "Backgrounds", "Sounds", "Input", "Sprites"};

static int open_data(const char *dir)
{
    int opened = 0;
    for (size_t i = 0; i < sizeof FILES / sizeof *FILES; i++) {
        char path[1024];
        snprintf(path, sizeof path, "%s/%s", dir, FILES[i]);
        if (res_open(path) == 0) opened++;
        else fprintf(stderr, "note: could not open %s\n", path);
    }
    return opened;
}

/* ---------- batch dumps ---------- */

static void write_ppm(const char *path, const Image8 *img)
{
    FILE *f = fopen(path, "wb");
    if (!f) return;
    fprintf(f, "P6\n%d %d\n255\n", img->width, img->height);
    for (int i = 0; i < img->width * img->height; i++) {
        RGB8 c = img->palette.color[img->pixels[i]];
        fputc(c.r, f); fputc(c.g, f); fputc(c.b, f);
    }
    fclose(f);
}

static int dump_images(const char *out)
{
    static const struct { const char *type; int (*load)(int16_t, Image8 *); } kinds[] = {
        {"PICT", pict_load}, {"ppat", ppat_load}};
    for (int k = 0; k < 2; k++) {
        uint32_t type = FOURCC(kinds[k].type);
        int n = res_count(type);
        for (int i = 0; i < n; i++) {
            int16_t id;
            Image8 img;
            res_id_at(type, i, &id);
            if (kinds[k].load(id, &img) != 0) { printf("%s %d: not decodable\n", kinds[k].type, id); continue; }
            char path[1024];
            snprintf(path, sizeof path, "%s/%s_%d.ppm", out, kinds[k].type, id);
            write_ppm(path, &img);
            printf("%s %5d %4dx%-4d %s", kinds[k].type, id, img.width, img.height, img.complete ? "complete" : "partial");
            if (!img.complete) printf(" (stopped at opcode 0x%04X)", img.stop_opcode);
            printf("\n");
            image_free(&img);
        }
    }
    return 0;
}

static void put32(FILE *f, uint32_t v) { fputc(v & 255, f); fputc(v >> 8 & 255, f); fputc(v >> 16 & 255, f); fputc(v >> 24, f); }
static void put16(FILE *f, uint16_t v) { fputc(v & 255, f); fputc(v >> 8, f); }

static int dump_sounds(const char *out)
{
    int n = res_count(FOURCC("snd "));
    for (int i = 0; i < n; i++) {
        int16_t id;
        Sound s;
        res_id_at(FOURCC("snd "), i, &id);
        if (sound_load(id, &s) != 0) { printf("snd %d: not decodable\n", id); continue; }
        char path[1024];
        snprintf(path, sizeof path, "%s/snd_%d.wav", out, id);
        FILE *f = fopen(path, "wb");
        if (f) {
            uint32_t rate = (uint32_t)(s.rate + 0.5);
            fwrite("RIFF", 1, 4, f); put32(f, 36 + s.frames); fwrite("WAVEfmt ", 1, 8, f);
            put32(f, 16); put16(f, 1); put16(f, 1); put32(f, rate); put32(f, rate); put16(f, 1); put16(f, 8);
            fwrite("data", 1, 4, f); put32(f, s.frames);
            for (uint32_t j = 0; j < s.frames; j++) fputc((uint8_t)(s.samples[j] + 128), f); /* WAV 8-bit is unsigned */
            fclose(f);
        }
        int peak = 0;
        for (uint32_t j = 0; j < s.frames; j++) {
            int a = s.samples[j] < 0 ? -s.samples[j] : s.samples[j];
            if (a > peak) peak = a;
        }
        printf("snd %5d %7u frames %.1f Hz %.2fs peak %d/128\n", id, s.frames, s.rate, s.frames / s.rate, peak);
        sound_free(&s);
    }
    return 0;
}

/* ---------- interactive modes ---------- */

static Palette gray;
static int cur[MODE_COUNT];
static int clut = -1;
static char title[256];
static Sound current_sound, music_start, music_loop;
static uint32_t music_ref;
static int cross_x = SCREEN_W / 2, cross_y = SCREEN_H / 2;

static uint32_t mode_type(int mode)
{
    return mode == MODE_PICT ? FOURCC("PICT") : mode == MODE_PPAT ? FOURCC("ppat") : FOURCC("snd ");
}

static void draw_picture(int16_t id)
{
    uint8_t *fb = video_framebuffer();
    memset(fb, 0, SCREEN_W * SCREEN_H);
    Image8 img;
    if (pict_load(id, &img) != 0) { snprintf(title, sizeof title, "PICT %d: not decodable", id); return; }
    Palette pal = img.palette;
    char pal_name[32] = "own";
    int nclut = res_count(FOURCC("clut"));
    if (clut >= 0 && clut < nclut) {
        int16_t cid;
        res_id_at(FOURCC("clut"), clut, &cid);
        if (palette_load_clut(cid, &pal) == 0) {
            image_remap(&img, &pal);
            snprintf(pal_name, sizeof pal_name, "clut %d", cid);
        }
    }
    IRect all = {0, 0, img.width, img.height};
    blit_copy(surface_of_screen(), (SCREEN_W - img.width) / 2, (SCREEN_H - img.height) / 2, &img, all, 0);
    video_set_palette(&pal);
    snprintf(title, sizeof title, "PICT %d  %dx%d  palette: %s%s", id, img.width, img.height, pal_name,
             img.complete ? "" : "  (partial)");
    image_free(&img);
}

static void draw_background(int16_t id)
{
    Image8 img;
    if (ppat_load(id, &img) != 0) { snprintf(title, sizeof title, "ppat %d: not decodable", id); return; }
    blit_tile(surface_of_screen(), (IRect){0, 0, SCREEN_W, SCREEN_H}, &img);
    video_set_palette(&img.palette);
    snprintf(title, sizeof title, "ppat %d  %dx%d tile  (level %d background)", id, img.width, img.height, id - 127);
    image_free(&img);
}

static void select_sound(int16_t id)
{
    sound_free(&current_sound);
    uint8_t *fb = video_framebuffer();
    memset(fb, 0, SCREEN_W * SCREEN_H);
    video_set_palette(&gray);
    if (sound_load(id, &current_sound) != 0) { snprintf(title, sizeof title, "snd %d: not decodable", id); return; }
    /* Waveform: min/max of the samples under each column. */
    blit_fill(surface_of_screen(), (IRect){0, SCREEN_H / 2, SCREEN_W, SCREEN_H / 2 + 1}, 80);
    for (int x = 0; x < SCREEN_W; x++) {
        uint32_t a = (uint32_t)((uint64_t)current_sound.frames * x / SCREEN_W);
        uint32_t b = (uint32_t)((uint64_t)current_sound.frames * (x + 1) / SCREEN_W);
        int lo = 0, hi = 0;
        for (uint32_t i = a; i < b; i++) {
            if (current_sound.samples[i] < lo) lo = current_sound.samples[i];
            if (current_sound.samples[i] > hi) hi = current_sound.samples[i];
        }
        int y0 = SCREEN_H / 2 - hi * (SCREEN_H / 2 - 20) / 128, y1 = SCREEN_H / 2 - lo * (SCREEN_H / 2 - 20) / 128;
        blit_fill(surface_of_screen(), (IRect){x, y0, x + 1, y1 + 1}, 255);
    }
    snprintf(title, sizeof title, "snd %d  %.2fs at %.0f Hz  (Space plays, M music, 1-6 volume)", id,
             current_sound.frames / current_sound.rate, current_sound.rate);
}

/* ---------- sprite engine test ---------- */

#define FOURCC_LIT(a, b, c, d) (((uint32_t)(a) << 24) | ((uint32_t)(b) << 16) | ((uint32_t)(c) << 8) | (uint32_t)(d))
static Palette game_pal;
static int sheets_ready;
static Layer *layer_play, *layer_xtra, *layer_expl;
static Sprite *player;
static int collisions, fire_held;

static void generic_frame(Sprite *s) /* GenericFrameProc */
{
    if (++s->face > s->frames) s->face = 1;
}

static void slow_frame(Sprite *s) /* every 4th frame, so long sheets are easy to watch */
{
    if (++s->g34 % 4 == 0) generic_frame(s);
}

static void bounce_move(Sprite *s)
{
    IRect a = anim_area();
    s->x += s->dx;
    s->y += s->dy;
    if (s->x < 0 || FIX_INT(s->x) + 16 > a.right - a.left) s->dx = -s->dx;
    if (s->y < 0 || FIX_INT(s->y) + 16 > a.bottom - a.top) s->dy = -s->dy;
}

static void shot_move(Sprite *s)
{
    s->y += s->dy;
    if (FIX_INT(s->y) < -16) { s->dead = 1; anim_hide(s); }
    else if (anim_collision_check(s, layer_xtra)) collisions++;
}

static void player_move(Sprite *s)
{
    int dx, dy;
    input_take_motion(&dx, &dy);
    IRect a = anim_area();
    int x = FIX_INT(s->x) + dx, y = FIX_INT(s->y) + dy;
    if (x < 0) x = 0;
    if (x > a.right - a.left - 24) x = a.right - a.left - 24;
    if (y < 0) y = 0;
    if (y > a.bottom - a.top - 24) y = a.bottom - a.top - 24;
    s->x = FIX(x);
    s->y = FIX(y);
    if (anim_collision_check(s, layer_xtra)) collisions++;
    int fire = input_fire();
    if (fire && !fire_held) {
        Sprite *shot = anim_new_sprite(&sheets[SHEET_SHOT], FOURCC_LIT('s', 'h', 'o', 't'), layer_play);
        if (shot) {
            shot->x = s->x + FIX(10) - FIX(7);
            shot->y = s->y - FIX(12);
            shot->dy = FIX(-8);
            shot->move = shot_move;
        }
    }
    fire_held = fire;
}

static void start_sprites(void)
{
    if (palette_load_clut(128, &game_pal) != 0) { snprintf(title, sizeof title, "clut 128 missing"); return; }
    if (!sheets_ready) {
        if (sheets_load(&game_pal) != 0) { snprintf(title, sizeof title, "some sprite sheets missing"); return; }
        sheets_ready = 1;
    }
    IRect area = {0, 0, 432, 480};
    anim_open(area, 2, &game_pal);
    Image8 bg;
    if (ppat_load(128, &bg) == 0) {
        image_remap(&bg, &game_pal);
        blit_tile(anim_background_surface(), (IRect){0, 0, 432, 480}, &bg);
        image_free(&bg);
    }
    Image8 panel;
    if (pict_load(401, &panel) == 0) {
        image_remap(&panel, &game_pal);
        blit_copy(surface_of_screen(), 432, 0, &panel, (IRect){0, 0, panel.width, panel.height}, 0);
        image_free(&panel);
    }
    video_set_palette(&game_pal);
    layer_play = anim_new_layer(FOURCC_LIT('p', 'l', 'a', 'y'));
    anim_new_layer(FOURCC_LIT('p', 'e', 'd', 'e'));
    anim_new_layer(FOURCC_LIT('s', 'h', 'r', 'm'));
    layer_xtra = anim_new_layer(FOURCC_LIT('x', 't', 'r', 'a'));
    layer_expl = anim_new_layer(FOURCC_LIT('e', 'x', 'p', 'l'));
    /* One of every sheet in a grid, animating. */
    for (int i = 0; i < SHEET_COUNT; i++) {
        Sprite *s = anim_new_sprite(&sheets[i], FOURCC_LIT('d', 'e', 'm', 'o'), layer_expl);
        if (!s) continue;
        s->x = FIX(16 + (i % 6) * 68);
        s->y = FIX(16 + (i / 6) * 52);
        s->frame_proc = slow_frame;
    }
    /* Bouncing coins to collide with. */
    for (int i = 0; i < 10; i++) {
        Sprite *s = anim_new_sprite(&sheets[SHEET_YUMMIE], FOURCC_LIT('c', 'o', 'i', 'n'), layer_xtra);
        if (!s) continue;
        s->x = FIX(30 + i * 37);
        s->y = FIX(250 + (i % 3) * 30);
        s->dx = FIX(1) + i * 9000 * ((i & 1) ? 1 : -1);
        s->dy = FIX(1) - i * 7000;
        s->face = 1 + i * 2;
        s->move = bounce_move;
        s->frame_proc = generic_frame;
    }
    player = anim_new_sprite(&sheets[SHEET_SHOOTER], FOURCC_LIT('s', 'h', 'o', 'o'), layer_play);
    if (player) {
        player->x = FIX(204);
        player->y = FIX(440);
        player->move = player_move;
        player->frame_proc = slow_frame;
    }
    collisions = 0;
    input_capture_mouse(1);
}

static void stop_sprites(void)
{
    anim_close();
    player = NULL;
    layer_play = layer_xtra = layer_expl = NULL;
}

static void enter_mode(int mode)
{
    stop_sprites();
    input_capture_mouse(mode == MODE_INPUT);
    if (mode == MODE_SPRITES) {
        start_sprites();
        return;
    }
    if (mode == MODE_INPUT) {
        video_set_palette(&gray);
        snprintf(title, sizeof title, "Input test: move and fire (Tab = next mode)");
        return;
    }
    int n = res_count(mode_type(mode));
    if (n == 0) { snprintf(title, sizeof title, "%s: none found", MODE_NAMES[mode]); return; }
    int16_t id;
    res_id_at(mode_type(mode), cur[mode], &id);
    if (mode == MODE_PICT) draw_picture(id);
    else if (mode == MODE_PPAT) draw_background(id);
    else select_sound(id);
}

static void draw_input(void)
{
    int dx, dy;
    input_take_motion(&dx, &dy);
    cross_x += dx;
    cross_y += dy;
    if (cross_x < 0) cross_x = 0;
    if (cross_x >= SCREEN_W) cross_x = SCREEN_W - 1;
    if (cross_y < 0) cross_y = 0;
    if (cross_y >= SCREEN_H) cross_y = SCREEN_H - 1;
    Surface s = surface_of_screen();
    uint8_t ink = input_fire() ? 255 : 160;
    blit_fill(s, (IRect){0, 0, SCREEN_W, SCREEN_H}, 20);
    blit_fill(s, (IRect){cross_x - 12, cross_y, cross_x + 13, cross_y + 1}, ink);
    blit_fill(s, (IRect){cross_x, cross_y - 12, cross_x + 1, cross_y + 13}, ink);
    if (input_fire()) blit_fill(s, (IRect){cross_x - 3, cross_y - 3, cross_x + 4, cross_y + 4}, 255);
}

int main(int argc, char **argv)
{
    if (argc < 2) {
        fprintf(stderr, "usage: %s <data-folder> [--dump <out> | --dump-sounds <out>]\n", argv[0]);
        return 2;
    }
    if (open_data(argv[1]) == 0) {
        fprintf(stderr, "no Apeiron data files found in %s (run tools/extract/apeiron_extract.py first)\n", argv[1]);
        return 1;
    }
    if (argc >= 4 && strcmp(argv[2], "--dump") == 0) return dump_images(argv[3]);
    if (argc >= 4 && strcmp(argv[2], "--dump-sounds") == 0) return dump_sounds(argv[3]);

    if (video_init("apeiron-viewer") != 0) {
        fprintf(stderr, "video init failed: %s\n", SDL_GetError());
        return 1;
    }
    if (sound_init(4) != 0) fprintf(stderr, "note: no audio (%s)\n", SDL_GetError());
    input_init();
    for (int i = 0; i < 256; i++) gray.color[i] = (RGB8){(uint8_t)i, (uint8_t)i, (uint8_t)i};
    gray.count = 256;
    sound_load(1000, &music_start);
    sound_load(1001, &music_loop);

    int mode = MODE_PICT;
    /* --snapshot <mode-number> <frames> <out.ppm>: run a mode, save the screen, exit. */
    int snap_frames = -1;
    const char *snap_path = NULL;
    if (argc >= 6 && strcmp(argv[2], "--snapshot") == 0) {
        mode = SDL_atoi(argv[3]) % MODE_COUNT;
        snap_frames = SDL_atoi(argv[4]);
        snap_path = argv[5];
    }
    enter_mode(mode);
    if (snap_path) input_capture_mouse(0);
    uint32_t next_tick = tick_count() + 1;
    while (input_poll()) {
        if (snap_path && snap_frames-- <= 0) {
            int rc = video_save_ppm(snap_path);
            printf("snapshot of %s mode -> %s (%s)\n", MODE_NAMES[mode], snap_path, rc == 0 ? "ok" : "failed");
            goto quit;
        }
        int key;
        while ((key = input_take_key()) != 0) {
            int n = (mode == MODE_INPUT || mode == MODE_SPRITES) ? 0 : res_count(mode_type(mode));
            switch (key) {
            case SDLK_ESCAPE: goto quit;
            case SDLK_TAB: mode = (mode + 1) % MODE_COUNT; enter_mode(mode); break;
            case SDLK_RIGHT: if (n) { cur[mode] = (cur[mode] + 1) % n; enter_mode(mode); } break;
            case SDLK_LEFT: if (n) { cur[mode] = (cur[mode] + n - 1) % n; enter_mode(mode); } break;
            case SDLK_UP: if (mode == MODE_PICT) { clut = clut + 1 >= res_count(FOURCC("clut")) ? -1 : clut + 1; enter_mode(mode); } break;
            case SDLK_DOWN: if (mode == MODE_PICT) { clut = clut - 1 < -1 ? res_count(FOURCC("clut")) - 1 : clut - 1; enter_mode(mode); } break;
            case SDLK_SPACE: case SDLK_RETURN:
                if (mode == MODE_SND) sound_simple_play(&current_sound, 3, 128);
                break;
            case SDLK_M:
                if (mode != MODE_SND) break;
                if (sound_is_playing(music_ref)) { sound_halt(music_ref, NULL); music_ref = 0; }
                else music_ref = sound_play(&music_start, 50, 128, 128, 1.0, &music_loop);
                break;
            case SDLK_H: sound_halt(0, NULL); music_ref = 0; break;
            default:
                if (mode == MODE_SND && key >= SDLK_1 && key <= SDLK_6) {
                    static const int levels[] = {0, 37, 80, 140, 200, 255};
                    sound_set_master(levels[key - SDLK_1]);
                }
                break;
            }
        }
        if (mode == MODE_INPUT) draw_input();
        if (mode == MODE_SPRITES && player) {
            int live = 0;
            for (Layer *l = layer_play; l; l = l->next)
                for (Sprite *s = l->sprites; s; s = s->next) live++;
            snprintf(title, sizeof title, "Sprite engine test: %d sprites, %d collision frames (30 fps)", live, collisions);
        }
        char full[300];
        snprintf(full, sizeof full, "[%s] %s", MODE_NAMES[mode], title);
        video_set_title(full);
        if (mode == MODE_SPRITES && player) {
            anim_animate_frame();
            anim_composite_frame(); /* presents and waits 2 ticks, like the original */
        } else {
            video_present();
            wait_until_tick(next_tick);
        }
        next_tick = tick_count() + 1;
    }
quit:
    stop_sprites();
    sheets_free();
    input_capture_mouse(0);
    sound_shutdown();
    sound_free(&current_sound);
    sound_free(&music_start);
    sound_free(&music_loop);
    video_shutdown();
    res_close_all();
    return 0;
}
