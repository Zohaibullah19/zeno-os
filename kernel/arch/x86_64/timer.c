#include <zeno/timer.h>
#include <zeno/irq.h>
#include <zeno/io.h>
#include <zeno/printk.h>
#include <zeno/thread.h>

/*
 * PIT (8253/8254) channel 0 as the kernel tick source, IRQ0.
 * Base clock 1,193,182 Hz; divisor = base / frequency.
 */

#define PIT_CHANNEL0 0x40
#define PIT_COMMAND  0x43
#define PIT_BASE_HZ  1193182u

static volatile uint64_t ticks;
static uint32_t frequency_hz;

static void timer_irq_handler(void) {
    ticks++;
    sched_tick(); /* wake sleepers, expire the running quantum */
}

void timer_init(uint32_t frequency) {
    if (frequency == 0)
        frequency = 100;
    uint32_t divisor = PIT_BASE_HZ / frequency;
    if (divisor > 65535)
        divisor = 65535;
    if (divisor == 0)
        divisor = 1;
    frequency_hz = PIT_BASE_HZ / divisor;
    ticks = 0;

    outb(PIT_COMMAND, 0x36); /* ch0, lobyte/hibyte, mode 3, binary */
    outb(PIT_CHANNEL0, (uint8_t)(divisor & 0xFF));
    outb(PIT_CHANNEL0, (uint8_t)((divisor >> 8) & 0xFF));

    irq_register(0, timer_irq_handler);
    irq_unmask(0);
    kprintf("[TIMER] PIT IRQ0 at %u Hz (divisor %u), ticks "
            "running\n", frequency_hz, divisor);
}

uint64_t timer_ticks(void) {
    return ticks;
}

uint32_t timer_frequency(void) {
    return frequency_hz;
}

uint64_t timer_uptime_ms(void) {
    if (frequency_hz == 0)
        return 0;
    return ticks * 1000 / frequency_hz;
}

void timer_wait_ticks(uint64_t count) {
    uint64_t target = ticks + count;
    while (ticks < target)
        __asm__ volatile ("hlt");
}
