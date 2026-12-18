# AGENTS.md — FreeLSSD / XUL Project Instructions

Last repository inspection: 2026-12-18  
Repository: `lukasbia/FreeLSSD-Source`  
Default branch: `main`  
Inspected main HEAD: `e0103016e95f24537e4c27591c007463a318bc5e`

This file is the project hand-off for Codex and all coding agents. Read it before editing. Also read the nearest subsystem README and any nested `AGENTS.md` before changing that subtree. In particular, `kernel/xul/linux/AGENTS.md` contains upstream Linux AI-contribution rules and must be followed for all Linux-tree work.

## 1. Project identity and intended architecture

FreeLSSD is the operating-system project. **XUL** is its kernel. **fBoot** is the planned native UEFI boot manager/loader. The FreeLSSD user space, GUI, native frameworks, services and utilities are L,Studio-owned project components, but they are not present as a complete user-space tree in this repository snapshot.

Intended architecture:

- **Mach** is the microkernel foundation: task/thread model, scheduler, IPC, synchronization and VM/pmap primitives; Mach-native drivers remain supported.
- **Linux** is a source pool and compatibility environment for selected hardware drivers. Preserve upstream Linux driver source and implement the kernel APIs each selected driver requires. Linux is not the FreeLSSD user-space environment or the BSD networking/filesystem owner.
- **BSD / FreeBSD** supplies the intended networking, sockets, routing, VFS/filesystems, POSIX-facing kernel semantics and Unix services. Adapt selected components to XUL contracts; do not link a second complete kernel.
- **XUL-owned code** coordinates boot hand-off, platform primitives, physical-device ownership, I/O streams, subsystem lifecycle, adapters and stable kernel interfaces.
- **fBoot** will own UEFI boot policy, kernel image validation/loading, memory-map normalization, architecture setup and hand-off. Limine is currently the temporary boot path.
- **FreeLSSD user space** is above XUL. Do not confuse BSD kernel code with the FreeLSSD UI/framework/user-space implementation.

XUL is a hybrid Mach/BSD kernel with a Linux driver compatibility environment. It is not three complete kernels concatenated together. Every global resource must have one owner. A physical device may be bound to one Mach-native or Linux driver at a time.

## 2. Repository map

Root:
- `README.md`: project overview and top-level development checks.
- `LICENSE`: repository Apache-2.0 license; this does not replace licenses of imported upstream files.
- `L,Studio_LICENSE`: L,Studio legal notice.
- `fboot/`: native loader design and current ELF64 validation foundation.
- `kernel/xul/`: XUL source, imported upstream source pools, interfaces, tests and build.
- `scripts/import-xul-sources.sh`: manually dispatched upstream source importer; destructive to imported destination trees.
- `scripts/rebrand-xul.sh`: one-shot XIUL-to-XUL migration helper; not a routine build step.
- `tools/xiul/verify-sources.sh`: legacy source/submodule verifier for an earlier repository layout; it checks `vendor/*` and `.gitmodules`, not the current `kernel/xul/*` layout. Do not treat it as the current XUL build/test command.
- `.github/workflows/`: XUL CI, fBoot CI, source import, rebrand and source audit workflows.

Within `kernel/xul/`:
- `ARCHITECTURE.md`, `README.md`, `INTEGRATION-STATUS.md`: architecture, build notes and honest implementation status.
- `xul.toml`: source ownership/integration manifest.
- `UPSTREAM-SOURCES.txt`: imported upstream repository URLs and pinned commit IDs. Update only when source imports actually change.
- `boot/`: versioned boot contract, Limine adapter, architecture entry assembly, linker scripts and image packaging.
- `core/`: XUL kernel entry/orchestration, subsystem lifecycle, device registry, physical allocator, IPC bootstrap, PCI, runtime and exception coordination.
- `include/xul/`: common kernel interfaces and ABI contracts.
- `platform/x86_64/`, `platform/arm64/`: architecture-specific early platform/PCI/exception code.
- `io/`: XUL-owned bounded I/O stream primitive.
- `compat/linux/`: XUL-owned Linux PCI and network adapters; this is not yet a complete Linux kernel API environment.
- `bsd/net/`: XUL-owned network interface/protocol dispatch boundary.
- `bsd/nke/`: XUL-owned network-kernel-extension packet hooks.
- `bsd/vfs/`: XUL-owned mount/vnode/file contract.
- `bsd/posix/`: syscall dispatch and per-process file-descriptor operations.
- `bsd/secure/`: XUL MAC policy dispatcher and label-rule policy.
- `mach/`: imported selected XNU `osfmk/` subtree from `lstudiolab/darwin-xnu`; present source is NOT integrated into the current XUL link.
- `linux/`: imported Linux source tree; selected upstream drivers are NOT yet built/run against a complete XUL compatibility layer.
- `freebsd/`: imported FreeBSD source tree; its networking and VFS/filesystem implementations are NOT yet adapted/linked.
- `tests/`: host regression tests for XUL-owned code. The test list is in the Makefile.

The current XUL build intentionally links XUL-owned sources only. Presence of source under `mach/`, `linux/` or `freebsd/` is not evidence of integration.

## 3. Source ownership and non-negotiable design rules

1. **Mach owns core microkernel semantics.** Do not add competing XUL schedulers, task/thread systems, address-space managers or general IPC owners that conflict with the planned Mach implementation. The current XUL IPC code is explicitly a bounded bootstrap transport, not full Mach IPC.
2. **Linux source stays upstream in `kernel/xul/linux/`.** Do not copy Linux drivers into a parallel home-grown driver tree. Build compatibility APIs in `compat/linux/` and platform/device contracts, then port selected drivers in dependency order.
3. **BSD owns networking and filesystems.** Linux NIC drivers provide hardware TX/RX through `compat/linux/net.c`; BSD networking remains the intended protocol stack. Do not substitute Linux networking.
4. **One physical device, one active driver owner.** Probe, bind, remove and hand-off must be serialized. All MMIO, port I/O, DMA, IRQ, PCI/USB resources and power/reset operations must be mediated by XUL contracts.
5. **Upstream source is not integrated merely because it exists.** For every port, record source revision, dependencies, build proof, runtime tests and licensing.
6. **Preserve all upstream copyright, SPDX and license notices.** Review per-file licenses and linking obligations before modifying, copying or distributing imported code. Do not rebrand upstream code wholesale.
7. **Do not claim bootability or production readiness from host tests or object/ELF builds.** The x86_64 QEMU test currently proves early bootstrap only.
8. **Kernel/user boundary:** syscall arguments and user pointers must eventually be validated/copied through explicit copyin/copyout mechanisms. Existing POSIX descriptor helpers use kernel buffers and are not a complete syscall ABI.
9. **MAC identifiers must be kernel-derived.** Never accept subject or object IDs from userspace. Keep fail-closed behavior, deny-overrides and trusted kernel-only entry points.
10. **Fixed-capacity registries and early boot code:** honor capacity errors, integer-overflow checks, lifetime rules and documented external-serialization assumptions. Do not silently turn bounded structures into unbounded allocations.

## 4. Current implementation: what exists and what does not

### XUL-owned code currently present

- Subsystem manager: dependency/phase validation, cycle detection, ordered startup, reverse shutdown and failure rollback.
- Boot hand-off: versioned `xul_boot_info_t` ABI v2; Limine adapter copies memory-map entries into a bounded contiguous array.
- Physical memory: fixed-capacity bootstrap physical-page extent allocator; accepts conventional memory regions, aligns/coalesces extents, allocates/releases contiguous pages and tracks statistics. It is not a pmap, page-table manager, virtual allocator or DMA allocator.
- Platform: x86_64 serial/IDT/legacy PIC+PIT path and AArch64 exception-vector/PL011/ECAM primitives.
- PCI/device: basic enumeration, BAR sizing, device/driver matching, probe/bind/remove and architecture config-space backends. MMIO mapping, IRQ routing and DMA are incomplete.
- IPC: bounded, nonblocking, generation-tagged message-port bootstrap transport with one receiving owner; not full Mach IPC or task/thread integration.
- I/O stream: bounded caller-backed SPSC byte ring with nonblocking partial transfers.
- Linux compatibility: narrow PCI registration bridge and Linux `net_device`-style TX/RX bridge; no general Linux kernel API environment and no real upstream driver run.
- BSD networking: interface/protocol dispatch; NKE hooks are invoked on ingress/egress and can edit/drop packets. Not a port of FreeBSD mbufs, TCP/IP, sockets, routing, ARP/ND or netisr.
- VFS: mount/open/read/write/close contracts and vnode operations; not FreeBSD VFS or a complete filesystem.
- POSIX: syscall dispatch table and bounded per-process FD table with VFS operations; no full process/thread model, user-memory validation, signals, pipes, sockets or complete POSIX ABI.
- MAC: built-in label-rule policy, default deny, deny-overrides, unresolved vnode labels denied, VFS open/read/write/execute checks and POSIX subject-aware FD checks. Policy rules currently have no persistent storage or signed boot provisioning. With no grants, non-kernel file access is intentionally denied.
- fBoot: pure host-testable ELF64 validation foundation (ELF class/data/type/machine, program-header bounds, load segment bounds/overlap, W^X and executable entry checks). No UEFI executable, firmware protocol implementation, physical loader, page-table transition or verified XUL hand-off exists yet.

### Explicitly incomplete

- Mach source selection/dependency manifest, build integration, VM/pmap, task/thread bootstrap, scheduler and full Mach IPC.
- Page tables, virtual memory, full exception recovery, APIC/GIC interrupt routing, architected timers on AArch64, SMP and full firmware discovery/ACPI/Device Tree parsing.
- Real MMIO mapping, DMA API, IRQ lifecycle, PCI/USB resource management and hotplug synchronization.
- Working Linux driver compatibility layers (memory, DMA, IRQ, locks, atomics, wait queues, timers, workqueues, power management, buses) and first real upstream PCI/USB/network/storage/graphics/input driver.
- FreeBSD mbuf/protocol/socket/routing stack adaptation and actual filesystem integration.
- Complete POSIX process model, user-copy boundary, credentials, signals and syscall ABI.
- MAC persistent vnode labels, signed policy loader, safe boot policy provisioning, credential lifecycle, syscall-wide mediation, device/network hooks, audit records and authenticated policy management.
- NKE module ABI versioning, callback lifetime/reference tracking, synchronization and safe unload.
- fBoot UEFI app, robust ExitBootServices retry path, memory map, architecture page tables, firmware/QEMU boot tests on both targets.
- AArch64 QEMU runtime verification, storage/network/filesystem end-to-end tests and physical hardware validation.
- FreeLSSD user-space/GUI/framework integration is outside the current implemented source tree.

## 5. Build and verification commands

Run from repository root:

```sh
# XUL source layout and required-file audit
make -C kernel/xul source-audit

# All XUL-owned host regression tests
make -C kernel/xul test

# Freestanding architecture builds and final ELF links
make -C kernel/xul arch-build

# Individual architecture builds
make -C kernel/xul x86_64-build
make -C kernel/xul arm64-build CC_ARM64=aarch64-linux-gnu-gcc LD_ARM64=aarch64-linux-gnu-ld

# Limine ISO images (requires curl, sha256sum, tar, make, xorriso;
# AArch64 also requires the cross compiler/linker above)
make -C kernel/xul limine-image-x86_64
make -C kernel/xul limine-image-arm64 CC_ARM64=aarch64-linux-gnu-gcc LD_ARM64=aarch64-linux-gnu-ld

# fBoot host ELF64 validation tests
make -C fboot test

# Remove generated XUL/fBoot build outputs
make -C kernel/xul clean
make -C fboot clean
```

XUL CI is `.github/workflows/xul.yml`: source audit -> host tests -> x86_64 ELF -> AArch64 ELF -> x86_64 ISO -> AArch64 ISO -> x86_64 QEMU smoke -> artifact upload. QEMU smoke expects the early bootstrap log to show memory allocator online, PCI enumeration and PIT timer interrupt, then times out intentionally in the idle loop. A timeout with all required log milestones is PASS, not a failed boot. This does not prove a complete running OS.

fBoot CI is `.github/workflows/fboot.yml` and currently runs `make -C fboot test` only.

## 6. Latest known verification state (do not overstate)

Inspected `main` HEAD is `e0103016e95f24537e4c27591c007463a318bc5e`.

- XUL CI run **50220992276** passed at older commit `d820f532e3b5dd3c11288f4442e70f42fabf5efb`, including host tests, x86_64/AArch64 ELF links, both Limine ISOs, x86_64 early-bootstrap QEMU smoke and artifact upload. This run predates the latest MAC hardening.
- XUL CI run **50221514339** failed at commit `756a40a3a628db18a858c965edbd5938f166bd67` during host tests because `kernel/xul/tests/test_mac_rules.c` contained a literal backslash-n sequence. Architecture/image/QEMU steps were skipped.
- The test was corrected in commit `780d6c6e98280b072f13c66cdd6498f0db215ee1`; later commits added reserved MAC rule-label validation and updated status documentation.
- No CI run was found for the corrected current HEAD `e0103016...`. **The current tree is unverified.** Run the complete checks and fix all failures before reporting a pass.
- A known documentation hygiene defect remains: `kernel/xul/ARCHITECTURE.md` and `kernel/xul/INTEGRATION-STATUS.md` contain literal `\\n` text in a few places where actual line breaks were intended. Fix carefully as part of documentation cleanup, without changing technical meaning.

## 7. Branch and history warning

The default branch is `main`. There is also a legacy branch `xiul/boot-memory-foundation` at `688c67532858c7175dcfae3c29df66202c7a8bf6`. At inspection it was **5 commits ahead and 276 commits behind** main, diverged from an old `kernel/xiul/` layout, and its unique changes were an earlier physical-memory allocator and related tests/docs. Main already contains the newer XUL-named allocator under `kernel/xul/core/memory.c`. Do not merge that branch wholesale. If a unique fix is relevant, compare and port it deliberately after reviewing current main.

The source-import workflow `.github/workflows/import-xul-sources.yml` is manual and has write permission. `scripts/import-xul-sources.sh` deletes and replaces the contents of `kernel/xul/mach`, `linux` and `freebsd` with fresh upstream trees. Do not run it as a normal sync/build step and do not store XUL-owned modifications inside those vendor directories.

## 8. Four-agent coordination protocol

Four agents may work in this same repository. Avoid conflicting edits and lost work:

1. Before editing, inspect `git status --short`, current branch and HEAD. Never assume another agent has not changed the tree.
2. Each agent must claim a bounded task and list exact files/directories it owns. Do not edit another agent's files without coordinating first.
3. Prefer separate branches/worktrees for parallel work. If agents share one worktree, serialize commits and never run `git reset --hard`, `git clean -fd`, force-push or broad checkout commands that can discard another agent's uncommitted work.
4. Do not have two agents edit the same header, Makefile, architecture/status document or test file simultaneously. Shared interface changes must be agreed first; update dependent callers/tests/docs in the same task.
5. Keep commits small and scoped. Before committing, inspect `git diff --check`, `git diff --stat`, and the complete diff. Re-read the changed files after the commit.
6. Do not claim tests ran unless they were actually executed. Record exact commands, architecture/toolchain, commit SHA and result. If a test fails, preserve the failure details and fix/re-run before reporting completion.
7. Rebase/merge only after checking the current branch head and preserving all other agents' commits. Never force-update `main`.
8. At hand-off, report: commit SHA, files changed, tests actually run, test failures/unverified areas, and the next concrete task. Update this file only when durable project facts or build/test instructions change.

Suggested non-overlapping work split:
- Agent A: boot/firmware/platform, fBoot, x86_64/AArch64 bring-up.
- Agent B: Mach dependency audit, VM/pmap, task/thread/scheduler/IPC integration.
- Agent C: Linux compatibility and one selected real driver, keeping upstream files untouched.
- Agent D: BSD networking/VFS/POSIX/MAC/NKE adapters and their host tests.
Do not split work solely by file count; agree on interface contracts before parallel implementation.

## 9. Immediate recommended next work

1. Run `make -C kernel/xul source-audit && make -C kernel/xul test` on current main; fix the latest MAC regression or any other host-test failure.
2. Run `make -C kernel/xul arch-build` with the AArch64 cross toolchain; then build both Limine images and run the x86_64 QEMU smoke test.
3. Run `make -C fboot test`.
4. Fix the literal escaped-newline documentation defects and reconcile architecture/status text with actual source.
5. Decide the next milestone before broad coding: the highest-leverage kernel work is memory/pmap and real architecture interrupt/timer support, while the MAC work still needs persistent labels and signed boot-time policy provisioning.
6. Do not start a real upstream driver port until MMIO, DMA, IRQ, synchronization, memory and device-lifecycle contracts needed by that driver exist and have tests.

When in doubt, inspect the code and test it. Treat README/status claims as hypotheses to verify against implementation and CI, not as proof.
