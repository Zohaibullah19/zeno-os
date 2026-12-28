#include <zeno/printk.h>
#include <zeno/serial.h>
#include <zeno/console.h>
#include <stdarg.h>
#include <stdbool.h>

static uint32_t current_color = ZENO_COLOR_TEXT;

static void emit(char c) {
    serial_putc(c);
    console_log_putc(c, current_color);
}

static void emit_str(const char *s) {
    if (!s)
        s = "(null)";
    while (*s)
        emit(*s++);
}

static void emit_uint(uint64_t value, unsigned base, bool upper,
                      int width, char pad) {
    char buf[32];
    int i = 0;
    const char *digits = upper ? "0123456789ABCDEF" : "0123456789abcdef";
    if (value == 0)
        buf[i++] = '0';
    while (value > 0) {
        buf[i++] = digits[value % base];
        value /= base;
    }
    for (int p = i; p < width; p++)
        emit(pad);
    while (i > 0)
        emit(buf[--i]);
}

static void kvprintf(const char *fmt, va_list ap) {
    for (const char *p = fmt; *p; p++) {
        if (*p != '%') {
            emit(*p);
            continue;
        }
        p++;
        if (*p == '%') {
            emit('%');
            continue;
        }
        char pad = ' ';
        int width = 0;
        if (*p == '0') {
            pad = '0';
            p++;
        }
        while (*p >= '0' && *p <= '9') {
            width = width * 10 + (*p - '0');
            p++;
        }
        int length = 0; /* 0=int, 1=long, 2=long long */
        while (*p == 'l') {
            length++;
            p++;
        }
        switch (*p) {
        case 's':
            emit_str(va_arg(ap, const char *));
            break;
        case 'c':
            emit((char)va_arg(ap, int));
            break;
        case 'd':
        case 'i': {
            int64_t v = (length > 0) ? va_arg(ap, int64_t)
                                     : va_arg(ap, int);
            if (v < 0) {
                emit('-');
                emit_uint((uint64_t)(-v), 10, false,
                          width > 0 ? width - 1 : 0, pad);
            } else {
                emit_uint((uint64_t)v, 10, false, width, pad);
            }
            break;
        }
        case 'u': {
            uint64_t v = (length > 0) ? va_arg(ap, uint64_t)
                                      : va_arg(ap, unsigned int);
            emit_uint(v, 10, false, width, pad);
            break;
        }
        case 'x':
        case 'X': {
            uint64_t v = (length > 0) ? va_arg(ap, uint64_t)
                                      : va_arg(ap, unsigned int);
            emit_uint(v, 16, *p == 'X', width, pad);
            break;
        }
        case 'p': {
            uint64_t v = (uint64_t)(uintptr_t)va_arg(ap, void *);
            emit_str("0x");
            emit_uint(v, 16, false, 16, '0');
            break;
        }
        default:
            emit('%');
            if (*p)
                emit(*p);
            break;
        }
        if (!*p)
            break;
    }
}

/* One kprintf call is atomic w.r.t. thread preemption: interrupts
 * are masked for the duration (single CPU, bounded output), so log
 * lines from concurrent threads never interleave character-wise. */
static uint64_t print_lock(void) {
    uint64_t flags;
    __asm__ volatile ("pushfq; pop %0; cli" : "=r"(flags) :: "memory");
    return flags;
}
static void print_unlock(uint64_t flags) {
    __asm__ volatile ("push %0; popfq" :: "r"(flags) : "memory", "cc");
}

void kprintf(const char *fmt, ...) {
    uint64_t flags = print_lock();
    va_list ap;
    va_start(ap, fmt);
    kvprintf(fmt, ap);
    va_end(ap);
    print_unlock(flags);
}

void kprintf_color(uint32_t rgb, const char *fmt, ...) {
    uint64_t flags = print_lock();
    uint32_t saved = current_color;
    current_color = rgb;
    va_list ap;
    va_start(ap, fmt);
    kvprintf(fmt, ap);
    va_end(ap);
    current_color = saved;
    print_unlock(flags);
}
