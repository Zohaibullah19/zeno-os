#include <zeno/thread.h>
#include <zeno/heap.h>
#include <zeno/timer.h>
#include <zeno/printk.h>
#include <zeno/console.h>
#include <zeno/string.h>
#include <zeno/panic.h>

/*
 * Kernel threads + preemptive round-robin scheduler (Phase 3).
 *
 * Context switch model: every switch happens on the interrupt return
 * path. The IRQ stub (irq_stubs.S) pushes all general-purpose
 * registers, calls irq_dispatch(), which after handling + EOI asks
 * sched_maybe_switch() whether to resume a different thread. If so,
 * the stub loads that thread's saved stack pointer and the normal
 * pop/iretq sequence resumes it exactly where it was interrupted.
 * thread_yield() raises software interrupt 0x30, which enters the
 * identical stub, so there is exactly one switch mechanism to get
 * right. A newly created thread gets a fabricated interrupt frame
 * whose RIP is thread_trampoline, with entry/arg in callee-saved
 * registers r12/r13 (restored by the stub's pop sequence).
 *
 * Single CPU, so "locking" the scheduler tables is cli/sti around
 * short critical sections; the switch itself runs with interrupts
 * off (interrupt gate) and iretq restores the resumed thread's
 * RFLAGS, including IF.
 */

#define STACK_CANARY 0x5A454E4F5354414BULL /* "ZENOSTAK" */
#define STACK_FILL 0xA5

struct zeno_thread {
    zeno_thread_state_t state;
    char name[24];
    uint64_t rsp;              /* saved stack pointer when not running */
    uint8_t *stack_base;       /* heap block, NULL for the boot thread */
    uint64_t wake_tick;        /* for THREAD_SLEEPING */
    uint32_t quantum_left;     /* ticks until preemption */
    uint64_t runtime_ticks;    /* total ticks spent RUNNING */
    uint64_t switches;         /* times this thread was switched in */
    int exit_code;
    bool stack_reaped;
    bool joined;
    struct zeno_thread *wait_next; /* mutex/semaphore/join queue link */
    struct zeno_thread *join_head; /* threads blocked in thread_join */
    struct zeno_thread *join_tail;
};

static struct zeno_thread threads[ZENO_MAX_THREADS];
static struct zeno_thread *current;
static bool sched_enabled;
static volatile bool need_resched;
static uint64_t total_switches;
static zeno_tid_t idle_tid = -1;

static inline uint64_t irq_save(void) {
    uint64_t flags;
    __asm__ volatile ("pushfq; pop %0; cli" : "=r"(flags) :: "memory");
    return flags;
}

static inline void irq_restore(uint64_t flags) {
    __asm__ volatile ("push %0; popfq" :: "r"(flags) : "memory", "cc");
}

static void copy_name(char *dst, const char *src) {
    size_t i = 0;
    if (!src)
        src = "thread";
    for (; i < 23 && src[i]; i++)
        dst[i] = src[i];
    dst[i] = '\0';
}

static const char *state_name(zeno_thread_state_t s) {
    switch (s) {
    case THREAD_UNUSED:   return "unused";
    case THREAD_READY:    return "ready";
    case THREAD_RUNNING:  return "running";
    case THREAD_BLOCKED:  return "blocked";
    case THREAD_SLEEPING: return "sleeping";
    case THREAD_DEAD:     return "dead";
    }
    return "?";
}

/* First code a new thread runs. Entry/arg arrive in r12/r13 from the
 * fabricated interrupt frame. Returning from the entry function is
 * an implicit thread_exit(0). */
static void thread_trampoline(void) {
    uint64_t entry, arg;
    __asm__ volatile ("mov %%r12, %0" : "=r"(entry));
    __asm__ volatile ("mov %%r13, %0" : "=r"(arg));
    zeno_thread_entry_t fn = (zeno_thread_entry_t)(uintptr_t)entry;
    fn((void *)(uintptr_t)arg);
    thread_exit(0);
}

static void idle_entry(void *arg) {
    (void)arg;
    for (;;)
        __asm__ volatile ("hlt");
}

void sched_init(void) {
    kmemset(threads, 0, sizeof(threads));
    struct zeno_thread *main_thread = &threads[0];
    main_thread->state = THREAD_RUNNING;
    copy_name(main_thread->name, "main");
    main_thread->quantum_left = ZENO_SCHED_QUANTUM_TICKS;
    current = main_thread;
    total_switches = 0;
    need_resched = false;
    sched_enabled = true;

    idle_tid = thread_create("idle", idle_entry, NULL);
    if (idle_tid < 0)
        kpanic("scheduler: cannot create idle thread");
    kprintf("[SCHED] Round-robin scheduler ready: quantum %u ticks "
            "(%u ms), max %d threads, %u KiB stacks\n",
            ZENO_SCHED_QUANTUM_TICKS,
            ZENO_SCHED_QUANTUM_TICKS * 1000 / timer_frequency(),
            ZENO_MAX_THREADS, ZENO_THREAD_STACK_SIZE / 1024);
}

zeno_tid_t thread_create(const char *name, zeno_thread_entry_t entry,
                         void *arg) {
    if (!entry || !sched_enabled)
        return -1;
    uint64_t flags = irq_save();
    struct zeno_thread *t = NULL;
    zeno_tid_t tid = -1;
    for (int i = 0; i < ZENO_MAX_THREADS; i++) {
        if (threads[i].state == THREAD_UNUSED) {
            t = &threads[i];
            tid = i;
            break;
        }
    }
    if (!t) {
        irq_restore(flags);
        return -1;
    }
    uint8_t *stack = kmalloc_aligned(ZENO_THREAD_STACK_SIZE, 16);
    if (!stack) {
        irq_restore(flags);
        return -1;
    }
    kmemset(stack, STACK_FILL, ZENO_THREAD_STACK_SIZE);
    *(uint64_t *)stack = STACK_CANARY;

    kmemset(t, 0, sizeof(*t));
    copy_name(t->name, name);
    t->stack_base = stack;
    t->quantum_left = ZENO_SCHED_QUANTUM_TICKS;

    /* Fabricate the interrupt frame the IRQ stub expects, at the top
     * of the stack (16-byte aligned). Layout, low to high address:
     * r15 r14 r13 r12 r11 r10 r9 r8 rbp rdi rsi rdx rcx rbx rax
     * vector error_code rip cs rflags rsp ss. */
    uint64_t top = (uint64_t)(uintptr_t)(stack + ZENO_THREAD_STACK_SIZE);
    top &= ~0xFULL;
    uint64_t *frame = (uint64_t *)(uintptr_t)(top - 22 * sizeof(uint64_t));
    kmemset(frame, 0, 22 * sizeof(uint64_t));
    frame[2]  = (uint64_t)(uintptr_t)arg;            /* r13 */
    frame[3]  = (uint64_t)(uintptr_t)entry;          /* r12 */
    frame[15] = 0x30;                                /* vector */
    frame[17] = (uint64_t)(uintptr_t)thread_trampoline; /* rip */
    frame[18] = 0x08;                                /* cs: kernel code */
    frame[19] = 0x202;                               /* rflags: IF set */
    frame[20] = top;                                 /* rsp */
    frame[21] = 0x10;                                /* ss: kernel data */
    t->rsp = (uint64_t)(uintptr_t)frame;
    t->state = THREAD_READY;
    irq_restore(flags);
    return tid;
}

zeno_tid_t thread_current_id(void) {
    return current ? (zeno_tid_t)(current - threads) : -1;
}

const char *thread_current_name(void) {
    return current ? current->name : "(none)";
}

void thread_yield(void) {
    if (!sched_enabled)
        return;
    __asm__ volatile ("int $0x30");
}

void thread_sleep_ticks(uint64_t ticks) {
    if (!sched_enabled || ticks == 0) {
        thread_yield();
        return;
    }
    uint64_t flags = irq_save();
    current->wake_tick = timer_ticks() + ticks;
    current->state = THREAD_SLEEPING;
    irq_restore(flags);
    thread_yield();
    /* If we were woken before the switch happened, state is READY
     * again and the yield simply round-robins; loop until the
     * deadline has actually passed. */
    while (timer_ticks() < current->wake_tick) {
        flags = irq_save();
        if (current->state == THREAD_RUNNING) {
            current->state = THREAD_SLEEPING;
            irq_restore(flags);
            thread_yield();
        } else {
            irq_restore(flags);
            break;
        }
    }
}

static void wake_queue(struct zeno_thread **head,
                       struct zeno_thread **tail) {
    while (*head) {
        struct zeno_thread *t = *head;
        *head = t->wait_next;
        t->wait_next = NULL;
        if (t->state == THREAD_BLOCKED)
            t->state = THREAD_READY;
    }
    *tail = NULL;
}

void thread_exit(int code) {
    uint64_t flags = irq_save();
    current->exit_code = code;
    current->state = THREAD_DEAD;
    wake_queue(&current->join_head, &current->join_tail);
    irq_restore(flags);
    thread_yield();
    /* The scheduler never picks a DEAD thread, so this is unreachable
     * unless the scheduler is broken. */
    kpanic("thread_exit: dead thread resumed");
}

int thread_join(zeno_tid_t tid) {
    if (tid <= 0 || tid >= ZENO_MAX_THREADS || tid == thread_current_id())
        return -1;
    struct zeno_thread *t = &threads[tid];
    for (;;) {
        uint64_t flags = irq_save();
        if (t->state == THREAD_UNUSED) {
            irq_restore(flags);
            return -1;
        }
        if (t->state == THREAD_DEAD) {
            if (t->joined) {
                irq_restore(flags);
                return -1;
            }
            int code = t->exit_code;
            /* Free the slot; the stack itself is reaped by the
             * scheduler (it may still be the stack we switched away
             * from). If reaping already happened, just clear. */
            if (t->stack_reaped || !t->stack_base) {
                kmemset(t, 0, sizeof(*t));
            } else {
                /* Stay DEAD (slot not reusable) until the reaper
                 * frees the stack and clears the slot. */
                t->joined = true;
            }
            irq_restore(flags);
            return code;
        }
        /* Block on the target's join queue. */
        current->wait_next = NULL;
        if (t->join_tail)
            t->join_tail->wait_next = current;
        else
            t->join_head = current;
        t->join_tail = current;
        current->state = THREAD_BLOCKED;
        irq_restore(flags);
        thread_yield();
    }
}

/* Timer IRQ context: wake sleepers, account runtime, expire quantum. */
void sched_tick(void) {
    if (!sched_enabled || !current)
        return;
    uint64_t now = timer_ticks();
    for (int i = 0; i < ZENO_MAX_THREADS; i++) {
        struct zeno_thread *t = &threads[i];
        if (t->state == THREAD_SLEEPING && now >= t->wake_tick)
            t->state = THREAD_READY;
    }
    current->runtime_ticks++;
    if (current->quantum_left > 0)
        current->quantum_left--;
    if (current->quantum_left == 0)
        need_resched = true;
}

/* Free stacks of dead threads. Runs on some other thread's stack
 * (never the dead thread's own: `current` is excluded), so freeing
 * cannot pull memory from under running code. */
static void reap_dead_stacks(void) {
    for (int i = 0; i < ZENO_MAX_THREADS; i++) {
        struct zeno_thread *t = &threads[i];
        if (t == current || !t->stack_base || t->stack_reaped)
            continue;
        if (t->state == THREAD_DEAD) {
            if (*(uint64_t *)t->stack_base != STACK_CANARY)
                kpanic("scheduler: thread stack overflow (canary lost)");
            kfree(t->stack_base);
            t->stack_base = NULL;
            t->stack_reaped = true;
            if (t->joined)
                kmemset(t, 0, sizeof(*t));
        }
    }
}

/* IRQ return path, interrupts off. Returns the rsp to resume, or 0
 * to keep running the current thread. */
uint64_t sched_maybe_switch(uint64_t current_rsp, bool forced) {
    if (!sched_enabled || !current)
        return 0;
    if (!forced && !need_resched)
        return 0;
    need_resched = false;

    reap_dead_stacks();

    /* Round-robin: next READY thread after the current one. The idle
     * thread is only chosen when nothing else can run. */
    int cur = (int)(current - threads);
    struct zeno_thread *next = NULL;
    for (int step = 1; step <= ZENO_MAX_THREADS; step++) {
        struct zeno_thread *cand = &threads[(cur + step) % ZENO_MAX_THREADS];
        if (cand->state == THREAD_READY &&
            (zeno_tid_t)(cand - threads) != idle_tid) {
            next = cand;
            break;
        }
    }
    if (!next) {
        if (current->state == THREAD_READY) {
            /* Woken before its yield switch happened: keep running. */
            current->state = THREAD_RUNNING;
            current->quantum_left = ZENO_SCHED_QUANTUM_TICKS;
            return 0;
        }
        if (current->state == THREAD_RUNNING) {
            current->quantum_left = ZENO_SCHED_QUANTUM_TICKS;
            return 0; /* nothing else to run: keep going */
        }
        next = &threads[idle_tid]; /* current blocked/sleeping/dead */
        if (next == current)
            return 0;
    }
    if (next == current)
        return 0;

    if (current->state == THREAD_RUNNING)
        current->state = THREAD_READY;
    current->rsp = current_rsp;
    current = next;
    current->state = THREAD_RUNNING;
    current->quantum_left = ZENO_SCHED_QUANTUM_TICKS;
    current->switches++;
    total_switches++;
    return current->rsp;
}

uint64_t sched_total_switches(void) {
    return total_switches;
}

static uint64_t stack_used_bytes(struct zeno_thread *t) {
    if (!t->stack_base)
        return 0;
    uint64_t i = sizeof(uint64_t); /* skip canary */
    while (i < ZENO_THREAD_STACK_SIZE && t->stack_base[i] == STACK_FILL)
        i++;
    return ZENO_THREAD_STACK_SIZE - i;
}

void sched_dump(void) {
    uint64_t flags = irq_save();
    kprintf("[SCHED] Thread table (%lu context switches so far):\n",
            total_switches);
    for (int i = 0; i < ZENO_MAX_THREADS; i++) {
        struct zeno_thread *t = &threads[i];
        if (t->state == THREAD_UNUSED && !t->stack_base)
            continue;
        kprintf("[SCHED]  tid=%d %s [%s] runtime=%lu ticks "
                "switches=%lu stack_used=%lu B\n",
                i, t->name, state_name(t->state), t->runtime_ticks,
                t->switches, stack_used_bytes(t));
    }
    irq_restore(flags);
}

/* --- Mutex --- */

void mutex_init(zeno_mutex_t *m) {
    m->locked = false;
    m->owner = -1;
    m->wait_head = m->wait_tail = NULL;
}

static void enqueue_waiter(struct zeno_thread **head,
                           struct zeno_thread **tail,
                           struct zeno_thread *t) {
    t->wait_next = NULL;
    if (*tail)
        (*tail)->wait_next = t;
    else
        *head = t;
    *tail = t;
}

void mutex_lock(zeno_mutex_t *m) {
    for (;;) {
        uint64_t flags = irq_save();
        if (!m->locked) {
            m->locked = true;
            m->owner = thread_current_id();
            irq_restore(flags);
            return;
        }
        if (m->owner == thread_current_id())
            kpanic("mutex_lock: recursive lock by owner");
        enqueue_waiter(&m->wait_head, &m->wait_tail, current);
        current->state = THREAD_BLOCKED;
        irq_restore(flags);
        thread_yield();
        /* Woken by unlock (or spuriously): retry acquisition. A
         * third thread may win the race; then we block again. This
         * is correct, just not strictly fair. */
    }
}

void mutex_unlock(zeno_mutex_t *m) {
    uint64_t flags = irq_save();
    if (!m->locked || m->owner != thread_current_id())
        kpanic("mutex_unlock: not the owner");
    m->locked = false;
    m->owner = -1;
    struct zeno_thread *w = m->wait_head;
    if (w) {
        m->wait_head = w->wait_next;
        if (!m->wait_head)
            m->wait_tail = NULL;
        w->wait_next = NULL;
        if (w->state == THREAD_BLOCKED)
            w->state = THREAD_READY;
    }
    irq_restore(flags);
}

/* --- Counting semaphore --- */

void semaphore_init(zeno_semaphore_t *s, int initial_count) {
    s->count = initial_count;
    s->wait_head = s->wait_tail = NULL;
}

void semaphore_wait(zeno_semaphore_t *s) {
    for (;;) {
        uint64_t flags = irq_save();
        if (s->count > 0) {
            s->count--;
            irq_restore(flags);
            return;
        }
        enqueue_waiter(&s->wait_head, &s->wait_tail, current);
        current->state = THREAD_BLOCKED;
        irq_restore(flags);
        thread_yield();
    }
}

void semaphore_signal(zeno_semaphore_t *s) {
    uint64_t flags = irq_save();
    s->count++;
    struct zeno_thread *w = s->wait_head;
    if (w) {
        s->wait_head = w->wait_next;
        if (!s->wait_head)
            s->wait_tail = NULL;
        w->wait_next = NULL;
        if (w->state == THREAD_BLOCKED)
            w->state = THREAD_READY;
    }
    irq_restore(flags);
}
