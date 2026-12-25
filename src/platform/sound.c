#include "sound.h"
#include "be.h"
#include "resfile.h"

#include <SDL3/SDL.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    const Sound *sound;
    const Sound *next;
    uint32_t ref;
    uint64_t pos;  /* 32.32 fixed-point frame position */
    uint64_t step; /* 32.32 frames per output frame */
    double rate;
    int priority;
    int vol_l, vol_r;
} Voice;

static SDL_AudioStream *stream;
static Voice voices[SOUND_MAX_VOICES];
static int nvoices;
static int audible = 4;
static int master = 255;
static uint32_t next_ref = 1;

static uint64_t step_for(const Sound *s, double rate)
{
    return (uint64_t)(s->rate / SOUND_OUTPUT_RATE * rate * 4294967296.0);
}

static void remove_voice(int i)
{
    memmove(&voices[i], &voices[i + 1], (size_t)(nvoices - i - 1) * sizeof *voices);
    nvoices--;
    memset(&voices[nvoices], 0, sizeof *voices);
}

/* Mixes n stereo frames. Called with the stream lock held. */
static void mix(int16_t *out, int n)
{
    for (int f = 0; f < n; f++) {
        int l = 0, r = 0;
        for (int i = 0; i < nvoices; i++) {
            Voice *v = &voices[i];
            uint32_t idx = (uint32_t)(v->pos >> 32);
            if (idx >= v->sound->frames) {
                if (!v->next) { remove_voice(i--); continue; }
                v->sound = v->next;  /* chain into the loop and keep repeating it */
                v->pos = 0;
                v->step = step_for(v->sound, v->rate);
                idx = 0;
                if (v->sound->frames == 0) { remove_voice(i--); continue; }
            }
            if (i < audible) {
                int s = v->sound->samples[idx];
                l += s * v->vol_l;
                r += s * v->vol_r;
            }
            v->pos += v->step;
        }
        /* The original summed (sample * vol) >> 7 per voice and clipped to 8 bits;
         * scaling that sum to 16 bits keeps the same level and clipping point. */
        l = l * 2 * master / 255;
        r = r * 2 * master / 255;
        out[2 * f] = (int16_t)(l > 32767 ? 32767 : l < -32768 ? -32768 : l);
        out[2 * f + 1] = (int16_t)(r > 32767 ? 32767 : r < -32768 ? -32768 : r);
    }
}

static void SDLCALL feed(void *userdata, SDL_AudioStream *s, int additional, int total)
{
    (void)userdata;
    (void)total;
    int16_t buf[2 * 512];
    while (additional > 0) {
        int frames = additional / 4;
        if (frames > 512) frames = 512;
        if (frames <= 0) frames = 1;
        mix(buf, frames);
        SDL_PutAudioStreamData(s, buf, frames * 4);
        additional -= frames * 4;
    }
}

int sound_init(int audible_voices)
{
    audible = audible_voices < 1 ? 1 : audible_voices > SOUND_MAX_VOICES ? SOUND_MAX_VOICES : audible_voices;
    if (!SDL_InitSubSystem(SDL_INIT_AUDIO)) return -1;
    SDL_AudioSpec spec = {SDL_AUDIO_S16, 2, 22254};
    stream = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec, feed, NULL);
    if (!stream) return -1;
    SDL_ResumeAudioStreamDevice(stream);
    return 0;
}

void sound_shutdown(void)
{
    if (stream) SDL_DestroyAudioStream(stream);
    stream = NULL;
    nvoices = 0;
}

int sound_load(int16_t id, Sound *out)
{
    memset(out, 0, sizeof *out);
    ResData r;
    if (res_get(FOURCC("snd "), id, &r) != 0 || r.size < 6) return -1;
    const uint8_t *d = r.data;
    uint32_t o;
    uint16_t format = be16(d);
    if (format == 1) o = 4 + 6u * be16(d + 2);
    else if (format == 2) o = 4;
    else return -1;
    if (o + 2 > r.size) return -1;
    int ncmd = be16(d + o);
    uint32_t hdr = 0;
    for (int i = 0; i < ncmd; i++) {
        if (o + 2 + 8u * (i + 1) > r.size) return -1;
        const uint8_t *c = d + o + 2 + 8 * i;
        uint16_t cmd = be16(c) & 0x7FFF;
        if (cmd == 0x50 || cmd == 0x51) hdr = be32(c + 4); /* soundCmd / bufferCmd */
    }
    if (!hdr || hdr + 22 > r.size) return -1;
    const uint8_t *h = d + hdr;
    if (h[20] != 0x00) return -1; /* only the standard 8-bit header (all Apeiron uses) */
    uint32_t frames = be32(h + 4);
    if (frames > r.size - hdr - 22) frames = r.size - hdr - 22;
    out->samples = malloc(frames ? frames : 1);
    if (!out->samples) return -1;
    for (uint32_t i = 0; i < frames; i++) out->samples[i] = (int8_t)(h[22 + i] - 0x80);
    out->frames = frames;
    out->rate = be32(h + 8) / 65536.0;
    out->id = id;
    return 0;
}

void sound_free(Sound *s)
{
    free(s->samples);
    memset(s, 0, sizeof *s);
}

uint32_t sound_play(const Sound *s, int priority, int volume_l, int volume_r, double rate, const Sound *next)
{
    if (!stream || !s || !s->samples) return 0;
    if (priority < 1) priority = 1;
    if (volume_l > 128) volume_l = 128;
    if (volume_r > 128) volume_r = 128;
    if (volume_l < 0) volume_l = 0;
    if (volume_r < 0) volume_r = 0;
    uint32_t ref = 0;
    SDL_LockAudioStream(stream);
    /* Same placement rule as ST_PlaySound: before the first voice this one
     * outranks by priority, then by combined volume. */
    int slot = 0;
    while (slot < nvoices &&
           (priority < voices[slot].priority ||
            volume_l + volume_r < voices[slot].vol_l + voices[slot].vol_r))
        slot++;
    if (slot < SOUND_MAX_VOICES) {
        int keep = nvoices < SOUND_MAX_VOICES ? nvoices : SOUND_MAX_VOICES - 1;
        memmove(&voices[slot + 1], &voices[slot], (size_t)(keep - slot) * sizeof *voices);
        nvoices = keep + 1;
        ref = next_ref++;
        if (next_ref == 0) next_ref = 1;
        voices[slot] = (Voice){s, next, ref, 0, step_for(s, rate), rate, priority, volume_l, volume_r};
    }
    SDL_UnlockAudioStream(stream);
    return ref;
}

uint32_t sound_simple_play(const Sound *s, int priority, int volume)
{
    return sound_play(s, priority, volume, volume, 1.0, NULL);
}

void sound_halt(uint32_t ref, const Sound *s)
{
    if (!stream) return;
    SDL_LockAudioStream(stream);
    for (int i = 0; i < nvoices; i++)
        if ((ref == 0 && s == NULL) || (ref && voices[i].ref == ref) ||
            (s && (voices[i].sound == s || voices[i].next == s)))
            remove_voice(i--);
    SDL_UnlockAudioStream(stream);
}

int sound_is_playing(uint32_t ref)
{
    int found = 0;
    if (!stream || !ref) return 0;
    SDL_LockAudioStream(stream);
    for (int i = 0; i < nvoices; i++)
        if (voices[i].ref == ref) found = 1;
    SDL_UnlockAudioStream(stream);
    return found;
}

void sound_set_master(int volume)
{
    if (!stream) { master = volume; return; }
    SDL_LockAudioStream(stream);
    master = volume < 0 ? 0 : volume > 255 ? 255 : volume;
    SDL_UnlockAudioStream(stream);
}
