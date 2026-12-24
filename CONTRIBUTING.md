# Contributing to ZENO OS

ZENO OS is a research-oriented, phase-gated operating system project.
Contributions are welcome if they keep the project honest and testable.

## Ground rules

1. **Small, testable milestones.** One subsystem change per pull
   request, with build + QEMU boot verification.
2. **No placeholders as features.** If it is not implemented and
   tested, mark it Planned in IMPLEMENTATION_STATUS.md.
3. **QEMU first.** Never test risky hardware code on a physical disk
   or host boot configuration.
4. **Warnings are errors.** The kernel builds with `-Wall -Wextra
   -Werror`; keep it that way.
5. **Document decisions.** Architecture choices get an ADR in
   docs/architecture/.
6. **Update the status file.** Every merged feature updates
   IMPLEMENTATION_STATUS.md and CHANGELOG.md.

## Development loop

```bash
make iso    # build bootable ISO
make test   # QEMU smoke test (must pass)
make run    # boot interactively, serial on stdio
```

## Commit messages

Use imperative, scoped messages, e.g.
`kernel: add PIT timer interrupt and tick counter`.
