#ifndef ZENO_PANIC_H
#define ZENO_PANIC_H

/* Print a diagnostic message and halt the CPU safely. Never returns. */
__attribute__((noreturn)) void kpanic(const char *message);

#define ZENO_ASSERT(cond)                                              \
    do {                                                               \
        if (!(cond))                                                   \
            kpanic("Assertion failed: " #cond);                        \
    } while (0)

#endif
