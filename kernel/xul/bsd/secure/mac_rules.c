/*
 * This file has been modified by L,Studio.
 * Copyright (c) 2026 L,Studio. All rights reserved.
 *
 * Kernel-managed label rule policy. Rules are static kernel data; this API
 * must never be exposed directly to unprivileged callers.
 */
#include <stdatomic.h>
#include "xul/mac.h"

static xul_mac_rule_t rules[XUL_MAC_MAX_RULES];
static size_t rule_count;
/* 0=stopped, 1=initializing, 2=running, 3=stopping. */
static atomic_uint lifecycle = ATOMIC_VAR_INIT(0);
static atomic_flag rules_lock = ATOMIC_FLAG_INIT;

static void lock_rules(void)
{
    while (atomic_flag_test_and_set_explicit(&rules_lock, memory_order_acquire)) { }
}
static void unlock_rules(void)
{
    atomic_flag_clear_explicit(&rules_lock, memory_order_release);
}
static int matches(xul_mac_id_t rule_id, xul_mac_id_t request_id)
{
    return rule_id == XUL_MAC_ID_ANY || rule_id == request_id;
}
static xul_mac_decision_t check_rules(const xul_mac_request_t *request, void *context)
{
    size_t i;
    xul_mac_rights_t allowed = 0;
    (void)context;
    if (request->object == XUL_MAC_ID_UNLABELED) return XUL_MAC_DENY;
    lock_rules();
    for (i = 0; i < rule_count; ++i) {
        const xul_mac_rule_t *rule = &rules[i];
        if (!matches(rule->subject, request->subject) ||
            !matches(rule->object, request->object) ||
            (rule->rights & request->requested) == 0)
            continue;
        if (rule->decision == XUL_MAC_DENY) {
            unlock_rules();
            return XUL_MAC_DENY;
        }
        allowed |= rule->rights;
    }
    unlock_rules();
    return (allowed & request->requested) == request->requested ?
        XUL_MAC_ALLOW : XUL_MAC_DENY;
}
static const xul_mac_policy_t label_policy = {
    "xul-label-rules", check_rules, 0
};

xul_status_t xul_mac_rules_initialize(void)
{
    unsigned int expected = 0;
    xul_status_t status;
    if (!atomic_compare_exchange_strong_explicit(&lifecycle, &expected, 1,
            memory_order_acq_rel, memory_order_acquire))
        return XUL_E_STATE;
    status = xul_mac_register(&label_policy);
    atomic_store_explicit(&lifecycle, status == XUL_OK ? 2u : 0u,
                          memory_order_release);
    return status;
}

void xul_mac_rules_shutdown(void)
{
    unsigned int expected = 2;
    if (!atomic_compare_exchange_strong_explicit(&lifecycle, &expected, 3,
            memory_order_acq_rel, memory_order_acquire))
        return;
    /* Unregister waits for any in-flight policy callback before rules clear. */
    (void)xul_mac_unregister(&label_policy);
    lock_rules();
    while (rule_count != 0) rules[--rule_count] = (xul_mac_rule_t){0};
    atomic_store_explicit(&lifecycle, 0, memory_order_release);
    unlock_rules();
}

xul_status_t xul_mac_rule_add(const xul_mac_rule_t *rule)
{
    size_t i;
    if (rule == 0 || rule->rights == 0 ||
        (rule->rights & ~XUL_MAC_ALL_RIGHTS) != 0 ||
        (rule->decision != XUL_MAC_ALLOW && rule->decision != XUL_MAC_DENY) ||
        rule->subject == XUL_MAC_SUBJECT_KERNEL ||
        rule->subject == XUL_MAC_ID_UNLABELED ||
        rule->object == XUL_MAC_SUBJECT_KERNEL ||
        rule->object == XUL_MAC_ID_UNLABELED)
        return XUL_E_INVALID;
    lock_rules();
    if (atomic_load_explicit(&lifecycle, memory_order_acquire) != 2) {
        unlock_rules();
        return XUL_E_STATE;
    }
    for (i = 0; i < rule_count; ++i) {
        if (rules[i].subject == rule->subject &&
            rules[i].object == rule->object &&
            rules[i].rights == rule->rights &&
            rules[i].decision == rule->decision) {
            unlock_rules();
            return XUL_E_DUPLICATE;
        }
    }
    if (rule_count == XUL_MAC_MAX_RULES) {
        unlock_rules();
        return XUL_E_CAPACITY;
    }
    rules[rule_count++] = *rule;
    unlock_rules();
    return XUL_OK;
}

xul_status_t xul_mac_rule_remove(const xul_mac_rule_t *rule)
{
    size_t i;
    if (rule == 0) return XUL_E_INVALID;
    lock_rules();
    if (atomic_load_explicit(&lifecycle, memory_order_acquire) != 2) {
        unlock_rules();
        return XUL_E_STATE;
    }
    for (i = 0; i < rule_count; ++i) {
        if (rules[i].subject != rule->subject ||
            rules[i].object != rule->object ||
            rules[i].rights != rule->rights ||
            rules[i].decision != rule->decision)
            continue;
        for (; i + 1 < rule_count; ++i) rules[i] = rules[i + 1];
        rules[--rule_count] = (xul_mac_rule_t){0};
        unlock_rules();
        return XUL_OK;
    }
    unlock_rules();
    return XUL_E_NOT_FOUND;
}

size_t xul_mac_rule_count(void)
{
    size_t count;
    lock_rules();
    count = rule_count;
    unlock_rules();
    return count;
}
