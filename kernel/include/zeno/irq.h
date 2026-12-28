#ifndef ZENO_IRQ_H
#define ZENO_IRQ_H

#include <stdint.h>
#include <zeno/gdt_idt.h>

/*
 * Hardware IRQ dispatch (Phase 2).
 *
 * The legacy 8259 PIC pair is remapped so IRQ0-15 land on IDT
 * vectors 32-47, above the CPU exception range. Drivers register a
 * handler per IRQ line; the dispatcher calls it and then sends EOI
 * (to the slave PIC as well for IRQ8-15). See
 * docs/architecture/ADR-0003-interrupt-controller.md for why the PIC
 * (not the APIC) is used in this phase.
 */

#define ZENO_IRQ_COUNT 16
#define ZENO_IRQ_BASE_VECTOR 32

typedef void (*zeno_irq_handler_t)(void);

void irq_init(void); /* remap PIC, mask everything, register stubs */
void irq_register(int irq, zeno_irq_handler_t handler);
void irq_unmask(int irq);
void irq_mask(int irq);

/* Called from the assembly IRQ stubs. Returns the stack pointer
 * to resume (scheduler context switch), or 0 to keep the current
 * stack. Vector 0x30 is the software yield interrupt. */
uint64_t irq_dispatch(zeno_interrupt_frame_t *frame);

uint64_t irq_spurious_count(void);

#endif
