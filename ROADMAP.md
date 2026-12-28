# ZENO OS — Roadmap

Each phase gates on its acceptance criteria: clean build, QEMU boot,
functional tests, documentation update. A phase is not "done" because
code exists; it is done when the tests pass.

## Phase 0 — Research and planning ✅
PRD, SRS, SDD, architecture, threat model, research plan, ADRs.

## Phase 1 — Bootable minimal kernel ✅
GRUB/Multiboot2 boot, long-mode entry, serial + framebuffer consoles,
GDT/IDT with exception diagnostics, CPUID, memory-map report,
automated QEMU smoke and exception tests.
Acceptance: serial log contains `ZENO OS Kernel` and
`System initialization successful.` with no panic.

## Phase 2 — Memory and interrupts ✅ (2026-12-25)
PIT timer interrupt (100 Hz, IRQ0 via remapped 8259 PIC — ADR-0003)
with monotonic tick counter and IRQ dispatch/EOI; bitmap physical
frame allocator from the boot memory map with reserved-region
exclusion and accounting; virtual memory manager (own page tables,
4 GiB identity map, 4 KiB map/unmap with flags, large-page splitting,
TLB invalidation); free-list kernel heap with alignment, coalescing
and invalid/double-free detection. Acceptance met: 42/42 boot
self-test checks pass in QEMU, smoke test asserts the Phase 2
markers, exception test still passes, clean `-Wall -Wextra -Werror`
build.

## Phase 3 — Multitasking and scheduling ✅ (current milestone, 2026-12-28)
Kernel threads (16 max, 16 KiB heap stacks with overflow canary),
context switching on the interrupt return path, preemptive
round-robin scheduler driven by the 100 Hz timer (50 ms quantum),
cooperative yield via software interrupt 0x30, blocking mutex +
counting semaphore with FIFO wait queues, sleep/wake, thread
termination with exit codes and join, idle thread, thread-table
diagnostics (runtime, switch counts, stack high-water). Acceptance
met: two busy worker threads that never yield interleave in the boot
trace under timer preemption alone; mutex counter exact under forced
contention; semaphore producer/consumer and sleep timing verified;
8/8 Phase 3 self-test checks pass in QEMU (ADR-0004).

## Phase 4 — User mode and system calls
Ring-3 processes with separate address spaces, versioned syscall ABI,
user-pointer validation, ELF loader with bounds checking, basic IPC.

## Phase 5 — Storage and filesystem
VFS abstraction, read-only initial RAM filesystem, file descriptors,
directory traversal. Persistent storage only on explicit virtual disks.

## Phase 6 — Shell and core utilities
Native shell: help, clear, echo, ls, cd, cat, mkdir, ps, kill, uptime,
memory, sysinfo, reboot, shutdown — each only when its kernel
dependency exists.

## Phase 7 — Device drivers
PS/2 keyboard/mouse, framebuffer graphics primitives, PCI discovery,
virtio disk/network. QEMU virtual devices first.

## Phase 8 — Graphical desktop environment
Boot splash, login, desktop, taskbar, launcher, window manager, file
explorer, terminal, settings, text editor, system monitor,
notifications, wallpapers. Design system in docs/DESIGN.md.

## Phase 9 — Networking
Ethernet, ARP, IPv4, ICMP, UDP, TCP, DNS, DHCP, basic HTTP client,
tested on QEMU user networking.

## Phase 10 — Security and stability
Permission model, syscall validation hardening, W^X, stack protection,
resource limits, secure logging, fault isolation, authentication.
No production-grade security claims without independent review.

## Phase 11 — Advanced and research features
AI-assisted diagnostics and crash analysis in user space, adaptive /
energy-aware scheduling experiments with recorded baselines, anomaly
detection, capability-based security research. See docs/RESEARCH.md.
