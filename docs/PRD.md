# ZENO OS — Product Requirements Document (PRD)

| Field            | Value                                                     |
|------------------|-----------------------------------------------------------|
| Product          | ZENO OS                                                   |
| Version          | 1.0                                                       |
| Status           | Proposed requirements                                     |
| Product type     | Research-oriented operating system                        |
| Initial target   | x86-64 QEMU virtual machine                               |
| Primary audience | OS developers, software engineering students, researchers |

## 1. Product vision

ZENO OS is a custom, bootable operating system developed from a
freestanding kernel and native user-space components. Its purpose is to
provide an understandable, modular platform for studying operating
system engineering, scheduling, memory management, security, and system
automation. It is not a Linux distribution, desktop theme, or
application hosted by another operating system.

## 2. Problem statement

Commercial operating systems are complex and difficult to modify for
focused experiments. ZENO OS will provide a controlled virtual-machine
environment in which developers can implement, inspect, and compare
kernel mechanisms without modifying the host computer.

## 3. Goals and success criteria

| ID    | Goal                 | Acceptance criterion                                                    |
|-------|----------------------|-------------------------------------------------------------------------|
| PG-01 | Reproducible build   | Clean build produces a bootable image using documented dependencies.    |
| PG-02 | Reliable boot        | QEMU boots the image and emits expected serial initialization output.   |
| PG-03 | Core memory services | Allocator tests pass and allocation/free accounting remains consistent. |
| PG-04 | Multitasking         | At least two kernel threads execute under timer-driven scheduling.      |
| PG-05 | Fault diagnosis      | Deliberate test exception reports vector and diagnostic context.        |
| PG-06 | Regression safety    | Automated smoke tests detect missing boot milestones and timeouts.      |
| PG-07 | Research readiness   | Experiment metrics and baseline are documented before research claims.  |

## 4. Target users

- OS development students: need readable source code and repeatable
  experiments.
- Researchers: need controlled workloads and measurable scheduling or
  memory behavior.
- Systems developers: need a modular base for testing kernel subsystems.

## 5. Product scope

### MVP (first release)

- Limine-based x86-64 boot, kernel entry and serial output.
- Framebuffer text output if supported by the boot protocol.
- CPU exception diagnostics, panic handling, memory-map parsing.
- Physical allocator, kernel heap, timer interrupts and kernel threads.
- Round-robin scheduling, automated QEMU smoke tests and documentation.

### Later releases

- User-mode processes, system calls, ELF loading and process isolation.
- Virtual filesystem, initial RAM filesystem, shell and native
  utilities.
- Keyboard, mouse, virtual disk and network drivers.
- Custom desktop, window manager and basic native applications.
- Research modules for scheduling, diagnostics and security monitoring.

### Out of scope for MVP

- Windows/Linux binary compatibility.
- Production-grade security, package ecosystem and hardware-wide
  compatibility.
- Physical disk installation, bootloader replacement and unrestricted
  host integration.
- AI inference inside the kernel.

## 6. User stories

- US-01: As a developer, I want one documented command to build and boot
  the OS in QEMU.
- US-02: As a student, I want to inspect memory usage and scheduler
  behavior.
- US-03: As a researcher, I want repeatable workloads and recorded
  measurements.
- US-04: As a developer, I want a readable panic report and reproducible
  regression test.
- US-05: As a future user, I want isolated applications and a native
  graphical desktop.

## 7. Product priorities

P0: boot, logging, panic handling, memory, interrupts, kernel threads,
tests. P1: user mode, syscalls, filesystem, shell and virtual drivers.
P2: networking, graphical desktop, native applications and advanced
research modules.

## 8. Non-functional expectations

- Reliability: bounded boot timeout and explicit failure diagnostics.
- Maintainability: subsystem interfaces, code review and architecture
  decision records.
- Security: validate untrusted inputs and preserve privilege boundaries.
- Portability: isolate x86-64 code behind architecture interfaces.
- Performance: measure before optimizing; no fixed performance promise.
- Accessibility: keyboard navigation and readable contrast in later
  desktop releases.

## 9. Risks and mitigations

| Risk                        | Mitigation                                               |
|-----------------------------|----------------------------------------------------------|
| Kernel debugging complexity | Serial logs, QEMU snapshots and GDB                      |
| Toolchain incompatibility   | Pin tested versions and document setup                   |
| Scope expansion             | Gate each phase on acceptance criteria                   |
| Memory corruption           | Allocator invariants, stress tests and debug assertions  |
| Hardware incompatibility    | QEMU-first support and explicit device matrix            |
| False research novelty      | Literature review, baseline and reproducible experiments |

## 10. Release roadmap

R0: bootable kernel and diagnostics. R1: memory, interrupts and kernel
multitasking. R2: isolated user-space processes and shell. R3:
filesystem and virtual device support. R4: networking and graphical
desktop prototype. R5: research experiments and evaluation report.

## 11. Definition of done

A feature is complete only when source code is integrated, build
succeeds, applicable tests pass, documentation is updated, and
limitations are recorded. A release candidate must pass clean-build and
QEMU regression tests.

## 12. Assumptions

Initial deployment uses x86-64 QEMU with a compatible Limine boot
configuration. Exact dependency versions, supported firmware modes and
hardware configurations must be verified during implementation.
