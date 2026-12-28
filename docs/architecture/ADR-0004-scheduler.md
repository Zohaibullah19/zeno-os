# ADR-0004: Preemptive round-robin scheduler, switches on the IRQ return path

Date: 2026-12-28 · Status: accepted (Phase 3)

## Context

Phase 3 needs kernel threads with preemption driven by the existing
100 Hz PIT timer (ADR-0003). The IRQ stubs already push every
general-purpose register and return with `iretq`, which is exactly
the full CPU state a ring-0 thread switch needs.

## Decision

- **One switch mechanism.** `irq_dispatch()` returns the stack
  pointer to resume (0 = keep current). After handling the IRQ and
  sending EOI, it asks the scheduler whether the running thread's
  quantum expired; if so, the stub loads the next thread's saved
  stack pointer and the normal pop/`iretq` sequence resumes it where
  it was interrupted.
- **Cooperative yield uses the same path.** `thread_yield()` raises
  software interrupt `0x30`, whose stub builds the identical frame.
  There is no separate callee-saved-only switch function to keep
  consistent with the preemptive one.
- **New threads get a fabricated interrupt frame** whose RIP is a
  trampoline; entry function and argument travel in callee-saved
  registers r12/r13, restored by the stub's pop sequence. Returning
  from the entry function is an implicit `thread_exit(0)`.
- **Round-robin, fixed quantum.** 5 ticks (50 ms) per thread, next
  READY thread in table order; the idle thread runs only when
  nothing else can. No priorities yet — they arrive with user mode
  (Phase 4) if measurements justify them.
- **Blocking primitives** (mutex, counting semaphore, join, sleep)
  mark the current thread BLOCKED/SLEEPING and yield; wakeups flip
  it back to READY. Short table critical sections use cli/sti
  (single CPU). A woken waiter re-checks its condition, so lost or
  stolen wakeups are harmless.
- **Stack safety.** Each thread stack is a 16 KiB heap block filled
  with a pattern, a canary at the bottom checked when the stack is
  reaped, and a high-water estimate in the diagnostics dump. Dead
  stacks are freed by the scheduler while running on another
  thread's stack, never their own.

## Consequences

- Switch cost is a full register save/restore even for yields;
  acceptable at this scale and far simpler to verify.
- `kprintf` masks interrupts for one call so concurrent thread log
  lines never interleave character-wise.
- No SMP, no priorities, no priority inheritance: a low-priority
  mutex holder can delay waiters for at most one quantum per holder
  in round-robin order. Revisit in Phase 10 (hardening).
- Thread slots are freed only after join + stack reap; unjoined
  dead threads hold their slot (documented in `thread.h`).
