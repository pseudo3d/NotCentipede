/* Apeiron's game logic, ported from the PowerPC code.
 *
 * Globals keep the original's meaning; each notes its address (TOC
 * 0x1001C580 + offset) so it can be found in the normalized decompile.
 * Functions are named after the originals (StartLevel -> start_level).
 */
#ifndef GAME_H
#define GAME_H

#include "anim.h"
#include "sound.h"

#include <stdint.h>

enum { GRID_COLS = 27, GRID_ROWS = 30 };

/* Sound effects by 'snd ' ID, as LoadApeironSounds loads them. */
enum {
    SND_SHROOM_HIT = 129,   /* G_dc00 */
    SND_PEDE_HIT = 130,     /* G_dc04 */
    SND_POP = 131,          /* G_dc24: uproot hop; CountOffShrooms per restored mushroom */
    SND_SHOT = 133,         /* G_dbfc */
    SND_YUMMIE_APPEAR = 134,/* G_dc1c */
    SND_EXTRA_LIFE = 135,   /* G_dc18 */
    SND_FLEA_HIT = 138,     /* G_dc0c */
    SND_FLEA_KILL = 137,    /* G_dc10 (0x89) */
    SND_SCORPION_KILL = 146,/* G_dc30 */
    SND_UPROOT = 149,       /* G_dc3c */
    SND_MULT = 151,         /* G_dc40 */
    SND_RICOCHET = 155,     /* G_dc50 */
    SND_YUMMIE_HIT = 157,   /* G_dc58 */
    SND_FODDER = 162,       /* G_dc6c */
    SND_GECKO_KILL = 163,   /* G_dc70 */
    SND_PSYCH = 166,        /* G_dc7c */
    SND_SHOT_POWERED = 167, /* G_dc80 */
    SND_DEATH = 132,        /* G_dc14 */
    SND_SIDE_FEED = 152,    /* G_dc44 */
    SND_MULT_BONUS = 154,   /* G_dc4c */
    SND_TALLY_DONE = 156,   /* G_dc54 */
    SND_TALLY_TICK = 159,   /* G_dc60 */
    SND_POISON = 169,       /* G_dc88: a head eats a poison mushroom */
    SND_POWER_UP = 136,     /* G_dc20: a yummie collected */
    SND_FLEA_COMING = 140,  /* G_dc08 */
    SND_MUNCH_1 = 141,      /* G_dc28: the scorpion eats a mushroom */
    SND_MUNCH_2 = 142,      /* G_dc2c */
    SND_SCORPION_COMING = 147, /* G_dc34 */
    SND_GONE = 148,         /* G_dc38: something leaves or runs out */
    SND_PSYCH_APPEARS = 153,/* G_dc48 */
    SND_BOUNCE = 158,       /* G_dc5c */
    SND_FLEA_PLANT = 160,   /* G_dc64: a mushroom planted or poisoned */
    SND_FODDER_APPEARS = 161, /* G_dc68 */
    SND_ROOT_KILL = 164,    /* G_dc74 */
    SND_GECKO_COMING = 165, /* G_dc78 */
    SND_SHIELD_ENDING = 168,/* G_dc84 */
    SND_PAUSE = 139,        /* PauseGame loads snd 0x8b */
    SND_LEVEL_END = 0x90,   /* CountOffShrooms(0x90): wave cleared */
    SND_DEATH_END = 0x91,   /* CountOffShrooms(0x91): after losing a life */
};

typedef struct {
    int16_t wave;          /* G_da2c */
    uint8_t running;       /* G_da30 */
    uint8_t shooter_moved; /* G_da3f: set by the shooter's move proc, enables hit checks */
    int16_t multiplier;    /* G_da64: score multiplier (10 while psychedelic) */
    int32_t score;         /* G_da68 */
    int32_t shown_score;   /* G_da6c: counts up toward score */
    int16_t shown_lives;   /* G_da72 */
    int16_t shown_wave;    /* G_da2e */
    int16_t shown_bonus;   /* G_db0c */
    int16_t lives;         /* G_da70 */
    uint8_t dying;         /* G_da74: player hit, waiting to restart */
    int32_t died_at;       /* G_da78 */
    Sprite *shroom[GRID_COLS][GRID_ROWS]; /* G_da7c */
    Sprite *pede[GRID_COLS][GRID_ROWS];   /* G_da80 */
    int16_t pede_speed;    /* G_da84: 3 on even waves, 5 on odd */
    int16_t pede_count;    /* G_da86: live centipede segments; 0 ends the wave */
    int16_t low_shrooms;   /* G_da88: mushrooms in rows 18 and below */
    int16_t shroom_color;  /* G_da8a: (wave - 1) mod 11 */
    int16_t background;    /* G_da8c: ppat 128 + this */
    int32_t frame;         /* G_da90: game frame counter */
    int16_t shots;         /* G_daa4: shots in flight */
    int16_t max_shots;     /* G_daa6 */
    int32_t last_shot;     /* G_daa8 */
    int32_t shot_delay;    /* G_daac */
    int32_t bonus;         /* G_db08: counts down 10 every 20 frames */
    int32_t bonus_tick;    /* G_db10 */
    uint8_t tallying;      /* G_daca: wave over, bonus being counted */
    int16_t mult_collected;/* G_dac8: multiplier power-up collected this wave */
    uint8_t side_feed;     /* G_da9c: a head reached the bottom; heads enter from the sides */
    int32_t side_feed_at;  /* G_daa0 */
    int32_t side_feed_delay; /* G_da98: frames between side heads, shrinking */
    uint8_t keep_powers;   /* G_db25: power-ups survive the next death */
    uint8_t weapons_changed; /* G_db20: redraw the power-up display */
    int32_t shield_from;   /* G_db1c */
    uint32_t shield_warning;
    Sprite *shield;        /* G_dc94 */
    int16_t fleas;         /* G_dab2: fleas alive */
    int16_t flea_points;   /* G_dab0: 200, doubling per flea killed */
    int16_t flea_threshold;/* G_dab4: fleas come when fewer low mushrooms than this */
    int32_t next_flea_at;  /* G_dab8 */
    int16_t scorpion_top;  /* G_dad0: highest row the scorpion walks */
    int32_t scorpion_at;   /* G_dacc */
    uint32_t scorpion_warning;
    int32_t gecko_at;      /* G_dabc */
    int32_t psych_at;      /* G_db04 */
    int32_t mult_at;       /* G_dac4 */
    int32_t fodder_at;     /* G_dac0 */
    Sprite *gecko, *scorpion; /* G_dc90, G_dc8c */
    uint8_t psychedelic;   /* G_da52: palette cycling, multiplier 10 */
    int16_t psych_phase;   /* G_da50 */
    int32_t psych_from;    /* G_da54 */
    int32_t psych_step_at; /* G_da58 */
    uint8_t flash;         /* G_da53: red flash after a death */
    int32_t flash_at;      /* G_da5c */
    Palette psych_pal[3];  /* G_da40..da48: clut 128 with its channels rotated */
    Palette red_pal;       /* G_da4c: everything mapped to red */
    uint8_t music;         /* G_da60: music preference */
    uint32_t music_ref;
    int32_t next_life_at;  /* G_dae8: last multiple of 20000 that gave a life */
    uint8_t follow_shots;  /* G_db21: shots track the shooter's x (power-up) */
    uint8_t ghost;         /* G_db22: shooter passes through mushrooms (power-up) */
    uint8_t power_shot;    /* G_db23 */
    uint8_t shielded;      /* G_db24 */
    int16_t input_h, input_v; /* G_dd64, G_dd66: accumulated motion */
    uint8_t fire;          /* G_dd68 */
    int16_t shooter_face;  /* G_db18 */
    IRect shooter_bounds;  /* G_db2c (top, left, bottom, right) */
    Sprite *shooter;       /* G_dc98 */
    Layer *play, *pede_layer, *shrm, *xtra, *expl; /* G_db4c, db48, db44, db50, db54 */
    const Palette *palette; /* G_dcb0: clut 128 */
    uint8_t autoplay;       /* port addition: scripted input for testing */
    uint8_t quit;           /* port addition: the window was closed */
    uint8_t aborted;        /* port addition: Escape ended the game */
    uint8_t capture_mouse;  /* port addition: the game holds the mouse (not in snapshot runs) */
    uint8_t p_was_down;
    uint8_t cheated;        /* G_da3e: a cheat code was used; no hall of fame */
    uint8_t cheat_buf[10];  /* G_dd14: the last ten keys typed while paused, newest first */
    uint8_t title_changed;  /* the window title needs redrawing (after a pause) */
    uint8_t test_extras;    /* port addition: spawn the timed creatures early, for testing */
} Game;

extern Game game;

/* Loads the game's sounds. Call once after the resource files are open. */
int game_load_sounds(void);
const Sound *game_sound(int16_t id);
void game_play(int16_t id, int priority);

/* FastRandom(n): 0 .. n-1. */
int fast_random(int n);
void fast_random_seed(uint32_t seed);

/* After anim_open: creates the layers. pal is the game palette (clut 128). */
void game_init_layers(const Palette *pal);
void new_game(void);
void start_level(void);
/* Stops the music (HaltMusic). */
void halt_music(void);
/* One pass of GameLoop. Returns 0 when the game has ended. */
int game_frame(void);

void plant_shroom(int col, int row);
void pluck_shroom(int col, int row);
/* CreateExplosion: play an explosion sheet over a sprite. */
void create_explosion(const Sprite *at, int sheet);

#endif
