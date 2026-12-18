/*
 * This file has been modified by L,Studio.
 * Copyright (c) 2026 L,Studio. All rights reserved.
 * XUL Mandatory Access Control interface.
 */
#ifndef XUL_MAC_H
#define XUL_MAC_H
#include <stddef.h>
#include <stdint.h>
#include "xul/status.h"

#define XUL_MAC_MAX_POLICIES 32u
#define XUL_MAC_MAX_RULES 128u
/* Rule selector only; never a valid subject identity. */
#define XUL_MAC_ID_ANY (UINT64_MAX - 1u)
/* Unresolved object label and invalid process-subject sentinel. */
#define XUL_MAC_ID_UNLABELED (UINT64_MAX - 2u)
/* Reserved for trusted kernel-internal authorization bypass. */
#define XUL_MAC_SUBJECT_KERNEL UINT64_MAX
#define XUL_MAC_SUBJECT_ROOT 0u

typedef uint64_t xul_mac_id_t;
typedef uint32_t xul_mac_rights_t;
#define XUL_MAC_READ       (1u << 0)
#define XUL_MAC_WRITE      (1u << 1)
#define XUL_MAC_EXECUTE    (1u << 2)
#define XUL_MAC_CREATE     (1u << 3)
#define XUL_MAC_DELETE     (1u << 4)
#define XUL_MAC_ADMIN      (1u << 5)
#define XUL_MAC_ALL_RIGHTS (XUL_MAC_READ | XUL_MAC_WRITE | XUL_MAC_EXECUTE | \
                            XUL_MAC_CREATE | XUL_MAC_DELETE | XUL_MAC_ADMIN)

typedef enum {
    XUL_MAC_ABSTAIN = 0,
    XUL_MAC_ALLOW = 1,
    XUL_MAC_DENY = 2
} xul_mac_decision_t;

typedef struct {
    xul_mac_id_t subject;
    xul_mac_id_t object;
    xul_mac_rights_t requested;
    uint32_t object_type;
    uint32_t flags;
} xul_mac_request_t;

/* Policy checks execute under the MAC registry spinlock: they must be
 * nonblocking and must not register or unregister policies recursively. */
typedef xul_mac_decision_t (*xul_mac_check_fn)(const xul_mac_request_t *,
                                                void *);

typedef struct {
    const char *name;
    xul_mac_check_fn check;
    void *context;
} xul_mac_policy_t;

typedef struct {
    xul_mac_id_t subject;
    xul_mac_id_t object;
    xul_mac_rights_t rights;
    xul_mac_decision_t decision;
} xul_mac_rule_t;

xul_status_t xul_mac_register(const xul_mac_policy_t *policy);
xul_status_t xul_mac_unregister(const xul_mac_policy_t *policy);
xul_status_t xul_mac_authorize(const xul_mac_request_t *request);
size_t xul_mac_policy_count(void);
xul_status_t xul_mac_rules_initialize(void);
void xul_mac_rules_shutdown(void);
xul_status_t xul_mac_rule_add(const xul_mac_rule_t *rule);
xul_status_t xul_mac_rule_remove(const xul_mac_rule_t *rule);
size_t xul_mac_rule_count(void);
#ifdef XUL_TESTING
void xul_mac_test_reset(void);
#endif
#endif
