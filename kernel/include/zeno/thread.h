#ifndef ZENO_THREAD_H
#define ZENO_THREAD_H

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>

/*
 * Kernel threads + round-robin scheduler (Phase 3).
 *
 * Single-CPU, ring-0 threads, each with its own heap-allocated stack.
 * Scheduling is preemptive: the 100 Hz PIT timer expires a per-thread
 * quantum (5 ticks = 50 ms) and the IRQ return path switches stacks.
 * thread_yield() enters the same switch path through software
 * interrupt 0x30, so cooperative and preemptive switches share one
 * frame format and one code path.
 *
 * Synchronization: blocking mutex and counting semaphore with FIFO
 * wait queues. Sleeping threads are woken by the timer tick.
 * thread_join() blocks until the target exits and returns its code;
 * the dead thread's stack is reaped by the scheduler once another
 * thread is running, and its slot is freed by the joiner.
 */

#define ZENO_MAX_THREADS 16
#define ZENO_THREAD_STACK_SIZE (16 * 1024)
#define ZENO_SCHED_QUANTUM_TICKS 5

typedef void (*zeno_thread_entry_t)(void *arg);
typedef int zeno_tid_t;

typedef enum {
    THREAD_UNUSED = 0,
    THREAD_READY,
    THREAD_RUNNING,
    THREAD_BLOCKED,   /* on a mutex/semaphore/join wait queue */
    THREAD_SLEEPING,  /* until wake_tick */
    THREAD_DEAD       /* exited, awaiting join/reap */
} zeno_thread_state_t;

/* Adopt the boot context as thread 0 ("main") and create the idle
 * thread. Call after heap + timer init, interrupts enabled. */
void sched_init(void);

/* Create a READY thread. Returns tid >= 0, or -1 on failure
 * (table full / out of memory / bad arguments). */
zeno_tid_t thread_create(const char *name, zeno_thread_entry_t entry,
                         void *arg);

zeno_tid_t thread_current_id(void);
const char *thread_current_name(void);

/* Voluntarily give up the CPU to the next READY thread. */
void thread_yield(void);

/* Block the current thread for at least `ticks` timer ticks. */
void thread_sleep_ticks(uint64_t ticks);

/* Terminate the current thread with `code`. Never returns. */
void thread_exit(int code) __attribute__((noreturn));

/* Block until thread `tid` exits; returns its exit code, or -1 if
 * the tid is invalid / already joined. Frees the thread slot. */
int thread_join(zeno_tid_t tid);

/* Diagnostics: print the thread table (state, runtime, switches,
 * stack high-water mark) to the kernel log. */
void sched_dump(void);
uint64_t sched_total_switches(void);

/* --- Synchronization primitives --- */

typedef struct zeno_mutex {
    bool locked;
    zeno_tid_t owner;          /* -1 when free */
    struct zeno_thread *wait_head;
    struct zeno_thread *wait_tail;
} zeno_mutex_t;

#define ZENO_MUTEX_INIT { false, -1, NULL, NULL }
void mutex_init(zeno_mutex_t *m);
void mutex_lock(zeno_mutex_t *m);   /* blocks while held by another */
void mutex_unlock(zeno_mutex_t *m); /* wakes the first waiter */

typedef struct zeno_semaphore {
    int count;
    struct zeno_thread *wait_head;
    struct zeno_thread *wait_tail;
} zeno_semaphore_t;

void semaphore_init(zeno_semaphore_t *s, int initial_count);
void semaphore_wait(zeno_semaphore_t *s);   /* P: blocks at zero */
void semaphore_signal(zeno_semaphore_t *s); /* V: wakes first waiter */

/* Called from the IRQ dispatcher / timer. Not for general use:
 * sched_tick() runs in timer IRQ context (wakes sleepers, expires
 * the quantum); sched_maybe_switch() runs on the IRQ return path
 * and returns the stack pointer to resume, or 0 to keep current. */
void sched_tick(void);
uint64_t sched_maybe_switch(uint64_t current_rsp, bool forced);

#endif
