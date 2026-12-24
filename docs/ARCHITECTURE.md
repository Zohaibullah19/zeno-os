# ZENO OS — Architecture

## Selected architecture: modular monolithic kernel

Kernel subsystems run in privileged mode but communicate through
explicit internal interfaces (headers under `kernel/include/zeno/`).
User-space applications will run in ring 3 from Phase 4 and reach the
kernel only through the system-call boundary. See
[ADR-0001](architecture/ADR-0001-modular-monolithic-kernel.md).

### Why not the alternatives (for the first implementation)

| Architecture | Strengths | Why not first |
|--------------|-----------|---------------|
| Monolithic | Fast, simple, one address space | Less fault isolation — mitigated by modular boundaries |
| Microkernel | Strong isolation, small TCB | IPC + service complexity slows a first bootable system |
| Hybrid | Mix of both | Inherits both design burdens before basics work |
| Exokernel | Maximum application control | Research-grade complexity, weak starting point |

## Subsystems

| # | Subsystem | Purpose | Phase | Status |
|---|-----------|---------|-------|--------|
| 1 | Boot adapter | Parse bootloader info into `zeno_boot_info_t` | 1 | Implemented (Multiboot2) |
| 2 | Kernel core | Init sequence, logging, panic | 1 | Implemented |
| 3 | HAL (x86_64) | Entry, paging bootstrap, GDT/IDT, CPUID | 1 | Implemented (basic) |
| 4 | Interrupts | Exception reporting; timer/IRQ later | 1-2 | Exceptions done, timer planned |
| 5 | Memory | PMM, VMM, heap | 2 | Planned |
| 6 | Scheduler | Kernel threads, round-robin | 3 | Planned |
| 7 | Syscalls | Ring-3 boundary, ABI | 4 | Planned |
| 8 | VFS | Files, directories, mounts | 5 | Planned |
| 9 | Drivers | Serial/FB now; keyboard, PCI, disk, net later | 1/7 | Partial |
| 10 | Networking | Ethernet → TCP/IP | 9 | Planned |
| 11 | Security | Permissions, validation, isolation | 4/10 | Planned |
| 12 | Graphics | Framebuffer console now; compositor later | 1/8 | Partial |
| 13 | Desktop | Window manager, apps (user space) | 8 | Planned |
| 14 | Services | Shell, system services | 6 | Planned |
| 15 | Dev tools | Build, QEMU tests, CI | 1 | Implemented |

## Boot sequence (Phase 1, verified)

1. GRUB loads the kernel ELF (Multiboot2) at 1 MiB, sets a
   1280x720x32 framebuffer if available, and jumps to `_start` in
   32-bit protected mode with the Multiboot2 magic + info pointer.
2. `entry.S` saves boot registers, builds identity-mapped page tables
   for 4 GiB (2 MiB pages), enables PAE and long mode, loads a
   bootstrap GDT, and far-jumps into 64-bit code.
3. `kmain()` initializes serial logging, parses Multiboot2 tags
   (bootloader name, memory map, framebuffer) into the normalized
   boot-info structure, and initializes the framebuffer console.
4. The kernel installs its own GDT and IDT (32 exception vectors),
   detects the CPU via CPUID, reports usable RAM, prints
   `System initialization successful.`, and halts.

## Key interfaces

- `zeno_boot_info_t` — bootloader-independent boot data. Swapping the
  bootloader means writing one new adapter, not touching the core.
- `kprintf` / `kprintf_color` — formatted output to serial +
  framebuffer. Serial is the test oracle.
- `exception_handler(frame)` — single entry for all CPU exceptions.
- `console_*` — framebuffer drawing primitives + log area.

## Memory layout (Phase 1)

Identity-mapped (virtual == physical), kernel loaded at 1 MiB.
Page tables, boot stack (64 KiB) and IDT/GDT live in kernel BSS/data.
A higher-half layout is evaluated in Phase 2 alongside the VMM.
