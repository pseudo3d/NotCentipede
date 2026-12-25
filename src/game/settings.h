/* The port's own settings, which the original kept in InputSprocket:
 * mouse speed, keyboard and gamepad speed, and the movement and fire keys.
 * Saved as text next to the scores file, separate from the original's
 * 'ApPr' record. */
#ifndef SETTINGS_H
#define SETTINGS_H

#define MOUSE_SPEEDS 7
extern const int mouse_speed_percent[MOUSE_SPEEDS];
#define KEY_SPEED_MIN 2
#define KEY_SPEED_MAX 8

typedef struct {
    int mouse_speed;   /* index into mouse_speed_percent */
    int key_speed;     /* pixels per 60 Hz tick */
    int keys[5];       /* SDL scancodes: left, right, up, down, fire */
} Settings;

extern Settings settings;

void settings_defaults(Settings *s);
void settings_load(void);
void settings_save(void);
/* Hands the settings to the input module. */
void settings_apply(void);
/* Test runs keep changes in memory only. */
void settings_read_only(int on);

#endif
