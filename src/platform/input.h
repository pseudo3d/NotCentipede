/* Input: what the game got from InputSprocket, GetKeys and the event queue.
 *
 * The original reads two relative axes and a fire button and adds the axes to
 * the ship's position, so the mouse acts like a trackball. Here the mouse
 * (in relative mode while captured), the keyboard (arrows/WASD) and a gamepad
 * (left stick / d-pad) all feed the same axes.
 */
#ifndef INPUT_H
#define INPUT_H

#include <stdint.h>

/* Mac virtual key codes used with input_key_down (GetKeys bit numbers). */
enum {
    MACKEY_A = 0x00, MACKEY_S = 0x01, MACKEY_D = 0x02, MACKEY_P = 0x23, MACKEY_Q = 0x0C,
    MACKEY_RETURN = 0x24, MACKEY_TAB = 0x30, MACKEY_SPACE = 0x31, MACKEY_DELETE = 0x33,
    MACKEY_ESCAPE = 0x35, MACKEY_COMMAND = 0x37, MACKEY_SHIFT = 0x38, MACKEY_CAPSLOCK = 0x39,
    MACKEY_OPTION = 0x3A, MACKEY_CONTROL = 0x3B,
    MACKEY_LEFT = 0x7B, MACKEY_RIGHT = 0x7C, MACKEY_DOWN = 0x7D, MACKEY_UP = 0x7E
};

/* The actions whose keys the player can choose (the Controls screen). */
enum { INPUT_LEFT, INPUT_RIGHT, INPUT_UP, INPUT_DOWN, INPUT_FIRE, INPUT_ACTIONS };

int input_init(void);

/* Processes pending events. Returns 0 when the user asked to quit. */
int input_poll(void);

/* Relative motion since the last call, in pixels (mouse) or a per-frame speed
 * (keyboard, gamepad). Positive x is right, positive y is down. */
void input_take_motion(int *dx, int *dy);

int input_fire(void);

/* Like IsPressed(keycode) in the original: is this Mac key held now? */
int input_key_down(int mac_keycode);
int input_caps_lock(void);

/* Next key typed since the last call as an SDL keycode, or 0. */
int input_take_key(void);

/* Captures the mouse (hidden, relative) for gameplay, or releases it. */
void input_capture_mouse(int on);

/* Speed for keyboard and gamepad movement, in pixels per 60 Hz tick. */
void input_set_digital_speed(int pixels_per_tick);
int input_digital_speed(void);
/* Scales mouse movement (1.0 = one pixel per pixel moved). */
void input_set_mouse_speed(float factor);
/* The SDL scancode for an action; the arrow keys, the mouse button and the
 * gamepad work whatever the bindings are. Defaults: A, D, W, S, Space. */
void input_set_binding(int action, int scancode);
int input_binding(int action);
int input_shift_down(void);

/* The pointer, in screen coordinates, while the mouse is not captured. */
void input_mouse(int *x, int *y);
int input_mouse_button(void);
/* The last mouse-button press since the last call, if any. */
int input_take_click(int *x, int *y);
/* Forgets queued keys, clicks and text (FlushEvents). */
void input_flush(void);
/* Starts or stops text entry (the high-score name). */
void input_text(int on);
/* Typed text since the last call, in Mac Roman. Returns the byte count. */
int input_take_text(uint8_t *out, int max);

#endif
