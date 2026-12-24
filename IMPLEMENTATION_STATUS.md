# ZENO OS — Implementation Status

Last updated: 2026-12-24 (Phase 1 milestone)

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
| Timer interrupts | Planned | Phase 2 |
| Physical/virtual memory managers, heap | Planned | Phase 2 |
| Kernel threads, scheduler | Planned | Phase 3 |
| User mode, syscalls, ELF loader | Planned | Phase 4 |
| Filesystem, shell | Planned | Phases 5-6 |
| Drivers beyond serial/framebuffer | Planned | Phase 7 |
| Desktop environment | Planned | Phase 8 |
| Networking | Planned | Phase 9 |

## Known limitations (Phase 1)

- Identity-mapped memory (VA == PA); no higher-half kernel layout yet.
- No interrupt handling beyond CPU exceptions; hardware IRQs are not
  unmasked and the timer is not initialized.
- Framebuffer log does not scroll; output stops at the bottom.
- Exception handler halts; there is no recovery path yet.
- Tested on QEMU q35 with 256 MiB RAM; real-hardware boot is untested
  and not a Phase 1 goal.
