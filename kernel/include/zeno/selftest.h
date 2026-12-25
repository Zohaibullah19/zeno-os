#ifndef ZENO_SELFTEST_H
#define ZENO_SELFTEST_H

/* Phase 2 boot self-tests: PMM, VMM, heap and timer invariants.
 * Prints one [TEST] line per group and panics on any failure, so the
 * QEMU smoke test fails loudly instead of booting a broken kernel. */
void selftest_run_phase2(void);

#endif
