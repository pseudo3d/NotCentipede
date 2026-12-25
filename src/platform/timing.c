#include "timing.h"

#include <SDL3/SDL.h>

uint32_t tick_count(void)
{
    return (uint32_t)(SDL_GetTicksNS() * 60 / SDL_NS_PER_SECOND);
}

void wait_until_tick(uint32_t target)
{
    for (;;) {
        uint32_t now = tick_count();
        if ((int32_t)(target - now) <= 0) return;
        /* Sleep to just before the tick, then spin for accuracy. */
        uint64_t target_ns = (uint64_t)target * SDL_NS_PER_SECOND / 60;
        uint64_t now_ns = SDL_GetTicksNS();
        if (target_ns > now_ns + 2000000) SDL_DelayNS(target_ns - now_ns - 1000000);
        else SDL_DelayNS(100000);
    }
}

uint64_t time_ms(void) { return SDL_GetTicks(); }
