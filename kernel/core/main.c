#include <zeno/boot_info.h>
#include <zeno/boot_mb2.h>
#include <zeno/serial.h>
#include <zeno/console.h>
#include <zeno/printk.h>
#include <zeno/cpu.h>
#include <zeno/gdt_idt.h>
#include <zeno/irq.h>
#include <zeno/timer.h>
#include <zeno/pmm.h>
#include <zeno/vmm.h>
#include <zeno/heap.h>
#include <zeno/selftest.h>
#include <zeno/thread.h>
#include <zeno/panic.h>
#include <zeno/io.h>
#include <stdint.h>

extern char kernel_start;
extern char kernel_end;

static void draw_banner(void) {
    if (!console_available())
        return;
    int w = console_width();
    int h = console_height();
    console_clear(ZENO_COLOR_BG);
    console_fill_rect(0, 0, w, 6, ZENO_COLOR_ACCENT);
    console_fill_rect(48, 118, 220, 4, ZENO_COLOR_ACCENT);
    console_draw_text(48, 36, "ZENO OS", ZENO_COLOR_TEXT, 5);
    console_draw_text(48, 140,
                      "Custom x86-64 operating system",
                      ZENO_COLOR_DIM, 2);
    console_draw_text(48, 172,
                      "Phase 3: kernel threads + scheduler",
                      ZENO_COLOR_ACCENT, 2);
    console_fill_rect(32, 216, w - 64, h - 248, ZENO_COLOR_PANEL);
    console_log_init(48, 232, 2, ZENO_COLOR_PANEL);
}


/* ---- Phase 3 scheduler demo + self-tests ---- */

static volatile uint64_t worker_progress[2];

static void busy_worker(void *arg) {
    int id = (int)(uintptr_t)arg;
    uint64_t start = timer_ticks();
    uint64_t next_report = start + 25;
    /* Never yields: only timer preemption can interleave the two
     * workers, which is exactly what this proves. */
    while (timer_ticks() - start < 150) {
        worker_progress[id]++;
        if (timer_ticks() >= next_report) {
            next_report += 25;
            kprintf("[SCHED] worker-%c progress=%lu ticks=%lu\n",
                    id == 0 ? 'A' : 'B', worker_progress[id],
                    timer_ticks());
        }
    }
    kprintf("[SCHED] worker-%c done, iterations=%lu\n",
            id == 0 ? 'A' : 'B', worker_progress[id]);
    thread_exit(10 + id);
}

static zeno_mutex_t counter_mutex = ZENO_MUTEX_INIT;
static volatile uint64_t shared_counter;

static void mutex_worker(void *arg) {
    (void)arg;
    for (int i = 0; i < 500; i++) {
        mutex_lock(&counter_mutex);
        uint64_t v = shared_counter;
        thread_yield(); /* force contention inside the critical section */
        shared_counter = v + 1;
        mutex_unlock(&counter_mutex);
    }
}

static zeno_semaphore_t items_ready;
static volatile uint64_t produced_sum, consumed_sum;

static void producer(void *arg) {
    (void)arg;
    for (int i = 1; i <= 20; i++) {
        produced_sum += (uint64_t)i;
        semaphore_signal(&items_ready);
        thread_sleep_ticks(2);
    }
}

static void consumer(void *arg) {
    (void)arg;
    for (int i = 1; i <= 20; i++) {
        semaphore_wait(&items_ready);
        consumed_sum += (uint64_t)i;
    }
}

static void sleeper(void *arg) {
    (void)arg;
    thread_sleep_ticks(50);
    thread_exit(7);
}

static int phase3_checks, phase3_failed;
#define P3CHECK(name, cond)                                            \
    do {                                                               \
        phase3_checks++;                                               \
        if (!(cond)) {                                                 \
            phase3_failed++;                                           \
            kprintf_color(ZENO_COLOR_ERR, "[TEST] FAIL: %s\n", name);  \
        }                                                              \
    } while (0)

static void phase3_demo(void) {
    sched_init();

    /* 1. Preemptive round-robin: two busy workers, no yields. */
    uint64_t switches_before = sched_total_switches();
    zeno_tid_t a = thread_create("worker-A", busy_worker, (void *)(uintptr_t)0);
    zeno_tid_t b = thread_create("worker-B", busy_worker, (void *)(uintptr_t)1);
    P3CHECK("thread_create workers", a > 0 && b > 0 && a != b);
    int code_a = thread_join(a);
    int code_b = thread_join(b);
    P3CHECK("join returns exit codes", code_a == 10 && code_b == 11);
    P3CHECK("both workers made progress",
            worker_progress[0] > 0 && worker_progress[1] > 0);
    P3CHECK("timer preemption switched threads",
            sched_total_switches() - switches_before >= 10);
    kprintf("[TEST] Preemptive round-robin (2 busy workers, no "
            "yields): PASS\n");

    /* 2. Mutex under forced contention. */
    shared_counter = 0;
    zeno_tid_t m1 = thread_create("mutex-1", mutex_worker, NULL);
    zeno_tid_t m2 = thread_create("mutex-2", mutex_worker, NULL);
    thread_join(m1);
    thread_join(m2);
    P3CHECK("mutex counter exact", shared_counter == 1000);
    kprintf("[TEST] Mutex contention (2x500 increments, yield in "
            "critical section): counter=%lu PASS\n", shared_counter);

    /* 3. Semaphore producer/consumer. */
    semaphore_init(&items_ready, 0);
    produced_sum = consumed_sum = 0;
    zeno_tid_t prod = thread_create("producer", producer, NULL);
    zeno_tid_t cons = thread_create("consumer", consumer, NULL);
    thread_join(prod);
    thread_join(cons);
    P3CHECK("semaphore producer/consumer sums",
            produced_sum == 210 && consumed_sum == 210);
    kprintf("[TEST] Semaphore producer/consumer (20 items): PASS\n");

    /* 4. Sleep + wake by timer. */
    uint64_t t0 = timer_ticks();
    zeno_tid_t sl = thread_create("sleeper", sleeper, NULL);
    int code_s = thread_join(sl);
    uint64_t elapsed = timer_ticks() - t0;
    P3CHECK("sleep duration honored", elapsed >= 50);
    P3CHECK("sleeper exit code", code_s == 7);
    kprintf("[TEST] Thread sleep/wake (50 ticks, elapsed %lu): PASS\n",
            elapsed);

    sched_dump();
    if (phase3_failed != 0)
        kpanic("Phase 3 self-tests failed (see [TEST] FAIL lines)");
    kprintf_color(ZENO_COLOR_OK,
                  "[TEST] Phase 3 self-tests: %d/%d checks passed\n",
                  phase3_checks, phase3_checks);
}

void kmain(uint32_t mb2_magic, uint32_t mb2_info_addr) {
    serial_init();

    static zeno_boot_info_t boot;
    if (!mb2_parse(mb2_magic, mb2_info_addr, &boot))
        kpanic("Invalid Multiboot2 information structure");

    bool fb = console_init(&boot.framebuffer);
    draw_banner();

    kprintf_color(ZENO_COLOR_ACCENT, "ZENO OS Kernel\n");
    kprintf("[BOOT] Bootloader: %s (Multiboot2)\n", boot.bootloader_name);
    if (fb) {
        kprintf("[BOOT] Framebuffer: %ux%ux%u at 0x%lx\n",
                boot.framebuffer.width, boot.framebuffer.height,
                boot.framebuffer.bpp, boot.framebuffer.address);
    } else {
        kprintf("[BOOT] Framebuffer: unavailable, serial console only\n");
    }
    kprintf("[BOOT] Kernel image: 0x%lx - 0x%lx (%lu KiB)\n",
            (uint64_t)(uintptr_t)&kernel_start,
            (uint64_t)(uintptr_t)&kernel_end,
            (uint64_t)((uintptr_t)&kernel_end -
                       (uintptr_t)&kernel_start) / 1024);

    gdt_init();
    kprintf("[ARCH] GDT loaded (kernel code/data segments)\n");
    idt_init();
    kprintf("[ARCH] IDT loaded (32 exceptions + 16 IRQ vectors)\n");

    zeno_cpu_info_t cpu;
    cpu_detect(&cpu);
    kprintf("[CPU] Vendor: %s\n", cpu.vendor);
    kprintf("[CPU] Brand: %s\n", cpu.brand);
    kprintf("[CPU] Family %u Model %u Stepping %u | SSE2 %s AVX %s "
            "NX %s Hypervisor %s\n",
            cpu.family, cpu.model, cpu.stepping,
            cpu.has_sse2 ? "yes" : "no",
            cpu.has_avx ? "yes" : "no",
            cpu.has_nx ? "yes" : "no",
            cpu.hypervisor_present ? "yes" : "no");

    kprintf("[MEM] Memory map: %lu regions, usable RAM %lu MiB\n",
            (uint64_t)boot.mem_region_count,
            boot.usable_ram_bytes / (1024 * 1024));

    /* Phase 2: memory management, then interrupts + timer. */
    pmm_init(&boot);
    vmm_init();
    heap_init();
    irq_init();
    timer_init(100);
    __asm__ volatile ("sti");
    kprintf("[IRQ] Interrupts enabled\n");

    selftest_run_phase2();

#ifdef ZENO_TEST_EXCEPTION
    /* Test build only (make test-exception): prove the IDT path works
     * by deliberately raising a breakpoint exception. */
    kprintf("[TEST] Raising deliberate breakpoint exception...\n");
    __asm__ volatile ("int3");
#endif

    phase3_demo();

    kprintf_color(ZENO_COLOR_OK, "System initialization successful.\n");
    kprintf("[BOOT] Phase 3 milestone reached: kernel threads + "
            "preemptive round-robin scheduler live.\n");
    kprintf("[BOOT] Next: ring-3 user mode + system calls (Phase 4).\n");

    /* Idle loop: prove the timer keeps running after init by
     * reporting uptime once per second. */
    uint64_t last_reported_second = 0;
    for (;;) {
        __asm__ volatile ("hlt");
        uint64_t second = timer_uptime_ms() / 1000;
        if (second != last_reported_second) {
            last_reported_second = second;
            kprintf("[TIMER] uptime %lu s, ticks=%lu\n",
                    second, timer_ticks());
        }
    }
}
