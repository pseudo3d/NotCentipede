#include "video.h"

#include <SDL3/SDL.h>

static SDL_Window *window;
static SDL_Renderer *renderer;
static SDL_Texture *texture;
static uint8_t framebuffer[SCREEN_W * SCREEN_H];
static uint32_t argb[256];
static Palette current;

int video_init(const char *title)
{
    if (!SDL_Init(SDL_INIT_VIDEO)) return -1;
    /* The largest whole-number scale that fits the screen's usable area (less
     * the taskbar), leaving room for the title bar and borders. */
    int scale = 1;
    SDL_Rect usable;
    if (SDL_GetDisplayUsableBounds(SDL_GetPrimaryDisplay(), &usable)) {
        while (SCREEN_W * (scale + 1) <= usable.w - 16 && SCREEN_H * (scale + 1) <= usable.h - 48) scale++;
    }
    if (!SDL_CreateWindowAndRenderer(title, SCREEN_W * scale, SCREEN_H * scale, SDL_WINDOW_RESIZABLE, &window,
                                     &renderer))
        return -1;
    SDL_SetWindowPosition(window, SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED);
    SDL_SetRenderVSync(renderer, 1);
    SDL_SetRenderLogicalPresentation(renderer, SCREEN_W, SCREEN_H, SDL_LOGICAL_PRESENTATION_LETTERBOX);
    texture = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STREAMING, SCREEN_W, SCREEN_H);
    if (!texture) return -1;
    SDL_SetTextureScaleMode(texture, SDL_SCALEMODE_NEAREST);
    return 0;
}

void video_shutdown(void)
{
    if (texture) SDL_DestroyTexture(texture);
    if (renderer) SDL_DestroyRenderer(renderer);
    if (window) SDL_DestroyWindow(window);
    SDL_Quit();
}

uint8_t *video_framebuffer(void) { return framebuffer; }

void video_set_palette(const Palette *pal)
{
    if (pal != &current) current = *pal;
    for (int i = 0; i < 256; i++)
        argb[i] = 0xFF000000u | ((uint32_t)pal->color[i].r << 16) | ((uint32_t)pal->color[i].g << 8) | pal->color[i].b;
}

void video_get_palette(Palette *out) { *out = current; }

int video_window_to_screen(float wx, float wy, int *x, int *y)
{
    float sx, sy;
    if (!renderer || !SDL_RenderCoordinatesFromWindow(renderer, wx, wy, &sx, &sy)) return 0;
    *x = (int)sx;
    *y = (int)sy;
    return sx >= 0 && sy >= 0 && sx < SCREEN_W && sy < SCREEN_H;
}

void video_toggle_fullscreen(void)
{
    int full = (SDL_GetWindowFlags(window) & SDL_WINDOW_FULLSCREEN) != 0;
    SDL_SetWindowFullscreen(window, !full);
}

void video_set_title(const char *title) { SDL_SetWindowTitle(window, title); }

int video_save_ppm(const char *path)
{
    SDL_IOStream *f = SDL_IOFromFile(path, "wb");
    if (!f) return -1;
    SDL_IOprintf(f, "P6\n%d %d\n255\n", SCREEN_W, SCREEN_H);
    for (int i = 0; i < SCREEN_W * SCREEN_H; i++) {
        uint32_t c = argb[framebuffer[i]];
        uint8_t rgb[3] = {(uint8_t)(c >> 16), (uint8_t)(c >> 8), (uint8_t)c};
        SDL_WriteIO(f, rgb, 3);
    }
    return SDL_CloseIO(f) ? 0 : -1;
}

void video_present(void)
{
    void *pixels;
    int pitch;
    if (SDL_LockTexture(texture, NULL, &pixels, &pitch)) {
        for (int y = 0; y < SCREEN_H; y++) {
            uint32_t *dst = (uint32_t *)((uint8_t *)pixels + (size_t)y * pitch);
            const uint8_t *src = framebuffer + y * SCREEN_W;
            for (int x = 0; x < SCREEN_W; x++) dst[x] = argb[src[x]];
        }
        SDL_UnlockTexture(texture);
    }
    SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255);
    SDL_RenderClear(renderer);
    SDL_RenderTexture(renderer, texture, NULL, NULL);
    SDL_RenderPresent(renderer);
}
