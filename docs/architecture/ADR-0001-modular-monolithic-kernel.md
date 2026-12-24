# ADR-0001: Modular monolithic kernel

Status: Accepted (2026-12-24)

## Context

ZENO OS is a research-oriented teaching OS built incrementally by a
small team. The first implementation must reach a bootable, testable
kernel quickly while keeping subsystem boundaries clean enough for
later scheduling, memory, and security experiments.

## Decision

Use a **modular monolithic kernel**: all kernel subsystems run in
ring 0 in one address space, but each subsystem exposes a narrow
header interface under `kernel/include/zeno/` and architecture code
is isolated under `kernel/arch/x86_64/`. User space (Phase 4+) runs
in ring 3 behind a validated syscall boundary. The desktop and any
AI-assisted services run in user space, never in the kernel.

## Consequences

- Fastest path to a working, measurable system; direct function calls
  instead of IPC for kernel-internal communication.
- A kernel bug can corrupt the whole system; mitigated by exception
  diagnostics, assertions, allocator debug checks (Phase 2), and
  QEMU fault-injection tests.
- Microkernel/hybrid designs remain documented research alternatives;
  the boot-adapter and subsystem interfaces keep a future split
  possible without rewriting the core.
