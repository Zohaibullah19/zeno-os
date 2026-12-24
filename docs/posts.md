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
