#include "sheets.h"

SpriteSheet sheets[SHEET_COUNT];
SpriteSheet singles[SINGLE_COUNT];

/* From LoadApeironSprites: CompileSprite(device, pict, frames, rect, stride).
 * rect is SetRect(0, 0, w, h) then OffsetRect(ox, oy). */
static const struct {
    int sheet;
    int16_t pict;
    int frames, w, h, ox, oy, stride;
} TABLE[] = {
    {SHEET_MUSHROOM,    1000, 52,  16, 16, 1, 1, 17},
    {SHEET_PEDE,        1001, 62,  16, 16, 1, 1, 17},
    {SHEET_FLEA,        1004, 8,   16, 16, 1, 1, 17},
    {SHEET_GECKO,       1005, 18,  42, 20, 1, 1, 43},
    {SHEET_SCORPION,    1006, 20,  24, 24, 1, 1, 25},
    {SHEET_SCUM,        1007, 12,  4,  4,  1, 1, 5},
    {SHEET_SHOOTER,     1002, 33,  16, 16, 1, 1, 17},
    {SHEET_SHOT,        1003, 1,   4,  12, 7, 3, 17},
    {SHEET_RICOCHET,    1016, 1,   4,  12, 7, 3, 17},
    {SHEET_POINTS,      1008, 10,  8,  8,  1, 1, 9},
    {SHEET_POINTS_BONUS, 1018, 10,  8,  8,  1, 1, 9},
    {SHEET_BLAST,       1009, 19,  16, 16, 1, 1, 17},
    {SHEET_PEDE_SPLAT,  1011, 16,  16, 16, 1, 1, 17},
    {SHEET_FLEA_SPLAT,  1012, 16,  16, 16, 1, 1, 17},
    {SHEET_YUMMIE,      1013, 28,  16, 16, 1, 1, 17},
    {SHEET_SCORPION_BLAST, 1014, 9,   32, 32, 1, 1, 33},
    {SHEET_FODDER,      1017, 40,  20, 20, 1, 1, 21},
    {SHEET_SHIELD,      1019, 6,   16, 16, 1, 1, 17},
    {SHEET_GECKO_BLAST, 1020, 9,   32, 32, 1, 1, 33},
    {SHEET_MULTIPLIER,  1015, 4,   14, 14, 1, 1, 15},
    {SHEET_FLAK,         1010, 102, 8,  8,  1, 1, 9},
};

int sheets_load(const Palette *pal)
{
    int ok = 0;
    for (size_t i = 0; i < sizeof TABLE / sizeof *TABLE; i++) {
        IRect r = {TABLE[i].ox, TABLE[i].oy, TABLE[i].ox + TABLE[i].w, TABLE[i].oy + TABLE[i].h};
        if (sheet_load(&sheets[TABLE[i].sheet], TABLE[i].pict, TABLE[i].frames, r, TABLE[i].stride, pal) != 0)
            ok = -1;
    }
    for (int i = 0; i < SINGLE_COUNT; i++)
        if (sheet_load_single(&singles[i], (int16_t)(SINGLE_FIRST + i), pal) != 0) ok = -1;
    return ok;
}

void sheets_free(void)
{
    for (int i = 0; i < SHEET_COUNT; i++) sheet_free(&sheets[i]);
    for (int i = 0; i < SINGLE_COUNT; i++) sheet_free(&singles[i]);
}
