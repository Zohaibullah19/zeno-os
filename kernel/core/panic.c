#include <zeno/panic.h>
#include <zeno/printk.h>
#include <zeno/console.h>
#include <zeno/io.h>

__attribute__((noreturn)) void kpanic(const char *message) {
    __asm__ volatile ("cli");
    kprintf_color(ZENO_COLOR_ERR, "\n[PANIC] %s\n", message);
    kprintf_color(ZENO_COLOR_ERR,
                  "[PANIC] ZENO OS halted safely. See serial log for "
                  "diagnostics.\n");
    for (;;)
        cpu_halt();
}
