/* An 8-bit indexed screen, like a Mac monitor set to 256 colors.
 *
 * The game draws palette indices into the framebuffer; video_present converts
 * them through the current palette, so palette changes (fades, color cycling)
 * take effect on the next present without redrawing.
 */
#ifndef VIDEO_H
#define VIDEO_H

#include "palette.h"

#include <stdint.h>

#define SCREEN_W 640
#define SCREEN_H 480

int video_init(const char *title);
void video_shutdown(void);

uint8_t *video_framebuffer(void); /* SCREEN_W * SCREEN_H indices */
void video_set_palette(const Palette *pal);
/* The palette last passed to video_set_palette. */
void video_get_palette(Palette *out);
void video_set_title(const char *title);
/* Converts a window position (pixels) to screen coordinates. Returns 1 if
 * the point is on the 640x480 screen. */
int video_window_to_screen(float wx, float wy, int *x, int *y);
/* Switches between the window and the whole screen (F11 or Alt+Enter). */
void video_toggle_fullscreen(void);
void video_present(void);

/* Writes the screen as it would be displayed (framebuffer through the current
 * palette) to a binary PPM file. Returns 0 on success. */
int video_save_ppm(const char *path);

#endif
