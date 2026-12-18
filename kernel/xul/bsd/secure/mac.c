/*
 * This file has been modified by L,Studio.
 * Copyright (c) 2026 L,Studio. All rights reserved.
 *
 * XUL MAC policy dispatcher. Any denial wins and at least one policy must
 * explicitly allow a request. The built-in label policy also denies every
 * unmatched request, so optional policies can only further restrict access.
 */
#include <stdatomic.h>
#include "xul/mac.h"

static const xul_mac_policy_t *policies[XUL_MAC_MAX_POLICIES];
static size_t policy_count;
static atomic_flag policy_lock = ATOMIC_FLAG_INIT;

static void lock_policies(void)
{
    while (atomic_flag_test_and_set_explicit(&policy_lock, memory_order_acquire)) { }
}

static void unlock_policies(void)
{
    atomic_flag_clear_explicit(&policy_lock, memory_order_release);
}

static int name_equal(const char *a, const char *b)
{
    size_t i = 0;
    if (a == 0 || b == 0) return 0;
    while (a[i] && b[i]) {
        if (a[i] != b[i]) return 0;
        ++i;
    }
    return a[i] == b[i];
}

xul_status_t xul_mac_register(const xul_mac_policy_t *policy)
{
    size_t i;
    if (policy == 0 || policy->name == 0 || policy->name[0] == '\0' ||
        policy->check == 0) return XUL_E_INVALID;
    lock_policies();
    for (i = 0; i < policy_count; ++i) {
        if (policies[i] == policy || name_equal(policies[i]->name, policy->name)) {
            unlock_policies();
            return XUL_E_DUPLICATE;
        }
    }
    if (policy_count == XUL_MAC_MAX_POLICIES) {
        unlock_policies();
        return XUL_E_CAPACITY;
    }
    policies[policy_count++] = policy;
    unlock_policies();
    return XUL_OK;
}

xul_status_t xul_mac_unregister(const xul_mac_policy_t *policy)
{
    size_t i;
    if (policy == 0) return XUL_E_INVALID;
    lock_policies();
    for (i = 0; i < policy_count; ++i) {
        if (policies[i] != policy) continue;
        for (; i + 1 < policy_count; ++i) policies[i] = policies[i + 1];
        policies[--policy_count] = 0;
        unlock_policies();
        return XUL_OK;
    }
    unlock_policies();
    return XUL_E_NOT_FOUND;
}

xul_status_t xul_mac_authorize(const xul_mac_request_t *request)
{
    size_t i;
    int allowed = 0;
    if (request == 0 || request->requested == 0 ||
        (request->requested & ~XUL_MAC_ALL_RIGHTS) != 0)
        return XUL_E_INVALID;
    /* Wildcard and unlabeled IDs are not valid process identities. */
    if (request->subject == XUL_MAC_ID_ANY ||
        request->subject == XUL_MAC_ID_UNLABELED)
        return XUL_E_ACCESS;
    if (request->subject == XUL_MAC_SUBJECT_KERNEL)
        return XUL_OK;
    lock_policies();
    for (i = 0; i < policy_count; ++i) {
        xul_mac_decision_t decision =
            policies[i]->check(request, policies[i]->context);
        if (decision == XUL_MAC_DENY) {
            unlock_policies();
            return XUL_E_ACCESS;
        }
        if (decision == XUL_MAC_ALLOW) allowed = 1;
        else if (decision != XUL_MAC_ABSTAIN) {
            unlock_policies();
            return XUL_E_STATE;
        }
    }
    unlock_policies();
    return allowed ? XUL_OK : XUL_E_ACCESS;
}

size_t xul_mac_policy_count(void)
{
    size_t count;
    lock_policies();
    count = policy_count;
    unlock_policies();
    return count;
}

#ifdef XUL_TESTING
void xul_mac_test_reset(void)
{
    size_t i;
    lock_policies();
    for (i = 0; i < policy_count; ++i) policies[i] = 0;
    policy_count = 0;
    unlock_policies();
}
#endif
