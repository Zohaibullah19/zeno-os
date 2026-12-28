# ZENO OS — LinkedIn post draft (Phase 1 milestone)

> Final post. Repository is public (all rights reserved). Attach
> `docs/zeno-os-demo.mp4`.

---

I just booted my own operating system. 🖥️

Meet **ZENO OS** — a custom x86-64 operating system I'm building from
scratch. Not a Linux theme. Not a desktop app pretending to be an OS.
A real bootable kernel, written in freestanding C and assembly, with
no hosted libc underneath.

Phase 1 milestone is complete and verified in QEMU:

✅ GRUB Multiboot2 boot → paging setup → 64-bit long mode
✅ Own GDT + IDT with 32 CPU exception handlers and diagnostics
✅ Serial + framebuffer consoles with a custom boot banner
✅ CPUID detection (vendor, brand, features) and boot memory-map parsing
✅ Automated QEMU smoke test + a deliberate-exception fault-injection
   test, run on every build

The serial log ends with the line every OS developer wants to see:
"System initialization successful."

This is week one of a long roadmap: memory management, timer
interrupts, kernel threads and scheduling next — then user mode,
system calls, a filesystem, a shell, drivers, a graphical desktop,
and networking. The long-term goal is a research platform for
scheduling and AI-assisted OS diagnostics.

Building an OS teaches you what frameworks hide: paging, interrupts,
calling conventions, and why "it works on my machine" means nothing
at ring 0.

Repository: https://github.com/Zohaibullah19/zeno-os

Follow along — I'll share each phase as it lands.

#OperatingSystems #KernelDevelopment #SystemsProgramming #x86_64
#QEMU #CProgramming #SoftwareEngineering #BuildInPublic

---

## Roman Urdu summary (for Zohaib)

ZENO OS ka Phase 1 mukammal hai: apna banaya hua kernel QEMU mein
boot hota hai, screen par ZENO OS ka banner aur boot log aata hai,
serial par "System initialization successful." print hota hai, aur
automated tests pass hain. Agla phase memory management, timer aur
multitasking hai. Repo public hai lekin copy ki ijazat nahi
(all rights reserved); LinkedIn post mein video aur repo link lagega.

---

# ZENO OS — LinkedIn post draft (Phase 2 milestone, 2026-12-25)

> Attach `docs/zeno-os-phase2-demo.mp4`. Post in the evening window
> (analytics: Fri 2026-12-25 ~8:00 PM PKT; inference from audience
> location + Friday timing, not a LinkedIn-provided optimum).

---

Phase 2 of my own operating system is complete. 🖥️

**ZENO OS** — a custom x86-64 OS I'm building from scratch in
freestanding C and assembly — now manages its own memory and time:

✅ Bitmap physical frame allocator built from the boot memory map
   (254 MiB managed, reserved regions excluded, double-free rejected)
✅ Virtual memory manager: own page tables, 4 KiB map/unmap with
   permission flags, large-page splitting, TLB invalidation, NX
✅ Kernel heap: free-list with coalescing, alignment, realloc, and
   invalid/double-free detection
✅ Hardware interrupts live: 8259 PIC remapped, IRQ dispatch with
   EOI, and a 100 Hz PIT timer driving a monotonic tick counter
✅ 42/42 boot self-test checks pass on every boot, and the automated
   QEMU smoke test asserts every milestone line

The boot log still ends with the line I want to see:
"System initialization successful." — followed by uptime ticking
every second.

Honest limits: identity-mapped kernel, legacy PIC/PIT (APIC comes
later), single CPU. Next phase: kernel threads and a round-robin
scheduler.

Repository: https://github.com/Zohaibullah19/zeno-os

Follow along — I share each phase as it lands.

#OperatingSystems #KernelDevelopment #SystemsProgramming #x86_64
#QEMU #CProgramming #SoftwareEngineering #BuildInPublic

---

# ZENO OS — LinkedIn post draft (Phase 3 milestone, 2026-12-28)

> Attach `docs/zeno-os-phase3-demo.mp4`.

---

Phase 3 of my own operating system is complete. 🖥️

**ZENO OS** — a custom x86-64 OS I'm building from scratch in
freestanding C and assembly — can now run multiple kernel threads
at the same time:

✅ Preemptive round-robin scheduler: the 100 Hz timer switches
   threads every 50 ms, on the interrupt return path
✅ Kernel threads with their own 16 KiB stacks, exit codes and
   blocking join — plus an idle thread and thread-table diagnostics
✅ Blocking mutex + counting semaphore with FIFO wait queues,
   and timer-driven sleep/wake
✅ Proof in the boot log: two busy workers that never yield still
   interleave line by line under preemption alone; a mutex counter
   lands exactly on 1000 under forced contention
✅ 8/8 Phase 3 self-tests pass, on top of 42/42 memory + timer checks

The boot log still ends with the line I want to see:
"System initialization successful."

Honest limits: single CPU, no priorities yet, ring-0 threads only.
Next phase: ring-3 user mode and system calls.

Repository: https://github.com/Zohaibullah19/zeno-os

Follow along — I share each phase as it lands.

#OperatingSystems #KernelDevelopment #SystemsProgramming #x86_64
#QEMU #CProgramming #SoftwareEngineering #BuildInPublic #ZohaibUllah
