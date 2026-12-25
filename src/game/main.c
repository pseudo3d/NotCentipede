/* apeiron: the game.
 *
 * Usage: apeiron [<data-folder>] [--no-intro] [--autoplay] [--test-extras] [--test-powers]
 *                [--snapshot <frames> <out.ppm>] [--screen <name> <out.ppm>]
 *                [--test-gameover] [--screen-snapshot <frames> <out.ppm>]
 *                [--type-while-paused <text>]
 * The data folder holds the files apeiron_extract.py writes from the
 * player's own copy of Apeiron (and, optionally, the Geneva and Chicago
 * fonts from a Mac OS system disk). Without one on the command line, the
 * game looks for a "data" folder next to itself (on macOS, next to the app
 * bundle), then in the user's preferences folder.
 */
#include "anim.h"
#include "game.h"
#include "game_int.h"
#include "input.h"
#include "palette.h"
#include "panel.h"
#include "prefs.h"
#include "screens.h"
#include "settings.h"
#include "pict.h"
#include "resfile.h"
#include "sheets.h"
#include "sound.h"
#include "timing.h"
#include "video.h"

#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>
#include <stdio.h>
#include <string.h>

/* Opened in this order; the last one opened is searched first, so the
 * game's own files come before the optional system fonts. */
static const char *FILES[] = {"Geneva.rsrc", "Chicago.rsrc", "Apeiron.rsrc", "Apeiron_Sprites.rsrc", "Apeiron_Titles.rsrc",
                              "Apeiron_Sounds.rsrc", "Apeiron_Music.rsrc", "Apeiron_Scores.rsrc"};

static Palette game_pal;

static int has_data(const char *dir)
{
    char path[1024];
    SDL_snprintf(path, sizeof path, "%s%sApeiron.rsrc", dir,
                 dir[0] && dir[SDL_strlen(dir) - 1] != '/' && dir[SDL_strlen(dir) - 1] != '\\' ? "/" : "");
    return SDL_GetPathInfo(path, NULL);
}

/* Where the data folder is when none is given: a "data" folder next to the
 * program (on macOS, next to the app bundle, then inside it), then one in
 * the user's preferences folder. Returns an SDL_malloc'd path, or NULL;
 * "tried" lists the places a player would put it. */
static char *find_data(char *tried, size_t tried_size)
{
    const char *base = SDL_GetBasePath();
    char *pref = SDL_GetPrefPath("Ambrosia Software", "Apeiron");
#ifdef __APPLE__
    /* The base path of an app bundle is Apeiron.app/Contents/Resources/. */
    const char *rel[] = {"../../../data", "data", NULL};
#else
    const char *rel[] = {"data", NULL};
#endif
    char *found = NULL;
    tried[0] = 0;
    for (int i = 0; base && rel[i] && !found; i++) {
        char *p = NULL;
        SDL_asprintf(&p, "%s%s", base, rel[i]);
        if (p && has_data(p)) found = p;
        else {
            if (p && i == 0) SDL_snprintf(tried + SDL_strlen(tried), tried_size - SDL_strlen(tried), "  %s\n", p);
            SDL_free(p);
        }
    }
    if (!found && pref) {
        char *p = NULL;
        SDL_asprintf(&p, "%sdata", pref);
        if (p && has_data(p)) found = p;
        else {
            if (p) SDL_snprintf(tried + SDL_strlen(tried), tried_size - SDL_strlen(tried), "  %s\n", p);
            SDL_free(p);
        }
    }
    SDL_free(pref);
    return found;
}

int main(int argc, char **argv)
{
    /* The data folder is the first argument, or found next to the program. */
    char *data_dir = NULL;
    int first_option = 1;
    if (argc >= 2 && SDL_strncmp(argv[1], "--", 2) != 0) {
        data_dir = SDL_strdup(argv[1]);
        first_option = 2;
    } else {
        char tried[2048];
        data_dir = find_data(tried, sizeof tried);
        if (!data_dir) {
            char msg[3072];
            SDL_snprintf(msg, sizeof msg,
                         "Apeiron's game data wasn't found. This port doesn't include it: you extract it from "
                         "your own copy of Apeiron 1.0.3 (see README.txt).\n\n"
                         "Put the extracted files in a folder named \"data\" in one of these places:\n%s\n"
                         "or start the game with the data folder as its first argument.",
                         tried);
            fprintf(stderr, "%s\n", msg);
            SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "Apeiron", msg, NULL);
            return 1;
        }
    }
    int snap_frames = -1, test_powers = 0, intro = 1, test_gameover = 0, screen_frames = -1;
    const char *snap_path = NULL, *screen_name = NULL, *screen_path = NULL, *type_cheat = NULL;
    for (int i = first_option; i < argc; i++) {
        if (strcmp(argv[i], "--autoplay") == 0) game.autoplay = 1;
        else if (strcmp(argv[i], "--test-extras") == 0) game.test_extras = 1;
        else if (strcmp(argv[i], "--test-powers") == 0) test_powers = 1;
        else if (strcmp(argv[i], "--no-intro") == 0) intro = 0;
        else if (strcmp(argv[i], "--test-gameover") == 0) test_gameover = 1;
        else if (strcmp(argv[i], "--type-while-paused") == 0 && i + 1 < argc) type_cheat = argv[++i];
        else if (strcmp(argv[i], "--screen-snapshot") == 0 && i + 2 < argc) {
            screen_frames = SDL_atoi(argv[i + 1]);
            screen_path = argv[i + 2];
            i += 2;
        }
        else if (strcmp(argv[i], "--screen") == 0 && i + 2 < argc) {
            screen_name = argv[i + 1];
            screen_path = argv[i + 2];
            i += 2;
        }
        else if (strcmp(argv[i], "--snapshot") == 0 && i + 2 < argc) {
            snap_frames = SDL_atoi(argv[i + 1]);
            snap_path = argv[i + 2];
            i += 2;
        }
    }
    int opened = 0;
    for (size_t i = 0; i < sizeof FILES / sizeof *FILES; i++) {
        char path[1024];
        snprintf(path, sizeof path, "%s/%s", data_dir, FILES[i]);
        if (res_open(path) == 0) opened += i >= 2;
        else if (i >= 2) fprintf(stderr, "note: could not open %s\n", path);
    }
    if (!opened || palette_load_clut(128, &game_pal) != 0) {
        char msg[1400];
        SDL_snprintf(msg, sizeof msg,
                     "No Apeiron data in %s. Extract it from your own copy of the game first (see README.txt).",
                     data_dir);
        fprintf(stderr, "%s\n", msg);
        SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "Apeiron", msg, NULL);
        return 1;
    }
    SDL_free(data_dir);
    if (video_init("Apeiron") != 0) {
        fprintf(stderr, "video init failed: %s\n", SDL_GetError());
        return 1;
    }
    if (sound_init(4) != 0) fprintf(stderr, "note: no audio (%s)\n", SDL_GetError());
    input_init();
    if (sheets_load(&game_pal) != 0) fprintf(stderr, "note: some sprite sheets are missing\n");
    game_load_sounds();
    if (!game_sound(1000) || !game_sound(1001)) fprintf(stderr, "note: the music (snd 1000/1001) is missing\n");
    if (panel_load(&game_pal) != 0) fprintf(stderr, "note: the panel digits (PICT 1100) are missing\n");
    fast_random_seed(snap_path ? 12345u : (uint32_t)time_ms());

    prefs_load();
    prefs_apply();
    settings_load();
    settings_apply();
    /* Test runs never change the player's saved scores or settings. */
    if (game.autoplay || snap_path || game.test_extras || test_powers || test_gameover || screen_frames > 0 || type_cheat) {
        prefs_read_only(1);
        settings_read_only(1);
    }
    if (screen_frames > 0) screens_snapshot_after(screen_frames, screen_path);
    if (screens_init() != 0) fprintf(stderr, "note: some title-screen resources are missing\n");
    anim_open((IRect){0, 0, 432, 480}, 2, &game_pal);
    game_init_layers(&game_pal);

    if (screen_name) {
        int rc = screens_snapshot(screen_name, screen_path);
        printf("screen %s -> %s (%s)\n", screen_name, screen_path, rc == 0 ? "ok" : "failed");
        snap_path = NULL;
        goto done;
    }
    /* Test runs (--autoplay, --snapshot) go straight into a game. */
    int straight_in = game.autoplay || snap_path || type_cheat;
    if (test_gameover) {
        /* Port testing aid: go straight to game over with a hall-of-fame score. */
        game.score = 120000;
        game.wave = 30;
        screens_game_over();
        intro = 0;
    }
    if (intro && !straight_in) screens_intro();
    while (!screens_quit()) {
        if (!straight_in && screens_title() == TITLE_QUIT) break;
        straight_in = 0;
        screens_begin_game();
        if (test_powers) {
            /* Port testing aid: start with every power-up and a x3 multiplier. */
            game.follow_shots = game.ghost = game.power_shot = game.keep_powers = 1;
            game.shot_delay = 9;
            game.max_shots = 10;
            game.mult_collected = 3;
            game.shield_from = game.frame;
            game.weapons_changed = 1;
        }
        if (type_cheat) {
            /* Port testing aid: type text as if paused, then report. */
            printf("before: lives %d score %d wave %d bonus %d rapid %d follow %d ghost %d keep %d cheated %d\n",
                   game.lives, (int)game.score, game.wave, (int)game.bonus, game.power_shot, game.follow_shots,
                   game.ghost, game.keep_powers, game.cheated);
            for (const char *c = type_cheat; *c; c++) cheat_key((uint8_t)*c);
            printf("after:  lives %d score %d wave %d bonus %d rapid %d follow %d ghost %d keep %d cheated %d\n",
                   game.lives, (int)game.score, game.wave, (int)game.bonus, game.power_shot, game.follow_shots,
                   game.ghost, game.keep_powers, game.cheated);
            game.quit = 1;
            break;
        }
        game.capture_mouse = !snap_path;
        input_capture_mouse(game.capture_mouse);
        int alive;
        while ((alive = input_poll()) != 0 && game_frame()) {
            if (snap_path && --snap_frames <= 0) {
                int rc = video_save_ppm(snap_path);
                printf("snapshot -> %s (%s); wave %d, score %d, lives %d, segments %d\n", snap_path,
                       rc == 0 ? "ok" : "failed", game.wave, (int)game.score, game.lives, game.pede_count);
                game.quit = 1;
                break;
            }
        }
        if (!alive) game.quit = 1;
        input_capture_mouse(0);
        halt_music();
        if (snap_path || game.quit) break;
        screens_game_over();
    }
    if (snap_path && snap_frames > 0)
        printf("game over before the snapshot: wave %d, score %d\n", game.wave, (int)game.score);
done:
    input_capture_mouse(0);
    anim_close();
    screens_free();
    sheets_free();
    panel_free();
    sound_shutdown();
    video_shutdown();
    res_close_all();
    return 0;
}
