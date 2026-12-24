# Changelog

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
