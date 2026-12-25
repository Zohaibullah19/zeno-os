# ADR-0003: Interrupt controller and timer — 8259 PIC + PIT for Phase 2

Status: Accepted (2026-12-25)

## Context

Phase 2 needs a periodic timer interrupt with a monotonic tick
counter, an IRQ dispatch path, and correct end-of-interrupt (EOI)
handling. The x86-64 options are:

- **Legacy 8259 PIC pair + PIT (8253/8254) channel 0** — simple,
  universally emulated by QEMU (including the q35 machine), no ACPI
  parsing required. Downsides: only 15 usable lines, no MSI, no
  per-CPU routing, PIT frequency granularity is coarse.
- **Local APIC timer + IOAPIC** — the modern path: per-CPU timers,
  MSI/MSI-X for PCI devices, needed for SMP. Downsides: requires
  ACPI MADT parsing to find the IOAPIC and interrupt overrides,
  APIC base MSR handling, and more failure modes to debug before
  the kernel even has a scheduler.

The SDD (section 6) requires this choice to be recorded and tested
in QEMU, not assumed.

## Decision

Phase 2 uses the **8259 PIC pair remapped to IDT vectors 32-47**
with the **PIT channel 0 at 100 Hz on IRQ0**:

- `kernel/arch/x86_64/irq.c` — PIC remap, masking, handler
  registry, dispatch, EOI (slave first for IRQ8-15).
- `kernel/arch/x86_64/irq_stubs.S` — assembly stubs that build the
  same register frame as the exception stubs and return via `iretq`.
- `kernel/arch/x86_64/timer.c` — PIT programming and the 64-bit
  monotonic tick counter (`timer_ticks()`, `timer_uptime_ms()`).

All IRQ lines start masked; a driver unmasks only its own line.
Unregistered IRQs are counted as spurious and still EOI'd.

## Consequences

- Timer interrupts work today with no ACPI dependency, which keeps
  Phase 2 focused on memory management and gives Phase 3 a tick
  source for round-robin preemption.
- This is a deliberate stepping stone, not the final design: SMP,
  MSI devices (virtio, NVMe, network in Phases 7/9), and precise
  timing will require the APIC. Migrating later means replacing
  `irq.c`'s controller code behind the same `irq_register()` API
  and adding ACPI MADT parsing; that migration gets its own ADR
  superseding this one.
- 100 Hz gives a 10 ms tick: fine for a first scheduler quantum,
  too coarse for fine-grained timing, which is documented rather
  than hidden.
