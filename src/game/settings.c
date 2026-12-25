#include "settings.h"
#include "input.h"

#include <SDL3/SDL.h>
#include <string.h>

const int mouse_speed_percent[MOUSE_SPEEDS] = {50, 75, 100, 125, 150, 200, 300};
Settings settings;
static int read_only;

static const char *KEY_NAMES[5] = {"left", "right", "up", "down", "fire"};

void settings_read_only(int on) { read_only = on; }

void settings_defaults(Settings *s)
{
    s->mouse_speed = 2; /* 100% */
    s->key_speed = 4;
    s->keys[INPUT_LEFT] = SDL_SCANCODE_A;
    s->keys[INPUT_RIGHT] = SDL_SCANCODE_D;
    s->keys[INPUT_UP] = SDL_SCANCODE_W;
    s->keys[INPUT_DOWN] = SDL_SCANCODE_S;
    s->keys[INPUT_FIRE] = SDL_SCANCODE_SPACE;
}

static char *path(void)
{
    char *dir = SDL_GetPrefPath("Ambrosia Software", "Apeiron");
    if (!dir) return NULL;
    char *p = NULL;
    SDL_asprintf(&p, "%sApeiron Port Settings.txt", dir);
    SDL_free(dir);
    return p;
}

void settings_load(void)
{
    settings_defaults(&settings);
    char *p = path();
    size_t n = 0;
    char *text = p ? SDL_LoadFile(p, &n) : NULL;
    SDL_free(p);
    if (!text) return;
    char *save = NULL;
    for (char *line = SDL_strtok_r(text, "\r\n", &save); line; line = SDL_strtok_r(NULL, "\r\n", &save)) {
        char *eq = SDL_strchr(line, '=');
        if (!eq) continue;
        *eq = 0;
        const char *k = line, *v = eq + 1;
        if (SDL_strcmp(k, "mouse_speed") == 0) {
            int pct = SDL_atoi(v);
            for (int i = 0; i < MOUSE_SPEEDS; i++)
                if (mouse_speed_percent[i] == pct) settings.mouse_speed = i;
        } else if (SDL_strcmp(k, "key_speed") == 0) {
            int sp = SDL_atoi(v);
            if (sp >= KEY_SPEED_MIN && sp <= KEY_SPEED_MAX) settings.key_speed = sp;
        } else {
            for (int i = 0; i < 5; i++)
                if (SDL_strcmp(k, KEY_NAMES[i]) == 0) {
                    SDL_Scancode sc = SDL_GetScancodeFromName(v);
                    if (sc != SDL_SCANCODE_UNKNOWN) settings.keys[i] = sc;
                }
        }
    }
    SDL_free(text);
}

void settings_save(void)
{
    if (read_only) return;
    char *p = path();
    if (!p) return;
    char buf[512];
    int len = SDL_snprintf(buf, sizeof buf, "mouse_speed=%d\nkey_speed=%d\n", mouse_speed_percent[settings.mouse_speed],
                           settings.key_speed);
    for (int i = 0; i < 5 && len < (int)sizeof buf; i++)
        len += SDL_snprintf(buf + len, sizeof buf - len, "%s=%s\n", KEY_NAMES[i],
                            SDL_GetScancodeName((SDL_Scancode)settings.keys[i]));
    if (!SDL_SaveFile(p, buf, (size_t)len)) SDL_Log("could not save %s: %s", p, SDL_GetError());
    SDL_free(p);
}

void settings_apply(void)
{
    input_set_mouse_speed(mouse_speed_percent[settings.mouse_speed] / 100.0f);
    input_set_digital_speed(settings.key_speed);
    for (int i = 0; i < 5; i++) input_set_binding(i, settings.keys[i]);
}
