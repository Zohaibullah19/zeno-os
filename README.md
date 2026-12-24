# ZENO OS

A custom, bootable x86-64 operating system built from scratch —
freestanding C and assembly, no hosted libc, tested in QEMU.

> **Status: Phase 1 milestone.** ZENO OS boots via GRUB (Multiboot2),
> initializes serial + framebuffer consoles, installs its own GDT/IDT,
> reports CPU and memory-map information, and halts cleanly. There is
> no scheduler, filesystem, shell, or desktop yet — see
> [IMPLEMENTATION_STATUS.md](IMPLEMENTATION_STATUS.md) for exactly what
> is implemented, partial, planned, and untested.

![ZENO OS boot screen](docs/boot-screenshot.png)

## Quick start

Dependencies (Ubuntu/Debian package names; see
[docs/TOOLCHAIN.md](docs/TOOLCHAIN.md)):

```bash
sudo apt install clang lld grub-pc-bin grub-efi-amd64-bin grub-common \
                 xorriso mtools qemu-system-x86 make
```

Build and boot:

```bash
make iso     # build kernel + bootable ISO (build/zeno-os.iso)
make run     # boot in QEMU, serial log on stdio
make test    # automated QEMU smoke test (serial assertions)
```

Expected serial output includes:

```text
ZENO OS Kernel
[BOOT] Bootloader: GRUB ... (Multiboot2)
[ARCH] GDT loaded (kernel code/data segments)
[ARCH] IDT loaded (32 CPU exception vectors)
[CPU] Vendor: ...
[MEM] Memory map: ... usable RAM ... MiB
System initialization successful.
```

## What is implemented (Phase 1)

- Multiboot2 entry stub: 32-bit protected mode → identity-mapped
  paging (4 GiB, 2 MiB pages) → 64-bit long mode
- COM1 serial logging (115200 8N1) used by the automated smoke test
- Framebuffer text console with the ZENO design tokens (deep navy,
  electric cyan) and an 8x16 bitmap font
- Kernel `kprintf` (serial + framebuffer), panic handler
- Own GDT (kernel code/data) and IDT with 32 CPU exception handlers
  reporting vector, error code, RIP, RSP, CR2 and registers
- CPUID detection: vendor, brand string, family/model/stepping,
  SSE2/AVX/NX/hypervisor flags
- Boot memory-map parsing and usable-RAM reporting
- Automated QEMU smoke test + deliberate-exception fault-injection test

## Roadmap

| Phase | Goal |
|-------|------|
| 0 | Research & planning documents (PRD/SRS/SDD, architecture, threat model) |
| 1 | **Bootable minimal kernel (current)** |
| 2 | Memory management (PMM/VMM/heap), timer interrupts |
| 3 | Kernel threads + round-robin scheduler |
| 4 | Ring-3 user mode, system calls, ELF loading |
| 5 | VFS, RAM filesystem, file descriptors |
| 6 | Native shell + core utilities |
| 7 | Device drivers (keyboard, mouse, PCI, disk, network) |
| 8 | Graphical desktop environment |
| 9 | Networking (Ethernet → TCP/IP → DNS/DHCP/HTTP) |
| 10 | Security & stability hardening |
| 11 | Research features (AI-assisted diagnostics in user space) |

Full detail: [ROADMAP.md](ROADMAP.md) ·
[docs/PRD.md](docs/PRD.md) · [docs/SRS.md](docs/SRS.md) ·
[docs/SDD.md](docs/SDD.md) · [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md)

## Repository layout

```text
boot/                 GRUB configuration
kernel/
  arch/x86_64/        entry stub, exception stubs, GDT/IDT, CPUID, MB2 adapter
  core/               main, serial, console, printk, panic, string helpers
  include/zeno/       kernel headers
docs/                 PRD, SRS, SDD, architecture, ADRs, design, toolchain
tests/                QEMU smoke + exception tests
scripts/              font generation and helper scripts
userspace/ desktop/   reserved for later phases (empty in Phase 1)
```

## Safety rules

- Development and testing happen in QEMU only.
- The build never writes to physical disks or changes host boot config.
- Features are only claimed complete after building and testing them.

## License

All rights reserved — see [LICENSE](LICENSE). This repository is public for viewing and evaluation; copying or reuse requires prior written permission. The bitmap font was generated from
DejaVu Sans Mono Bold; see [docs/TOOLCHAIN.md](docs/TOOLCHAIN.md).
