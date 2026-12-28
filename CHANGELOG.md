# Changelog

## [0.3.0] - 2026-12-28 — Phase 3 kernel threads + scheduler milestone

### Added
- Kernel threads (`kernel/sched/thread.c`): up to 16 ring-0 threads
  with 16 KiB heap-allocated stacks, bottom canary checked on reap,
  stack high-water diagnostics, exit codes and blocking `thread_join`.
- Preemptive round-robin scheduler: 50 ms quantum expired by the
  100 Hz PIT timer; context switches happen on the interrupt return
  path (`irq_dispatch` returns the stack pointer to resume), and
  cooperative `thread_yield()` enters the same path via software
  interrupt 0x30. Design recorded in ADR-0004.
- Synchronization: blocking mutex and counting semaphore with FIFO
  wait queues, timer-driven `thread_sleep_ticks`, idle thread.
- Phase 3 boot self-tests (8 checks): two busy workers interleaved
  by preemption alone, mutex counter exact under forced contention,
  semaphore producer/consumer, sleep/wake timing; thread-table
  diagnostics dump. Smoke test asserts the Phase 3 markers.

### Changed
- `kprintf` masks interrupts for one call so log lines from
  concurrent threads never interleave.
- Boot banner/docs updated to the Phase 3 milestone; smoke-test
  timeout raised to 25 s (scheduler demo runs ~2.5 s of guest time).

### Notes
- Single CPU, no priorities/priority inheritance yet; identity
  mapping and legacy PIC/PIT limits from Phase 2 still apply.

## [0.2.0] - 2026-12-25 — Phase 2 memory + interrupts milestone

### Added
- Bitmap physical frame allocator (`kernel/mm/pmm.c`) initialized
  from the boot memory map; first MiB, kernel image, boot structure
  and framebuffer reserved; single + contiguous alloc/free with
  accounting and double-free rejection.
- Virtual memory manager (`kernel/arch/x86_64/vmm.c`): own page
  tables loaded into CR3, 4 GiB identity map with 2 MiB pages,
  4 KiB map/unmap with write/user/NX/no-cache permission flags,
  large-page splitting, `invlpg` TLB invalidation, EFER.NXE enabled
  when the CPU supports NX.
- Kernel heap (`kernel/mm/heap.c`): 256 KiB free-list allocator over
  PMM frames with block splitting, neighbour coalescing, 16 B
  alignment, `kmalloc_aligned`/`kcalloc`/`krealloc`, and
  invalid/double-free detection via header magic + tail canary.
- Hardware interrupts: 8259 PIC pair remapped to IDT vectors 32-47,
  IRQ assembly stubs + dispatch table with EOI handling
  (`kernel/arch/x86_64/irq.c`, `irq_stubs.S`); PIT channel 0 timer
  at 100 Hz on IRQ0 with a monotonic 64-bit tick counter and a 1 Hz
  uptime report in the idle loop. PIC-vs-APIC choice recorded in
  `docs/architecture/ADR-0003-interrupt-controller.md`.
- Boot self-tests (`kernel/core/selftest.c`): 42 checks over PMM,
  VMM, heap and timer invariants run on every boot; failure panics.
- Framebuffer log scrolling (Phase 2 output exceeds one screen).

### Changed
- QEMU smoke test now asserts the Phase 2 markers (PMM/VMM/heap/
  timer lines, per-group self-test PASS, uptime report) and fails on
  any `[TEST] FAIL` line.
- Boot banner and docs updated to the Phase 2 milestone.

### Notes
- Identity mapping (VA == PA) is retained for the kernel; a
  higher-half layout and per-process address spaces arrive with
  user mode (Phase 4). The identity region is writable+executable;
  W^X hardening is Phase 10. PMM manages frames below 4 GiB only.

## [0.1.0] - 2026-12-24 — Phase 1 bootable kernel milestone

### Added
- Project documentation set: PRD, SRS, SDD, ARCHITECTURE,
  THREAT_MODEL, RESEARCH, ROADMAP, DESIGN, TOOLCHAIN, ADR-0001/0002.
- Freestanding x86-64 kernel (C11 + GNU assembly, clang/lld):
  - Multiboot2 entry stub with identity-mapped paging and long-mode
    transition.
  - COM1 serial logging and framebuffer text console with ZENO
    design tokens (deep navy / electric cyan) and 8x16 bitmap font.
  - `kprintf` to serial + framebuffer, panic handler.
  - Own GDT and IDT; 32 CPU exception handlers printing vector,
    error code, RIP/RSP/CR2 and general-purpose registers.
  - CPUID detection (vendor, brand, family/model/stepping, features).
  - Boot memory-map parsing with usable-RAM reporting.
- GRUB boot configuration and bootable ISO build (`make iso`).
- Automated QEMU smoke test (`make test`) asserting the milestone
  serial markers and absence of panic/exceptions.
- Fault-injection test (`make test-exception`) proving the IDT
  handler reports a deliberate breakpoint exception.
- CI workflow building the ISO and running the smoke test.

### Notes
- Bootloader for Phase 1 is GRUB via Multiboot2; see
  docs/architecture/ADR-0002-bootloader.md for the Limine evaluation
  and migration path.
