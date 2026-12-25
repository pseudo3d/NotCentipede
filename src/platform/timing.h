/* The Mac's 60 Hz tick clock (TickCount) and waiting for the next tick. */
#ifndef TIMING_H
#define TIMING_H

#include <stdint.h>

/* Ticks (1/60 s) since the program started. */
uint32_t tick_count(void);

/* Sleeps until tick_count() reaches target (returns at once if it has). */
void wait_until_tick(uint32_t target);

/* Milliseconds since the program started (for Microseconds-style timing). */
uint64_t time_ms(void);

#endif
