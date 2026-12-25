/* The game's sprite sheets, as LoadApeironSprites compiles them.
 *
 * Names come from looking at each sheet; ones marked "provisional" are
 * guesses to confirm when the game logic that uses them is ported.
 */
#ifndef SHEETS_H
#define SHEETS_H

#include "anim.h"

enum {
    /* Order follows LoadApeironSprites; the global each sheet is stored in
     * (and so where the game uses it) is noted. */
    SHEET_MUSHROOM,       /* PICT 1000 G_db58: 13 colors x 4 damage states */
    SHEET_PEDE,           /* PICT 1001 G_db5c: centipede heads and body */
    SHEET_FLEA,           /* PICT 1004 G_db68: 'flea' (CreateFlea) */
    SHEET_GECKO,          /* PICT 1005 G_db6c: 'geck' */
    SHEET_SCORPION,       /* PICT 1006 G_db70: 'scor' */
    SHEET_SCUM,           /* PICT 1007 G_db74: splash particles (CreateScumSplash) */
    SHEET_SHOOTER,        /* PICT 1002 G_db60: the player, 'shtr' */
    SHEET_SHOT,           /* PICT 1003 G_db64: 'shot' */
    SHEET_RICOCHET,       /* PICT 1016 G_db9c: ricochet (CreateRicochet) */
    SHEET_POINTS,         /* PICT 1008 G_db78: floating score digits (CreatePoints) */
    SHEET_POINTS_BONUS,   /* PICT 1018 G_db7c: bonus digits (CreateBonusPoints, provisional) */
    SHEET_BLAST,          /* PICT 1009 G_db80: player and fodder explosion */
    SHEET_PEDE_SPLAT,     /* PICT 1011 G_db88: centipede segment explosion */
    SHEET_FLEA_SPLAT,     /* PICT 1012 G_db8c: flea explosion */
    SHEET_YUMMIE,         /* PICT 1013 G_db90: 'yumy' power-up */
    SHEET_SCORPION_BLAST, /* PICT 1014 G_db94 */
    SHEET_FODDER,         /* PICT 1017 G_dba0: 'fodr' (CreateFodder) */
    SHEET_SHIELD,         /* PICT 1019 G_dba4: 'shel' */
    SHEET_GECKO_BLAST,    /* PICT 1020 G_dba8 */
    SHEET_MULTIPLIER,     /* PICT 1015 G_db98: x2 to x5 */
    SHEET_FLAK,           /* PICT 1010 G_db84: debris when the player dies, 16 kinds x 6 frames */
    SHEET_COUNT
};

/* Single-picture sheets (CompileSingleDraw), PICT 1101-1107. */
enum { SINGLE_FIRST = 1101, SINGLE_COUNT = 7 };

extern SpriteSheet sheets[SHEET_COUNT];
extern SpriteSheet singles[SINGLE_COUNT];

/* Loads every sheet remapped to pal (the game palette, clut 128).
 * Returns 0, or -1 if any sheet is missing. */
int sheets_load(const Palette *pal);
void sheets_free(void);

#endif
