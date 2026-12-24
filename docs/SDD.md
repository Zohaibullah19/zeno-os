# ZENO OS — Software Design Document (SDD)

## 1. Document control

Version 1.0 \| Status: Proposed architecture \| Target: x86-64 QEMU.

## 2. Architecture overview

ZENO OS uses a modular monolithic kernel. Kernel subsystems execute in
privileged mode and communicate through explicit internal interfaces.
Later user-space applications execute in ring 3 and access kernel
services through a system call boundary. This design prioritizes
implementation feasibility and testability while preserving modular
boundaries.

``` mermaid
flowchart TB
    A[Limine bootloader] --> B[Architecture initialization]
    B --> C[Kernel core and diagnostics]
    C --> D[Memory management]
    C --> E[Interrupts and timer]
    C --> F[Scheduler and kernel threads]
    D --> G[User processes and syscalls]
    F --> G
    G --> H[Shell and native applications]
    G --> I[VFS and drivers]
    I --> J[Storage and networking]
    H --> K[Desktop services and window manager]
```

## 3. Major components

| Component          | Responsibility                                        | Dependencies             |
|--------------------|-------------------------------------------------------|--------------------------|
| Boot adapter       | Parse boot information and transfer control to kernel | Limine protocol          |
| Architecture layer | CPU setup, GDT, IDT, paging, context switch           | x86-64                   |
| Kernel core        | Initialization, logging, panic and common utilities   | Boot adapter             |
| Memory manager     | Physical frames, virtual mappings and kernel heap     | Boot memory map          |
| Interrupt manager  | Exceptions, IRQ dispatch and timer handling           | Architecture layer       |
| Scheduler          | Thread lifecycle and round-robin selection            | Timer, memory            |
| Process manager    | Address spaces, executable loading and user threads   | Memory, scheduler        |
| Syscall layer      | Validated user-kernel interface                       | Process manager          |
| VFS                | Filesystem-independent file operations                | Memory, process manager  |
| Driver framework   | Device discovery and device interfaces                | Architecture, interrupts |
| User services      | Shell, applications and desktop services              | Syscalls, VFS            |

## 4. Boot sequence

1.  Firmware loads Limine from the boot image.
2.  Limine loads the kernel ELF and provides boot information.
3.  Assembly entry establishes the required execution environment and
    calls kernel main.
4.  Kernel initializes serial logging and validates boot responses.
5.  Architecture layer initializes CPU tables and exception handlers.
6.  Memory manager parses the memory map and reserves kernel/boot
    regions.
7.  Kernel initializes heap, timer and scheduler.
8.  Kernel creates initial threads and starts scheduling.
9.  Later releases initialize user processes and services.

Failure at any stage invokes a diagnostic panic path. Boot response
pointers are used only within their documented lifetime.

## 5. Memory management design

Physical memory manager tracks page frames using a bitmap initially,
with reserved regions marked unavailable. A page-frame allocation
interface returns aligned physical frames or an explicit failure result.

Virtual memory manager owns page-table operations, permission flags, TLB
invalidation and address-space creation. Kernel mappings and user
mappings are separated. User pages must never be accessible with
supervisor privileges unintentionally.

Kernel heap uses page-backed allocations. Initial implementation may use
a simple free-list allocator with alignment and coalescing. Debug builds
track allocation metadata and detect invalid frees where practical.

Core interfaces (illustrative, not final ABI):

``` c
bool pmm_alloc_frame(uint64_t *out_phys);
void pmm_free_frame(uint64_t phys);
bool vmm_map(uintptr_t virt, uint64_t phys, uint64_t flags);
bool vmm_unmap(uintptr_t virt);
void *kmalloc(size_t size);
void kfree(void *ptr);
```

## 6. Interrupt and exception design

Install IDT entries for CPU exceptions and hardware interrupts. Assembly
stubs save register state and call a common dispatcher. The dispatcher
identifies the vector, records relevant context and invokes the
registered handler.

Timer IRQ handling increments the tick counter, acknowledges the
interrupt controller and requests rescheduling. Context switching occurs
at a documented safe boundary. Interrupt controller selection (PIC or
APIC) must be recorded as an architecture decision and tested in QEMU.

## 7. Scheduler and thread design

Thread control block contains thread ID, state, saved stack/context,
scheduling metadata and owning process reference where applicable.

States: NEW, READY, RUNNING, BLOCKED, TERMINATED.

Round-robin scheduler uses a ready queue. Timer preemption requests a
switch; blocking and yielding also invoke scheduling. Context switch
saves and restores callee state according to the architecture-specific
calling convention and kernel execution model.

``` mermaid
stateDiagram-v2
    [*] --> NEW
    NEW --> READY
    READY --> RUNNING
    RUNNING --> READY: time slice or yield
    RUNNING --> BLOCKED: wait
    BLOCKED --> READY: wake
    RUNNING --> TERMINATED: exit
    TERMINATED --> [*]
```

## 8. Process and system call design

Later releases introduce process control blocks containing process ID,
address-space root, thread list, handle table and exit state. ELF loader
validates all offsets, lengths and segment bounds before mapping.

System calls use a documented x86-64 ABI. Entry saves user context,
switches to a trusted kernel stack and validates syscall number and
arguments. User buffers are copied through bounded helpers rather than
dereferenced blindly.

Proposed initial calls: exit, write, read, open, close, spawn, yield,
getpid and clock. Exact ABI numbers and error conventions must be
versioned.

## 9. Filesystem and driver design

VFS objects include inode-like nodes, directory entries, mount points
and per-process file handles. Filesystem implementations register
operations for lookup, read, write and enumeration. Initial RAM
filesystem is read-only.

Driver framework separates discovery, initialization, interrupt handling
and teardown. QEMU virtual devices are supported first. DMA buffers and
device-provided lengths must be validated; persistent storage uses only
explicit virtual disks.

## 10. Desktop architecture

Desktop runs entirely in user space. A display service owns framebuffer
access through a controlled driver interface. A window manager tracks
window geometry, focus, stacking and input routing. Applications
communicate through a documented local IPC protocol.

Initial rendering uses a software framebuffer and damage rectangles.
Font rendering, input events and window decorations are separate
modules. No network-facing GUI service is required for the MVP.

## 11. Security design

- Kernel/user privilege separation and per-process address spaces.
- Validate syscall numbers, pointers, lengths and executable metadata.
- Default-deny device access where feasible.
- No executable writable user pages by default once protection is
  available.
- Bounded logs and safe diagnostic formatting.
- Explicit virtual disk attachment; no host disk access.
- Threat model covers malformed executables, invalid syscalls, memory
  corruption and hostile virtual-device input.

## 12. Error handling and observability

Use structured serial prefixes: BOOT, MM, IRQ, SCHED, FS, NET and PANIC.
Recoverable operations return explicit errors; unrecoverable kernel
invariants invoke panic. Debug output includes vector, instruction
pointer and available register state. Avoid exposing uninitialized
memory in logs.

## 13. Build and repository design

``` text
zeno-os/
  boot/ kernel/ userspace/ desktop/ assets/
  scripts/ tests/ docs/ toolchain/
  Makefile README.md ROADMAP.md
```

Build stages: compile freestanding objects, link kernel ELF, stage
Limine and kernel files, generate bootable image, launch QEMU, capture
serial logs and run assertions. Exact image format and boot
configuration are pinned after compatibility testing.

## 14. Verification design

- Host-side tests for parsers and data structures where portable.
- Kernel tests for frame allocation, heap and thread lifecycle.
- QEMU smoke tests for boot markers, panic absence and timeout.
- GDB debugging for faults and context-switch failures.
- Regression tests for each resolved defect.
- Experimental workloads with fixed seeds and recorded VM configuration.

## 15. Design decisions and alternatives

Modular monolithic kernel selected for a student-friendly first
implementation. Microkernel architecture remains a research alternative
but introduces additional IPC and service complexity. Bitmap allocator
selected initially for simplicity; buddy allocation can be evaluated
later. Round-robin is the baseline scheduler; priority and adaptive
schedulers require comparative experiments.

## 16. Limitations

This document specifies a proposed design, not a verified
implementation. Toolchain versions, boot protocol details, timer
hardware, ABI and device support must be validated before being treated
as stable. Advanced networking, desktop and security features are phased
and are not MVP deliverables.
