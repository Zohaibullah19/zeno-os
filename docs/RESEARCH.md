# ZENO OS — Research Plan

ZENO OS is designed as a measurable research platform, not only a
bootable kernel. No novelty is claimed before literature review,
baselines, and controlled experiments exist.

## Research directions

1. **AI-assisted OS diagnostics** (user space): classify kernel logs
   and exception reports, suggest likely root causes. Baseline:
   rule-based log triage. Metric: time-to-diagnosis on injected
   faults.
2. **Adaptive CPU scheduling**: compare round-robin (Phase 3
   baseline) against priority/MLFQ and a learned policy on fixed
   workloads. Metrics: turnaround, response time, fairness, context
   switches. Fixed seeds and recorded VM configuration.
3. **Energy-aware scheduling**: estimate energy proxies (active
   cycles, wakeups) per policy in QEMU; report limitations of
   emulation-based energy measurement honestly.
4. **Anomaly detection**: syscall/memory-access traces from Phase 4
   processes; unsupervised detection vs. simple threshold baselines.
5. **Capability-based security**: prototype capability handles for
   files/devices and compare against the Phase 10 permission model.
6. **HCI / accessibility**: keyboard-first desktop navigation and
   contrast evaluation in the Phase 8 desktop.

## Method requirements

- Literature review before any novelty claim; compare against
  existing teaching/research OSes (xv6, Minix, seL4, Redox, Haiku).
- Every experiment records: git commit, QEMU version/config,
  workload, seed, raw measurements, and analysis script.
- Negative results are reported, not hidden.
- AI components run in user space; the kernel exposes counters and
  traces (SRS FR-060/FR-061), not in-kernel inference.

## Milestones

- R0-R1: boot + memory/scheduling counters exposed.
- R2: trace collection for processes/syscalls.
- R3: first controlled scheduler comparison with baseline.
- R4: diagnostics prototype evaluated on fault-injection suite.
- R5: research report with limitations.
