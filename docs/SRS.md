# ZENO OS — Software Requirements Specification (SRS)

## 1. Document control

Version 1.0 \| Status: Proposed \| Product: ZENO OS \| Target: x86-64
QEMU.

Keywords: SHALL indicates a mandatory requirement for the applicable
release. SHOULD indicates a recommended requirement. Planned
requirements do not imply current implementation.

## 2. Purpose and scope

This specification defines observable behavior and verification criteria
for a custom operating system. The initial release provides kernel
initialization, diagnostics, memory management, interrupts, kernel
threading and scheduling. Later requirements define user-space, storage,
networking and graphical capabilities.

## 3. External interfaces

- Boot: Limine protocol and boot-provided memory map/framebuffer
  information.
- Debugging: serial console and QEMU/GDB debug interface.
- Input: virtual keyboard and mouse drivers in applicable releases.
- Storage: read-only boot image and later virtual block devices.
- Network: QEMU-supported virtual network adapter in later releases.
- Build: documented Make targets and cross-compiler toolchain.

## 4. Functional requirements

### 4.1 Boot and diagnostics

| ID     | Requirement                                                                              | Verification                 |
|--------|------------------------------------------------------------------------------------------|------------------------------|
| FR-001 | System SHALL boot from a generated bootable image in supported QEMU configuration.       | Boot smoke test              |
| FR-002 | Kernel SHALL initialize architecture state before enabling normal interrupt handling.    | Boot log and code inspection |
| FR-003 | System SHALL provide serial output for initialization and errors.                        | Captured serial log          |
| FR-004 | Panic handler SHALL display a reason and available diagnostic context, then halt safely. | Deliberate panic test        |
| FR-005 | Exception handler SHALL report exception vector and instruction context when available.  | Controlled exception test    |

### 4.2 Memory management

| ID     | Requirement                                                                                           | Verification            |
|--------|-------------------------------------------------------------------------------------------------------|-------------------------|
| FR-010 | Physical allocator SHALL initialize from usable boot memory-map regions and exclude reserved regions. | Map and allocator tests |
| FR-011 | Physical allocator SHALL allocate and release aligned page frames.                                    | Allocation test         |
| FR-012 | Virtual memory subsystem SHALL map and unmap pages with appropriate flags.                            | Mapping test            |
| FR-013 | Kernel heap SHALL provide allocation and deallocation with defined alignment.                         | Heap test               |
| FR-014 | Debug build SHALL detect invalid frees or allocation inconsistencies where feasible.                  | Negative tests          |

### 4.3 Interrupts and scheduling

| ID     | Requirement                                                                                | Verification             |
|--------|--------------------------------------------------------------------------------------------|--------------------------|
| FR-020 | Kernel SHALL initialize exception and interrupt descriptor tables.                         | Boot and exception tests |
| FR-021 | Timer interrupt SHALL increment a monotonic kernel tick counter.                           | Timer test               |
| FR-022 | Kernel SHALL support creation and termination of kernel threads.                           | Thread lifecycle test    |
| FR-023 | Scheduler SHALL execute at least two runnable kernel threads using round-robin scheduling. | Scheduling trace         |
| FR-024 | Scheduler SHALL avoid selecting terminated threads.                                        | Regression test          |
| FR-025 | Synchronization primitives SHALL document interrupt and concurrency constraints.           | Review and stress tests  |

### 4.4 User mode and system calls (later release)

| ID     | Requirement                                                              | Verification         |
|--------|--------------------------------------------------------------------------|----------------------|
| FR-030 | Kernel SHALL support ring-3 user processes with separate address spaces. | Isolation test       |
| FR-031 | Kernel SHALL expose a versioned system call interface.                   | ABI conformance test |
| FR-032 | Kernel SHALL validate user pointers before accessing user memory.        | Invalid-pointer test |
| FR-033 | Loader SHALL validate executable headers and bounds before loading.      | Malformed ELF test   |
| FR-034 | Kernel SHALL return defined error codes for invalid system calls.        | API test             |

### 4.5 Filesystem and shell (later release)

| ID     | Requirement                                                                                              | Verification            |
|--------|----------------------------------------------------------------------------------------------------------|-------------------------|
| FR-040 | VFS SHALL provide file, directory and mount abstractions.                                                | VFS tests               |
| FR-041 | System SHALL support a read-only initial filesystem.                                                     | Boot and file-read test |
| FR-042 | Shell SHALL support help, echo, ls, cd, cat, ps and system information commands when dependencies exist. | Shell integration tests |
| FR-043 | Persistent writes SHALL be restricted to an explicitly attached virtual disk.                            | VM integration test     |

### 4.6 Drivers, networking and desktop (later release)

| ID     | Requirement                                                                                    | Verification                    |
|--------|------------------------------------------------------------------------------------------------|---------------------------------|
| FR-050 | Driver layer SHALL expose device-specific initialization and error reporting.                  | Driver tests                    |
| FR-051 | Keyboard and mouse input SHALL be delivered to user-space input services.                      | Input test                      |
| FR-052 | Network subsystem SHALL support staged Ethernet, ARP, IPv4, ICMP, UDP and TCP implementations. | Protocol tests                  |
| FR-053 | Desktop SHALL provide framebuffer rendering, window management and application launching.      | GUI integration test            |
| FR-054 | Graphical applications SHALL execute in user mode rather than kernel mode.                     | Architecture and isolation test |

### 4.7 Research and administration

| ID     | Requirement                                                                    | Verification           |
|--------|--------------------------------------------------------------------------------|------------------------|
| FR-060 | System SHALL expose documented counters for scheduling and memory experiments. | Metrics test           |
| FR-061 | Experiment tooling SHALL record configuration, workload and measurements.      | Reproducibility review |
| FR-062 | System SHALL distinguish experimental features from stable features.           | Release checklist      |

## 5. Non-functional requirements

| ID      | Requirement                                                                         |
|---------|-------------------------------------------------------------------------------------|
| NFR-001 | Build SHALL be reproducible with documented pinned dependencies.                    |
| NFR-002 | Automated boot tests SHALL fail on timeout or missing expected serial markers.      |
| NFR-003 | Kernel SHALL not depend on hosted standard libraries.                               |
| NFR-004 | Architecture-specific code SHALL be separated from generic kernel services.         |
| NFR-005 | User-space faults SHALL not silently corrupt kernel memory.                         |
| NFR-006 | Privileged operations SHALL be restricted to kernel mode.                           |
| NFR-007 | Documentation SHALL describe supported configurations and known limitations.        |
| NFR-008 | Tests SHALL include normal, boundary and invalid-input cases where applicable.      |
| NFR-009 | Research claims SHALL be backed by recorded measurements and a documented baseline. |
| NFR-010 | GUI SHOULD support keyboard navigation and accessible contrast.                     |

## 6. Constraints

- Initial architecture: x86-64.
- Primary emulator: QEMU.
- Kernel: freestanding C and assembly; limited C++ only with documented
  runtime constraints.
- Bootloader: Limine, version pinned after compatibility verification.
- No physical-disk writes or host boot configuration changes.
- No claim of production-grade security or hardware compatibility.

## 7. Acceptance and test strategy

Unit tests cover allocator invariants, data structures and parsers.
Integration tests cover boot, timer interrupts, thread scheduling and
later user-space execution. QEMU smoke tests capture serial output and
fail on missing milestones, panic or timeout. Fault-injection tests run
only in disposable virtual machines.

## 8. Traceability

| Product goal | Requirements                   |
|--------------|--------------------------------|
| PG-01, PG-02 | FR-001–FR-005, NFR-001–NFR-002 |
| PG-03        | FR-010–FR-014                  |
| PG-04        | FR-020–FR-025                  |
| PG-05        | FR-004–FR-005                  |
| PG-06        | NFR-002, NFR-008               |
| PG-07        | FR-060–FR-062, NFR-009         |

## 9. Open decisions

Pin toolchain and Limine versions after testing. Select timer
implementation, physical allocator algorithm, executable ABI and
filesystem format through documented architecture decisions before their
respective implementation phases.
