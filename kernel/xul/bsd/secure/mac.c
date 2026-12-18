/*
 * This file has been modified by L,Studio.
 * Copyright (c) 2026 L,Studio. All rights reserved.
 *
 * XUL MAC policy dispatcher. Policies are conjunctive: any denial wins;
 * once at least one policy is loaded, at least one policy must explicitly
 * allow each request. This prevents an unconfigured policy from becoming
 * an implicit permission grant.
 */
#include "xul/mac.h"

static const xul_mac_policy_t *policies[XUL_MAC_MAX_POLICIES];
static size_t policy_count;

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
    for (i = 0; i < policy_count; ++i)
        if (policies[i] == policy || name_equal(policies[i]->name, policy->name))
            return XUL_E_DUPLICATE;
    if (policy_count == XUL_MAC_MAX_POLICIES) return XUL_E_CAPACITY;
    policies[policy_count++] = policy;
    return XUL_OK;
}

xul_status_t xul_mac_unregister(const xul_mac_policy_t *policy)
{
    size_t i;
    if (policy == 0) return XUL_E_INVALID;
    for (i = 0; i < policy_count; ++i) {
        if (policies[i] != policy) continue;
        for (; i + 1 < policy_count; ++i) policies[i] = policies[i + 1];
        policies[--policy_count] = 0;
        return XUL_OK;
    }
    return XUL_E_NOT_FOUND;
}

xul_status_t xul_mac_authorize(const xul_mac_request_t *request)
{
    size_t i;
    int allowed = 0;
    if (request == 0 || request->requested == 0 ||
        (request->requested & ~XUL_MAC_ALL_RIGHTS) != 0)
        return XUL_E_INVALID;
    if (request->subject == XUL_MAC_SUBJECT_KERNEL)
        return XUL_OK;
    for (i = 0; i < policy_count; ++i) {
        xul_mac_decision_t decision =
            policies[i]->check(request, policies[i]->context);
        if (decision == XUL_MAC_DENY) return XUL_E_ACCESS;
        if (decision == XUL_MAC_ALLOW) allowed = 1;
        else if (decision != XUL_MAC_ABSTAIN) return XUL_E_STATE;
    }
    return policy_count == 0 || allowed ? XUL_OK : XUL_E_ACCESS;
}

size_t xul_mac_policy_count(void) { return policy_count; }

#ifdef XUL_TESTING
void xul_mac_test_reset(void)
{
    size_t i;
    for (i = 0; i < policy_count; ++i) policies[i] = 0;
    policy_count = 0;
}
#endif
