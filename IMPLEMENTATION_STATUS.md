# ZENO OS — Implementation Status

Last updated: 2026-12-25 (Phase 2 milestone)

Honest status legend: **Implemented** = built and verified in QEMU.
**Partial** = works with stated limits. **Planned** = designed, not
coded. **Untested** = coded but not yet verified.

## Phase 0 — Research and planning

| Item | Status |
|------|--------|
| PRD.md / SRS.md / SDD.md | Implemented (docs/PRD.md, docs/SRS.md, docs/SDD.md) |
| ARCHITECTURE.md | Implemented |
| THREAT_MODEL.md | Implemented |
| RESEARCH.md | Implemented |
| ROADMAP.md | Implemented |
| ADR-0001 modular monolithic kernel | Implemented |
| ADR-0002 bootloader choice (GRUB/Multiboot2 for Phase 1) | Implemented |

## Phase 1 — Bootable minimal kernel

| Feature | Status | Verification |
|---------|--------|--------------|
| Bootloader integration (GRUB, Multiboot2) | Implemented | QEMU boots ISO |
| 32-bit → long-mode entry, identity paging 4 GiB | Implemented | Boot log |
| Linker script (1 MiB load, MB2 header in first 32 KiB) | Implemented | Header offset/checksum checked |
| Serial logging (COM1) | Implemented | Smoke test captures log |
| Framebuffer console + boot banner | Implemented | Boot screenshot |
| kprintf (serial + framebuffer) | Implemented | Boot log |
| Panic handler | Implemented | Code path; exercised only on invalid MB2 info |
| GDT (kernel code/data) | Implemented | Boot log |
| IDT + 32 exception handlers with diagnostics | Implemented | `make test-exception` (deliberate int3) |
| CPUID vendor/brand/features | Implemented | Boot log |
| Memory-map parsing, usable RAM report | Implemented | Boot log |
| Automated QEMU smoke test | Implemented | `make test` |
| Timer interrupts | Implemented (Phase 2) | Boot log + tick self-test |
| Physical/virtual memory managers, heap | Implemented (Phase 2) | Boot self-tests 42/42 |
| Kernel threads, scheduler | Planned | Phase 3 |
| User mode, syscalls, ELF loader | Planned | Phase 4 |
| Filesystem, shell | Planned | Phases 5-6 |
| Drivers beyond serial/framebuffer | Planned | Phase 7 |
| Desktop environment | Planned | Phase 8 |
| Networking | Planned | Phase 9 |

## Phase 2 — Memory and interrupts (2026-12-25)

| Feature | Status | Verification |
|---------|--------|--------------|
| Bitmap PMM from boot memory map, reserved regions excluded | Implemented | Boot log (65,406 frames, 254 MiB free) + self-test |
| Frame alloc/free (single + contiguous), alignment, accounting | Implemented | Self-test checks incl. double-free rejection |
| VMM: own page tables, 4 GiB identity map (2 MiB pages) | Implemented | Boot log; CR3 switched at init |
| VMM 4 KiB map/unmap, permission flags, large-page split, TLB `invlpg` | Implemented | Self-test: write via virt visible via phys, NX flag, unmap |
| Kernel heap 256 KiB: free-list, split/coalesce, alignment | Implemented | Self-test incl. 200 KiB post-coalesce alloc |
| Heap invalid/double-free detection (magic + canary) | Implemented | Self-test: 2 invalid frees rejected and counted |
| 8259 PIC remap (vectors 32-47), IRQ dispatch, EOI | Implemented | Boot log; ADR-0003 records PIC-vs-APIC choice |
| PIT timer 100 Hz IRQ0, monotonic tick counter, uptime | Implemented | Self-test ticks advance; 1 Hz uptime lines |
| Boot self-tests (42 checks, panic on failure) | Implemented | `[TEST] Phase 2 self-tests: 42/42 checks passed` |
| Framebuffer log scrolling | Implemented | Boot screenshot/video |
| APIC/IOAPIC, MSI, SMP | Planned | Later phases (ADR-0003 migration path) |
| Higher-half kernel, per-process address spaces | Planned | Phase 4 |
| Kernel threads, scheduler | Planned | Phase 3 |

## Known limitations (Phase 2)

- Identity-mapped memory (VA == PA) for the first 4 GiB; no
  higher-half kernel layout or per-process tables yet. The identity
  region is writable+executable (W^X is Phase 10).
- PMM manages only frames below 4 GiB (the identity-mapped range);
  RAM above 4 GiB is ignored for now.
- Legacy PIC + PIT only: 15 IRQ lines, 10 ms tick granularity, no
  MSI/SMP. APIC migration is planned and documented in ADR-0003.
- Heap is a fixed 256 KiB region; it does not grow on demand yet.
- Exception handler halts; there is no recovery path yet.
- Single CPU; no locking (interrupt handlers only touch the tick
  counter and handler table).
- Tested on QEMU q35 with 256 MiB RAM; real-hardware boot is untested.
