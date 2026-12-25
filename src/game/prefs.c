#include "prefs.h"
#include "be.h"
#include "resfile.h"
#include "sound.h"

#include <SDL3/SDL.h>
#include <string.h>


static uint8_t rec[PREFS_SIZE];
static int read_only;

void prefs_read_only(int on) { read_only = on; }

static void put16(uint8_t *p, int v) { p[0] = (uint8_t)(v >> 8); p[1] = (uint8_t)v; }
static void put32(uint8_t *p, int32_t v)
{
    p[0] = (uint8_t)(v >> 24); p[1] = (uint8_t)(v >> 16); p[2] = (uint8_t)(v >> 8); p[3] = (uint8_t)v;
}

static char *save_path(void)
{
    char *dir = SDL_GetPrefPath("Ambrosia Software", "Apeiron");
    if (!dir) return NULL;
    char *path = NULL;
    SDL_asprintf(&path, "%sApeiron Scores.appr", dir);
    SDL_free(dir);
    return path;
}
/* GetIndString(out, 131, index): string 1 ("Hector") is the name ClearScores
 * puts in every slot; string 4 ("Fungus Mungus") is a new file's default
 * player name. */
static void str131(uint8_t *out, int index, const char *fallback)
{
    ResData r;
    if (res_get(FOURCC("STR#"), 131, &r) == 0 && r.size >= 2 && be16(r.data) >= index) {
        size_t o = 2;
        for (int i = 1; i < index && o < r.size; i++) o += 1u + r.data[o];
        if (o < r.size && o + 1u + r.data[o] <= r.size) {
            memcpy(out, r.data + o, 1u + r.data[o]);
            return;
        }
    }
    out[0] = (uint8_t)strlen(fallback);
    memcpy(out + 1, fallback, out[0]);
}


static void default_name(uint8_t *out) { str131(out, 1, "Hector"); }

void prefs_clear(void)
{
    for (int i = 0; i < HALL_SIZE; i++) {
        memset(rec + 0x106 + 256 * i, 0, 256);
        default_name(rec + 0x106 + 256 * i);
        put32(rec + 0xB06 + 4 * i, 0);
        put16(rec + 0xB2E + 2 * i, 1);
    }
}

void prefs_load(void)
{
    char *path = save_path();
    size_t n = 0;
    void *saved = path ? SDL_LoadFile(path, &n) : NULL;
    SDL_free(path);
    if (saved && n == PREFS_SIZE) {
        memcpy(rec, saved, PREFS_SIZE);
        SDL_free(saved);
        return;
    }
    SDL_free(saved);
    ResData r;
    if (res_get(FOURCC("ApPr"), 128, &r) == 0 && r.size >= PREFS_SIZE) {
        memcpy(rec, r.data, PREFS_SIZE);
        return;
    }
    memset(rec, 0, sizeof rec);
    default_name(rec);
    put16(rec + 0x100, 3);
    put16(rec + 0x104, 1);
    prefs_clear();
}

void prefs_save(void)
{
    if (read_only) return;
    char *path = save_path();
    if (path && !SDL_SaveFile(path, rec, PREFS_SIZE)) SDL_Log("could not save %s: %s", path, SDL_GetError());
    SDL_free(path);
}

int prefs_volume(void) { int v = be16s(rec + 0x100); return v < 0 ? 0 : v > 5 ? 5 : v; }
void prefs_set_volume(int v) { put16(rec + 0x100, v); }
int prefs_music(void) { return be16s(rec + 0x104) == 1; }
void prefs_set_music(int on) { put16(rec + 0x104, on ? 1 : 0); }

void prefs_apply(void)
{
    static const int level[6] = {0, 0x25, 0x50, 0x8C, 200, 0xFF};
    sound_set_master(level[prefs_volume()]);
}

const uint8_t *prefs_name(int i) { return rec + 0x106 + 256 * i; }
int32_t prefs_score(int i) { return (int32_t)be32(rec + 0xB06 + 4 * i); }
int prefs_wave(int i) { return be16s(rec + 0xB2E + 2 * i); }
const uint8_t *prefs_last_name(void) { return rec; }

/* GameOver: the first slot whose score this one beats. */
int prefs_rank(int32_t score)
{
    for (int i = 0; i < HALL_SIZE; i++)
        if (prefs_score(i) < score) return i;
    return -1;
}

void prefs_insert(int slot, const uint8_t *name, int len, int32_t score, int wave)
{
    if (slot < 0 || slot >= HALL_SIZE) return;
    for (int i = HALL_SIZE - 2; i >= slot; i--) {
        memcpy(rec + 0xB06 + 4 * (i + 1), rec + 0xB06 + 4 * i, 4);
        memcpy(rec + 0xB2E + 2 * (i + 1), rec + 0xB2E + 2 * i, 2);
        memcpy(rec + 0x106 + 256 * (i + 1), rec + 0x106 + 256 * i, 256);
    }
    if (len > 255) len = 255;
    uint8_t *n = rec + 0x106 + 256 * slot;
    memset(n, 0, 256);
    n[0] = (uint8_t)len;
    memcpy(n + 1, name, (size_t)len);
    memcpy(rec, n, 256); /* the name offered next time */
    put32(rec + 0xB06 + 4 * slot, score);
    put16(rec + 0xB2E + 2 * slot, wave);
}
