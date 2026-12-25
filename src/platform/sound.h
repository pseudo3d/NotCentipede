/* Sampled sound and the game's mixer.
 *
 * Mirrors Apeiron's own mixer ("ST_" routines): up to 16 voices kept in
 * priority order, of which only the first few are audible; each voice has a
 * left and right volume (0-128) and can chain to a next sound when it ends,
 * which is how music goes from its intro into an endless loop.
 */
#ifndef SOUND_H
#define SOUND_H

#include <stdint.h>

#define SOUND_MAX_VOICES 16
#define SOUND_OUTPUT_RATE 22254.545 /* the classic Mac's native rate */

typedef struct {
    int8_t *samples;   /* signed 8-bit mono */
    uint32_t frames;
    double rate;       /* samples per second */
    int16_t id;
} Sound;

/* Opens the audio device. audible_voices is how many voices are mixed (the
 * original used 4). Returns 0 on success; on failure, play calls do nothing. */
int sound_init(int audible_voices);
void sound_shutdown(void);

/* Loads a 'snd ' resource (8-bit sampled sound) from the open chain. */
int sound_load(int16_t id, Sound *out);
void sound_free(Sound *s);

/* Starts a sound. priority: higher wins a voice. volume_l/r: 0-128.
 * rate: playback speed, 1.0 = normal. next: played when this one ends, and
 * then repeated forever (NULL for none). Returns a reference for sound_halt,
 * or 0 if no voice was free for this priority. */
uint32_t sound_play(const Sound *s, int priority, int volume_l, int volume_r, double rate, const Sound *next);

/* Shorthand for the game's ST_SimplePlay: same volume on both sides. */
uint32_t sound_simple_play(const Sound *s, int priority, int volume);

/* Stops the voice with this reference, every voice playing this sound
 * (pass the sound with ref 0), or everything (both 0/NULL). */
void sound_halt(uint32_t ref, const Sound *s);

int sound_is_playing(uint32_t ref);

/* Master volume, 0-255 (the game's preference levels map to 0,37,80,140,200,255). */
void sound_set_master(int volume);

#endif
