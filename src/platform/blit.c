#include "blit.h"
#include "video.h"

#include <string.h>

Surface surface_of_screen(void)
{
    return (Surface){video_framebuffer(), SCREEN_W, SCREEN_H, SCREEN_W};
}

Surface surface_of_image(Image8 *img)
{
    return (Surface){img->pixels, img->width, img->height, img->width};
}

static IRect clip(IRect r, int w, int h)
{
    if (r.left < 0) r.left = 0;
    if (r.top < 0) r.top = 0;
    if (r.right > w) r.right = w;
    if (r.bottom > h) r.bottom = h;
    return r;
}

void blit_tile(Surface dst, IRect r, const Image8 *p)
{
    r = clip(r, dst.width, dst.height);
    if (p->width <= 0 || p->height <= 0) return;
    for (int y = r.top; y < r.bottom; y++) {
        const uint8_t *row = p->pixels + (y % p->height) * p->width;
        uint8_t *out = dst.pixels + y * dst.pitch;
        for (int x = r.left; x < r.right; x++) out[x] = row[x % p->width];
    }
}

void blit_copy(Surface dst, int x, int y, const Image8 *src, IRect s, int transparent)
{
    s = clip(s, src->width, src->height);
    for (int sy = s.top; sy < s.bottom; sy++) {
        int dy = y + (sy - s.top);
        if (dy < 0 || dy >= dst.height) continue;
        const uint8_t *in = src->pixels + sy * src->width;
        uint8_t *out = dst.pixels + dy * dst.pitch;
        for (int sx = s.left; sx < s.right; sx++) {
            int dx = x + (sx - s.left);
            if (dx < 0 || dx >= dst.width) continue;
            uint8_t v = in[sx];
            if (transparent && v == 0) continue;
            out[dx] = v;
        }
    }
}

void blit_fill(Surface dst, IRect r, uint8_t index)
{
    r = clip(r, dst.width, dst.height);
    for (int y = r.top; y < r.bottom; y++)
        if (r.right > r.left) memset(dst.pixels + y * dst.pitch + r.left, index, (size_t)(r.right - r.left));
}
