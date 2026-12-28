#include <zeno/irq.h>
#include <zeno/io.h>
#include <zeno/printk.h>
#include <zeno/string.h>
#include <zeno/thread.h>

/*
 * 8259 PIC pair + IRQ dispatch.
 *
 * The PICs are remapped to vectors 32-47 (above CPU exceptions) and
 * fully masked at init; each driver unmasks only its own line. The
 * dispatcher runs the registered handler, then sends EOI — to the
 * slave PIC first for IRQ8-15, then to the master. Unregistered
 * IRQs are counted as spurious and still EOI'd so the line does not
 * wedge. See ADR-0003 for the PIC-vs-APIC decision.
 */

#define PIC1_COMMAND 0x20
#define PIC1_DATA    0x21
#define PIC2_COMMAND 0xA0
#define PIC2_DATA    0xA1
#define PIC_EOI      0x20

static zeno_irq_handler_t handlers[ZENO_IRQ_COUNT];
static uint64_t spurious_count;

static void pic_remap(void) {
    uint8_t mask1 = inb(PIC1_DATA);
    uint8_t mask2 = inb(PIC2_DATA);
    (void)mask1;
    (void)mask2;

    outb(PIC1_COMMAND, 0x11); /* ICW1: init, ICW4 follows */
    io_wait();
    outb(PIC2_COMMAND, 0x11);
    io_wait();
    outb(PIC1_DATA, ZENO_IRQ_BASE_VECTOR);     /* ICW2: master offset 32 */
    io_wait();
    outb(PIC2_DATA, ZENO_IRQ_BASE_VECTOR + 8); /* ICW2: slave offset 40 */
    io_wait();
    outb(PIC1_DATA, 0x04); /* ICW3: slave on master IRQ2 */
    io_wait();
    outb(PIC2_DATA, 0x02); /* ICW3: cascade identity */
    io_wait();
    outb(PIC1_DATA, 0x01); /* ICW4: 8086 mode */
    io_wait();
    outb(PIC2_DATA, 0x01);
    io_wait();

    outb(PIC1_DATA, 0xFF); /* mask everything until drivers unmask */
    outb(PIC2_DATA, 0xFF);
}

void irq_init(void) {
    kmemset(handlers, 0, sizeof(handlers));
    spurious_count = 0;
    pic_remap();
    kprintf("[IRQ] 8259 PIC remapped to vectors 32-47, all lines "
            "masked\n");
}

void irq_register(int irq, zeno_irq_handler_t handler) {
    if (irq >= 0 && irq < ZENO_IRQ_COUNT)
        handlers[irq] = handler;
}

void irq_unmask(int irq) {
    if (irq < 0 || irq >= ZENO_IRQ_COUNT)
        return;
    if (irq < 8) {
        outb(PIC1_DATA, inb(PIC1_DATA) & ~(1u << irq));
    } else {
        outb(PIC2_DATA, inb(PIC2_DATA) & ~(1u << (irq - 8)));
        outb(PIC1_DATA, inb(PIC1_DATA) & ~(1u << 2)); /* cascade */
    }
}

void irq_mask(int irq) {
    if (irq < 0 || irq >= ZENO_IRQ_COUNT)
        return;
    if (irq < 8)
        outb(PIC1_DATA, inb(PIC1_DATA) | (1u << irq));
    else
        outb(PIC2_DATA, inb(PIC2_DATA) | (1u << (irq - 8)));
}

static void pic_send_eoi(int irq) {
    if (irq >= 8)
        outb(PIC2_COMMAND, PIC_EOI);
    outb(PIC1_COMMAND, PIC_EOI);
}

uint64_t irq_dispatch(zeno_interrupt_frame_t *frame) {
    if (frame->vector == 0x30) {
        /* Software yield: no PIC line, no EOI. */
        return sched_maybe_switch((uint64_t)(uintptr_t)frame, true);
    }
    int irq = (int)frame->vector - ZENO_IRQ_BASE_VECTOR;
    if (irq < 0 || irq >= ZENO_IRQ_COUNT) {
        spurious_count++;
        return 0;
    }
    if (handlers[irq])
        handlers[irq]();
    else
        spurious_count++;
    pic_send_eoi(irq);
    /* Preemption point: if the timer expired the running thread's
     * quantum, resume a different thread's stack instead. */
    return sched_maybe_switch((uint64_t)(uintptr_t)frame, false);
}

uint64_t irq_spurious_count(void) {
    return spurious_count;
}
