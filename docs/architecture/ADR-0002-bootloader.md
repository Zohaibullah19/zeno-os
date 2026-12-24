# ADR-0002: Bootloader — GRUB (Multiboot2) for Phase 1, Limine evaluated

Status: Accepted (2026-12-24)

## Context

The PRD/SRS/SDD propose Limine. The project constraints allow an
existing mature bootloader "such as Limine or GRUB" and forbid writing
a bootloader from scratch for the first milestone. During the Phase 1
build, vendoring downloaded Limine release binaries into the
repository was blocked by an environment security check on the
downloaded content, and Ubuntu 24.04 (the build environment) ships no
`limine` package, while GRUB 2.12 is available from the distribution's
signed repositories.

## Decision

Phase 1 boots with **GRUB via the Multiboot2 protocol**:

- `kernel/arch/x86_64/entry.S` — Multiboot2 header, long-mode entry.
- `kernel/arch/x86_64/boot_mb2.c` — parses Multiboot2 tags into the
  bootloader-independent `zeno_boot_info_t`.
- `boot/grub.cfg` — single menu entry, zero timeout.
- ISO built with `grub-mkrescue` (BIOS + UEFI capable).

The generic kernel core depends only on `zeno_boot_info_t`, so
adopting Limine later means adding one boot adapter
(`boot_limine.c`) and a Limine config — the same isolation the SDD
asks for. Limine remains attractive for later phases (HHDM, SMP
bootstrap, framebuffer guarantees) and will be re-evaluated at
Phase 2 when the memory manager design is finalized; any switch gets
its own ADR superseding this one.

## Consequences

- Fully reproducible build from distribution packages; no vendored
  bootloader binaries in the repository.
- The kernel performs its own long-mode transition and paging
  bootstrap (educational, and required knowledge either way).
- Deviation from the PRD's Limine wording is recorded here rather
  than silently; PRD/SRS/SDD remain the proposed v1.0 documents.
