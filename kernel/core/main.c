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
                      "Phase 2: memory + timer interrupts",
                      ZENO_COLOR_ACCENT, 2);
    console_fill_rect(32, 216, w - 64, h - 248, ZENO_COLOR_PANEL);
    console_log_init(48, 232, 2, ZENO_COLOR_PANEL);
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

    kprintf_color(ZENO_COLOR_OK, "System initialization successful.\n");
    kprintf("[BOOT] Phase 2 milestone reached: PMM + VMM + heap + "
            "timer live.\n");
    kprintf("[BOOT] Next: kernel threads + scheduler (Phase 3).\n");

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
