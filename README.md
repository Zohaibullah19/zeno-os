# ZENO OS

A custom, bootable x86-64 operating system built from scratch —
freestanding C and assembly, no hosted libc, tested in QEMU.

> **Status: Phase 3 milestone.** ZENO OS boots via GRUB (Multiboot2),
> initializes serial + framebuffer consoles, installs its own GDT/IDT,
> manages physical and virtual memory with a kernel heap, runs a
> 100 Hz timer interrupt, and now schedules preemptive kernel threads
> round-robin with mutexes, semaphores, sleep and join — all verified
> by boot self-tests in QEMU. There is no user mode, filesystem,
> shell, or desktop yet — see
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
[ARCH] IDT loaded (32 exceptions + 16 IRQ vectors)
[MM] PMM: 65406 frames total, 65116 free (254 MiB), 290 reserved
[MM] VMM: own page tables, 4 GiB identity (2 MiB pages), NX enabled
[MM] Heap: 256 KiB at 0x194000 (free-list, 16 B alignment)
[TIMER] PIT IRQ0 at 100 Hz (divisor 11931), ticks running
[TEST] Phase 2 self-tests: 42/42 checks passed
[SCHED] Round-robin scheduler ready: quantum 5 ticks (50 ms), ...
[SCHED] worker-A progress=...   (interleaved with worker-B by
[SCHED] worker-B progress=...    timer preemption, no yields)
[TEST] Phase 3 self-tests: 8/8 checks passed
System initialization successful.
[TIMER] uptime 1 s, ticks=100
```

## What is implemented (Phases 1-3)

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
- **Bitmap physical frame allocator** initialized from the boot memory
  map, excluding the first MiB, kernel image, boot structure and
  framebuffer; aligned alloc/free (single + contiguous) with
  accounting and double-free rejection
- **Virtual memory manager**: own page tables, 4 GiB identity map
  (2 MiB pages), 4 KiB map/unmap with write/user/NX/no-cache flags,
  large-page splitting, TLB invalidation via `invlpg`
- **Kernel heap**: 256 KiB free-list allocator with splitting,
  coalescing, 16 B default alignment, `kmalloc_aligned`, `kcalloc`,
  `krealloc`, and invalid/double-free detection (magic + canary)
- **Interrupts**: 8259 PIC remapped to vectors 32-47, IRQ dispatch
  with EOI handling, PIT timer at 100 Hz driving a monotonic tick
  counter (see ADR-0003 for the PIC-vs-APIC decision)
- **Boot self-tests**: 42 checks over PMM/VMM/heap/timer run on every
  boot; any failure panics instead of booting a broken kernel
- **Kernel threads + preemptive round-robin scheduler**: up to 16
  ring-0 threads with 16 KiB heap stacks (canary + high-water
  diagnostics), 50 ms quantum expired by the PIT timer, context
  switches on the interrupt return path, cooperative `thread_yield`
  via software interrupt 0x30 through the same switch path
- **Synchronization**: blocking mutex and counting semaphore with
  FIFO wait queues, timer-driven `thread_sleep_ticks`, `thread_join`
  with exit codes, idle thread, scheduler thread-table diagnostics
- **Phase 3 self-tests**: 8 checks — two busy workers interleaved by
  preemption alone, mutex counter exact under forced contention
  (2x500), semaphore producer/consumer, sleep/wake timing
- Automated QEMU smoke test + deliberate-exception fault-injection test

## Roadmap

| Phase | Goal |
|-------|------|
| 0 | Research & planning documents (PRD/SRS/SDD, architecture, threat model) |
| 1 | Bootable minimal kernel |
| 2 | Memory management (PMM/VMM/heap), timer interrupts |
| 3 | **Kernel threads + round-robin scheduler (current)** |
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
  arch/x86_64/        entry stub, exception/IRQ stubs, GDT/IDT, CPUID,
                      MB2 adapter, PIC, PIT timer, VMM
  core/               main, serial, console, printk, panic, string, self-tests
  mm/                 physical frame allocator, kernel heap
  sched/              kernel threads, scheduler, mutex/semaphore
  include/zeno/       kernel headers
docs/                 PRD, SRS, SDD, architecture, ADRs, design, toolchain
tests/                QEMU smoke + exception tests
scripts/              font generation and helper scripts
userspace/ desktop/   reserved for later phases (empty so far)
```

## Safety rules

- Development and testing happen in QEMU only.
- The build never writes to physical disks or changes host boot config.
- Features are only claimed complete after building and testing them.

## License

All rights reserved — see [LICENSE](LICENSE). This repository is public for viewing and evaluation; copying or reuse requires prior written permission. The bitmap font was generated from
DejaVu Sans Mono Bold; see [docs/TOOLCHAIN.md](docs/TOOLCHAIN.md).
