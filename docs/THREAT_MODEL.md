# ZENO OS — Security Threat Model

Status: Phase 1 baseline. ZENO OS is a research/teaching system; no
production-grade security is claimed.

## Assets

- Kernel integrity and availability inside the VM.
- User process memory and files (from Phase 4/5).
- Host system safety during development (QEMU isolation).

## Trust boundaries

1. **Bootloader → kernel**: boot information (memory map,
   framebuffer) is parsed defensively; invalid Multiboot2 magic or a
   missing info structure panics instead of trusting garbage.
2. **User space → kernel** (Phase 4): syscalls validate numbers,
   pointers, and lengths; user buffers are copied through bounded
   helpers, never dereferenced blindly.
3. **Devices → kernel** (Phase 7): DMA buffers and device-provided
   lengths are validated; persistent storage only on explicitly
   attached virtual disks.
4. **Network → kernel** (Phase 9): parsers treat all input as
   hostile; length checks before every copy.

## Threats and mitigations by phase

| Threat | Mitigation | Phase |
|--------|-----------|-------|
| Malformed boot info | Magic/structure validation, panic on failure | 1 ✅ |
| Kernel fault without diagnostics | IDT handlers print vector/error/RIP/CR2, halt | 1 ✅ |
| Invalid frees / heap corruption | Debug allocator metadata + checks | 2 |
| User process corrupts kernel | Separate address spaces, ring 3, W^X | 4 |
| Malformed ELF loading | Header/offset/bounds validation | 4 |
| Invalid syscall arguments | ABI validation, defined error codes | 4 |
| Hostile virtual-device input | Bounded DMA, length validation | 7 |
| Network parser exploits | Fuzzed parsers, strict bounds | 9 |
| Privilege escalation | Default-deny permissions, capability research | 10-11 |

## Development safety rules

- QEMU-only testing; no physical-disk writes; no host boot changes.
- No fabricated security claims; limitations are documented in
  IMPLEMENTATION_STATUS.md.
