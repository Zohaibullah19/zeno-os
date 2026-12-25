#ifndef ZENO_TIMER_H
#define ZENO_TIMER_H

#include <stdint.h>

/*
 * Kernel timer (Phase 2): PIT channel 0 driving IRQ0 at a fixed
 * frequency, incrementing a monotonic 64-bit tick counter. This is
 * the clock the Phase 3 scheduler will preempt on.
 */

void timer_init(uint32_t frequency_hz); /* registers IRQ0, unmasks it */
uint64_t timer_ticks(void);
uint32_t timer_frequency(void);
uint64_t timer_uptime_ms(void);

/* Block (hlt) until at least `ticks` more timer ticks have elapsed.
 * Requires interrupts to be enabled. */
void timer_wait_ticks(uint64_t ticks);

#endif
