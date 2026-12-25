/* Preferences and the hall of fame: the 'ApPr' 128 record from the
 * "Apeiron Scores" file, kept in its original big-endian layout.
 *
 *   +0x000  the last name entered (Pascal string, 256 bytes)
 *   +0x100  sound volume, 0-5          +0x104  music, 0 off / 1 on
 *   +0x106  ten names, 256 bytes each (Pascal strings)
 *   +0xB06  ten scores (32-bit)        +0xB2E  ten waves (16-bit)
 *
 * The port starts from the record in the player's own Scores file and saves
 * changes to its own file in the user's preferences folder, so the extracted
 * data is never written.
 */
#ifndef PREFS_H
#define PREFS_H
#include <stdint.h>

#define PREFS_SIZE 2882
#define HALL_SIZE 10

void prefs_load(void);
void prefs_save(void);
/* Test runs keep changes in memory only. */
void prefs_read_only(int on);

int prefs_volume(void);            /* 0-5 */
void prefs_set_volume(int v);
int prefs_music(void);             /* 0 or 1 */
void prefs_set_music(int on);
/* SetPrefs: apply the volume level to the mixer. */
void prefs_apply(void);

const uint8_t *prefs_name(int i);  /* Pascal string */
int32_t prefs_score(int i);
int prefs_wave(int i);
const uint8_t *prefs_last_name(void);
/* The hall-of-fame slot this score earns, or -1. */
int prefs_rank(int32_t score);
/* EnterHighScore: shift the lower entries down and store this one. */
void prefs_insert(int slot, const uint8_t *name, int len, int32_t score, int wave);
/* ClearScores. */
void prefs_clear(void);

#endif
