#include "input.h"
#include "video.h"
#include "timing.h"

#include <SDL3/SDL.h>
#include <math.h>

static SDL_Gamepad *pad;
static float mouse_dx, mouse_dy;
static int mouse_button;
static int captured;
static int speed = 4;
static float mouse_speed = 1.0f, carry_x, carry_y;
static SDL_Scancode binding[INPUT_ACTIONS] = {SDL_SCANCODE_A, SDL_SCANCODE_D, SDL_SCANCODE_W, SDL_SCANCODE_S,
                                              SDL_SCANCODE_SPACE};
static uint32_t last_motion_tick;
static int key_queue[16];
static int key_head, key_tail;
static int mouse_x, mouse_y;
static int click_pending, click_x, click_y;
static char text_buf[64];
static size_t text_len;

/* SDL scancode -> Mac virtual key code, for the keys a Mac keyboard has. */
static int mac_key_for(SDL_Scancode sc)
{
    static const struct { SDL_Scancode sc; int mac; } map[] = {
        {SDL_SCANCODE_A, 0x00}, {SDL_SCANCODE_S, 0x01}, {SDL_SCANCODE_D, 0x02}, {SDL_SCANCODE_F, 0x03},
        {SDL_SCANCODE_H, 0x04}, {SDL_SCANCODE_G, 0x05}, {SDL_SCANCODE_Z, 0x06}, {SDL_SCANCODE_X, 0x07},
        {SDL_SCANCODE_C, 0x08}, {SDL_SCANCODE_V, 0x09}, {SDL_SCANCODE_B, 0x0B}, {SDL_SCANCODE_Q, 0x0C},
        {SDL_SCANCODE_W, 0x0D}, {SDL_SCANCODE_E, 0x0E}, {SDL_SCANCODE_R, 0x0F}, {SDL_SCANCODE_Y, 0x10},
        {SDL_SCANCODE_T, 0x11}, {SDL_SCANCODE_1, 0x12}, {SDL_SCANCODE_2, 0x13}, {SDL_SCANCODE_3, 0x14},
        {SDL_SCANCODE_4, 0x15}, {SDL_SCANCODE_6, 0x16}, {SDL_SCANCODE_5, 0x17}, {SDL_SCANCODE_EQUALS, 0x18},
        {SDL_SCANCODE_9, 0x19}, {SDL_SCANCODE_7, 0x1A}, {SDL_SCANCODE_MINUS, 0x1B}, {SDL_SCANCODE_8, 0x1C},
        {SDL_SCANCODE_0, 0x1D}, {SDL_SCANCODE_RIGHTBRACKET, 0x1E}, {SDL_SCANCODE_O, 0x1F},
        {SDL_SCANCODE_U, 0x20}, {SDL_SCANCODE_LEFTBRACKET, 0x21}, {SDL_SCANCODE_I, 0x22},
        {SDL_SCANCODE_P, 0x23}, {SDL_SCANCODE_RETURN, 0x24}, {SDL_SCANCODE_L, 0x25}, {SDL_SCANCODE_J, 0x26},
        {SDL_SCANCODE_APOSTROPHE, 0x27}, {SDL_SCANCODE_K, 0x28}, {SDL_SCANCODE_SEMICOLON, 0x29},
        {SDL_SCANCODE_BACKSLASH, 0x2A}, {SDL_SCANCODE_COMMA, 0x2B}, {SDL_SCANCODE_SLASH, 0x2C},
        {SDL_SCANCODE_N, 0x2D}, {SDL_SCANCODE_M, 0x2E}, {SDL_SCANCODE_PERIOD, 0x2F},
        {SDL_SCANCODE_TAB, 0x30}, {SDL_SCANCODE_SPACE, 0x31}, {SDL_SCANCODE_GRAVE, 0x32},
        {SDL_SCANCODE_BACKSPACE, 0x33}, {SDL_SCANCODE_ESCAPE, 0x35},
        {SDL_SCANCODE_LGUI, 0x37}, {SDL_SCANCODE_RGUI, 0x37}, {SDL_SCANCODE_LCTRL, 0x37}, /* Ctrl acts as Command */
        {SDL_SCANCODE_LSHIFT, 0x38}, {SDL_SCANCODE_RSHIFT, 0x38}, {SDL_SCANCODE_CAPSLOCK, 0x39},
        {SDL_SCANCODE_LALT, 0x3A}, {SDL_SCANCODE_RALT, 0x3A}, {SDL_SCANCODE_RCTRL, 0x3B},
        {SDL_SCANCODE_F1, 0x7A}, {SDL_SCANCODE_F2, 0x78}, {SDL_SCANCODE_F3, 0x63}, {SDL_SCANCODE_F4, 0x76},
        {SDL_SCANCODE_F5, 0x60}, {SDL_SCANCODE_F6, 0x61}, {SDL_SCANCODE_F7, 0x62}, {SDL_SCANCODE_F8, 0x64},
        {SDL_SCANCODE_F9, 0x65}, {SDL_SCANCODE_F10, 0x6D}, {SDL_SCANCODE_F11, 0x67}, {SDL_SCANCODE_F12, 0x6F},
        {SDL_SCANCODE_LEFT, 0x7B}, {SDL_SCANCODE_RIGHT, 0x7C}, {SDL_SCANCODE_DOWN, 0x7D}, {SDL_SCANCODE_UP, 0x7E},
    };
    for (size_t i = 0; i < sizeof map / sizeof *map; i++)
        if (map[i].sc == sc) return map[i].mac;
    return -1;
}

int input_init(void)
{
    if (!SDL_InitSubSystem(SDL_INIT_GAMEPAD)) return -1;
    last_motion_tick = tick_count();
    return 0;
}

int input_poll(void)
{
    SDL_Event e;
    int running = 1;
    while (SDL_PollEvent(&e)) {
        switch (e.type) {
        case SDL_EVENT_QUIT: running = 0; break;
        case SDL_EVENT_MOUSE_MOTION:
            if (captured) { mouse_dx += e.motion.xrel; mouse_dy += e.motion.yrel; }
            else video_window_to_screen(e.motion.x, e.motion.y, &mouse_x, &mouse_y);
            break;
        case SDL_EVENT_MOUSE_BUTTON_DOWN:
            if (e.button.button == SDL_BUTTON_LEFT) {
                mouse_button = 1;
                if (!captured) {
                    video_window_to_screen(e.button.x, e.button.y, &mouse_x, &mouse_y);
                    click_pending = 1;
                    click_x = mouse_x;
                    click_y = mouse_y;
                }
            }
            break;
        case SDL_EVENT_TEXT_INPUT: {
            size_t n = SDL_strlen(e.text.text);
            if (text_len + n < sizeof text_buf) {
                SDL_memcpy(text_buf + text_len, e.text.text, n);
                text_len += n;
            }
            break;
        }
        case SDL_EVENT_MOUSE_BUTTON_UP: if (e.button.button == SDL_BUTTON_LEFT) mouse_button = 0; break;
        case SDL_EVENT_KEY_DOWN:
            if (!e.key.repeat && (e.key.key == SDLK_F11 || (e.key.key == SDLK_RETURN && (e.key.mod & SDL_KMOD_ALT)))) {
                video_toggle_fullscreen();
                break;
            }
            if (!e.key.repeat && (key_tail + 1) % 16 != key_head) {
                key_queue[key_tail] = (int)e.key.key;
                key_tail = (key_tail + 1) % 16;
            }
            break;
        case SDL_EVENT_GAMEPAD_ADDED:
            if (!pad) pad = SDL_OpenGamepad(e.gdevice.which);
            break;
        case SDL_EVENT_GAMEPAD_REMOVED:
            if (pad && SDL_GetGamepadID(pad) == e.gdevice.which) { SDL_CloseGamepad(pad); pad = NULL; }
            break;
        case SDL_EVENT_WINDOW_FOCUS_LOST:
            mouse_button = 0;
            break;
        default: break;
        }
    }
    return running;
}

void input_take_motion(int *dx, int *dy)
{
    /* Mouse motion scaled by the chosen speed, keeping the fractions. */
    float x = mouse_dx * mouse_speed + carry_x, y = mouse_dy * mouse_speed + carry_y;
    mouse_dx = mouse_dy = 0;
    carry_x = x - truncf(x);
    carry_y = y - truncf(y);
    x = truncf(x);
    y = truncf(y);

    /* Digital and analog sources move at a speed per elapsed tick. */
    uint32_t now = tick_count();
    int ticks = (int)(now - last_motion_tick);
    last_motion_tick = now;
    if (ticks > 6) ticks = 6;
    const bool *keys = SDL_GetKeyboardState(NULL);
    float kx = 0, ky = 0;
    /* The arrow keys always work, besides the chosen keys. */
    if (keys[SDL_SCANCODE_LEFT] || keys[binding[INPUT_LEFT]]) kx -= 1;
    if (keys[SDL_SCANCODE_RIGHT] || keys[binding[INPUT_RIGHT]]) kx += 1;
    if (keys[SDL_SCANCODE_UP] || keys[binding[INPUT_UP]]) ky -= 1;
    if (keys[SDL_SCANCODE_DOWN] || keys[binding[INPUT_DOWN]]) ky += 1;
    if (pad) {
        float ax = SDL_GetGamepadAxis(pad, SDL_GAMEPAD_AXIS_LEFTX) / 32767.0f;
        float ay = SDL_GetGamepadAxis(pad, SDL_GAMEPAD_AXIS_LEFTY) / 32767.0f;
        if (fabsf(ax) > 0.2f) kx += ax;
        if (fabsf(ay) > 0.2f) ky += ay;
        if (SDL_GetGamepadButton(pad, SDL_GAMEPAD_BUTTON_DPAD_LEFT)) kx -= 1;
        if (SDL_GetGamepadButton(pad, SDL_GAMEPAD_BUTTON_DPAD_RIGHT)) kx += 1;
        if (SDL_GetGamepadButton(pad, SDL_GAMEPAD_BUTTON_DPAD_UP)) ky -= 1;
        if (SDL_GetGamepadButton(pad, SDL_GAMEPAD_BUTTON_DPAD_DOWN)) ky += 1;
    }
    x += kx * speed * ticks;
    y += ky * speed * ticks;
    *dx = (int)lroundf(x);
    *dy = (int)lroundf(y);
}

int input_fire(void)
{
    const bool *keys = SDL_GetKeyboardState(NULL);
    if (mouse_button || keys[binding[INPUT_FIRE]]) return 1;
    if (pad && (SDL_GetGamepadButton(pad, SDL_GAMEPAD_BUTTON_SOUTH) ||
                SDL_GetGamepadAxis(pad, SDL_GAMEPAD_AXIS_RIGHT_TRIGGER) > 8000))
        return 1;
    return 0;
}

int input_key_down(int mac_keycode)
{
    int n;
    const bool *keys = SDL_GetKeyboardState(&n);
    for (int sc = 0; sc < n; sc++)
        if (keys[sc] && mac_key_for((SDL_Scancode)sc) == mac_keycode) return 1;
    return 0;
}

int input_caps_lock(void) { return (SDL_GetModState() & SDL_KMOD_CAPS) != 0; }

int input_take_key(void)
{
    if (key_head == key_tail) return 0;
    int k = key_queue[key_head];
    key_head = (key_head + 1) % 16;
    return k;
}

void input_capture_mouse(int on)
{
    SDL_Window *w = SDL_GetKeyboardFocus();
    if (!w) w = SDL_GetMouseFocus();
    if (w) SDL_SetWindowRelativeMouseMode(w, on ? true : false);
    captured = on;
    mouse_dx = mouse_dy = 0;
}

void input_set_digital_speed(int pixels_per_tick) { speed = pixels_per_tick; }
int input_digital_speed(void) { return speed; }
void input_set_mouse_speed(float factor) { mouse_speed = factor; carry_x = carry_y = 0; }

void input_set_binding(int action, int scancode)
{
    if (action >= 0 && action < INPUT_ACTIONS && scancode > 0 && scancode < SDL_SCANCODE_COUNT)
        binding[action] = (SDL_Scancode)scancode;
}

int input_binding(int action) { return action >= 0 && action < INPUT_ACTIONS ? (int)binding[action] : 0; }

int input_shift_down(void) { return (SDL_GetModState() & SDL_KMOD_SHIFT) != 0; }

void input_mouse(int *x, int *y)
{
    *x = mouse_x;
    *y = mouse_y;
}

int input_mouse_button(void) { return mouse_button; }

int input_take_click(int *x, int *y)
{
    if (!click_pending) return 0;
    click_pending = 0;
    *x = click_x;
    *y = click_y;
    return 1;
}

void input_flush(void)
{
    key_head = key_tail = 0;
    click_pending = 0;
    text_len = 0;
}

void input_text(int on)
{
    SDL_Window *w = SDL_GetKeyboardFocus();
    if (!w) w = SDL_GetMouseFocus();
    if (w) {
        if (on) SDL_StartTextInput(w);
        else SDL_StopTextInput(w);
    }
    text_len = 0;
}

/* Typed text since the last call, converted from UTF-8 to Mac Roman; only
 * characters Mac Roman has are kept (ASCII and the Latin-1 letters). */
int input_take_text(uint8_t *out, int max)
{
    static const uint16_t high[128] = {
        0xC4,0xC5,0xC7,0xC9,0xD1,0xD6,0xDC,0xE1,0xE0,0xE2,0xE4,0xE3,0xE5,0xE7,0xE9,0xE8,
        0xEA,0xEB,0xED,0xEC,0xEE,0xEF,0xF1,0xF3,0xF2,0xF4,0xF6,0xF5,0xFA,0xF9,0xFB,0xFC,
        0x2020,0xB0,0xA2,0xA3,0xA7,0x2022,0xB6,0xDF,0xAE,0xA9,0x2122,0xB4,0xA8,0x2260,0xC6,0xD8,
        0x221E,0xB1,0x2264,0x2265,0xA5,0xB5,0x2202,0x2211,0x220F,0x3C0,0x222B,0xAA,0xBA,0x3A9,0xE6,0xF8,
        0xBF,0xA1,0xAC,0x221A,0x192,0x2248,0x2206,0xAB,0xBB,0x2026,0xA0,0xC0,0xC3,0xD5,0x152,0x153,
        0x2013,0x2014,0x201C,0x201D,0x2018,0x2019,0xF7,0x25CA,0xFF,0x178,0x2044,0x20AC,0x2039,0x203A,0xFB01,0xFB02,
        0x2021,0xB7,0x201A,0x201E,0x2030,0xC2,0xCA,0xC1,0xCB,0xC8,0xCD,0xCE,0xCF,0xCC,0xD3,0xD4,
        0xF8FF,0xD2,0xDA,0xDB,0xD9,0x131,0x2C6,0x2DC,0xAF,0x2D8,0x2D9,0x2DA,0xB8,0x2DD,0x2DB,0x2C7};
    int n = 0;
    const char *p = text_buf, *end = text_buf + text_len;
    while (p < end && n < max) {
        uint32_t cp = SDL_StepUTF8(&p, NULL);
        if (cp >= 0x20 && cp < 0x7F) out[n++] = (uint8_t)cp;
        else
            for (int i = 0; i < 128; i++)
                if (high[i] == cp) { out[n++] = (uint8_t)(0x80 + i); break; }
    }
    text_len = 0;
    return n;
}
