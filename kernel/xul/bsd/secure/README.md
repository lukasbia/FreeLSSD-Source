<!--
This file has been modified by L,Studio.
Copyright (c) 2026 L,Studio. All rights reserved.
-->

# XUL Mandatory Access Control

The MAC subsystem is an XUL-owned security boundary for BSD-facing kernel services.

## Enforcement model

- The kernel registers the built-in label-rule policy during the core boot phase.
- The built-in label policy denies every non-kernel request unless matching rules explicitly grant every requested right.
- Unlabeled vnode objects are always denied, including when wildcard rules exist.
- Any matching deny rule overrides all grants; additional policies can further restrict access.
- Subject identifiers come from kernel process credentials. Object identifiers are resolved from the filesystem vnode security label. Never accept either identifier directly from userspace.
- `XUL_MAC_ID_ANY` is a rule wildcard, not a subject identity. `XUL_MAC_ID_UNLABELED` marks unresolved vnode labels and can never be granted. Rule insertion rejects reserved kernel and unlabeled IDs as concrete rule labels; use the wildcard only where a wildcard match is intended.
- The reserved kernel subject is only for trusted kernel-internal operations; POSIX process initialization rejects it and the wildcard/unlabeled sentinels as credentials. The dispatcher rejects those invalid subject IDs even when a permissive policy is registered.
- Policy callbacks run under the MAC registry spinlock. They must be nonblocking and must not re-enter the registry. Rule-policy initialization, shutdown and rule mutation use a separate atomic lifecycle state and lock.

## Current enforcement points

`xul_vfs_open_as()` asks the filesystem to resolve the vnode, reads its kernel-owned `security_label`, checks the requested open rights, and records the subject identity on the open file. The vnode retains its object label, which is rechecked on every operation. VFS reads and writes recheck the stored labels. POSIX descriptor opens use the process security subject, descriptor installation rejects a subject mismatch, and descriptor reads/writes recheck the process's current subject so a credential drop cannot retain the old subject's permissions.

`xul_vfs_open()` is a trusted kernel-internal API. User-facing code must use `xul_posix_fd_open()` or `xul_vfs_open_as()`.

## Kernel policy API

Kernel code initializes the rule policy with `xul_mac_rules_initialize()`; the kernel core subsystem does this automatically. It installs rules with `xul_mac_rule_add()` and removes them with `xul_mac_rule_remove()`. Rules can match exact subject/object IDs or use `XUL_MAC_ID_ANY`. Rights include read, write, execute, create, delete and administration. VFS open requests can independently request read, write and execute authorization.

Example kernel rule:

```c
const xul_mac_rule_t rule = {
    .subject = service_subject,
    .object = configuration_object,
    .rights = XUL_MAC_READ,
    .decision = XUL_MAC_ALLOW
};
xul_mac_rule_add(&rule);
```

Rule administration must remain kernel-only until a separately authenticated and audited security-management interface exists.

## Remaining work

The current implementation is an initial MAC foundation, not a complete security certification. Persistent object labels, signed policy loading, boot-time policy provisioning, process credential lifecycle integration, syscall-wide mediation, device and network hooks, audit records, and policy-management authorization still require implementation and testing. Until boot policy grants are provisioned, non-kernel file access is intentionally denied.