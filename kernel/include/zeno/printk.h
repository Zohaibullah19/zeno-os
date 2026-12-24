#ifndef ZENO_PRINTK_H
#define ZENO_PRINTK_H

#include <stdint.h>

/* Kernel formatted output to serial + framebuffer log.
 * Supported: %s %c %d %i %u %x %X %p %% with optional 'l'/'ll' length
 * and zero-padded width such as %02x or %016lx. */
void kprintf(const char *fmt, ...);
void kprintf_color(uint32_t rgb, const char *fmt, ...);

#endif
