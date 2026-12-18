#include <assert.h>
#include "xul/mac.h"

static xul_mac_decision_t allow_all(const xul_mac_request_t *r, void *ctx)
{ (void)r; (void)ctx; return XUL_MAC_ALLOW; }

int main(void)
{
    const xul_mac_rule_t read_rule = {100, 200, XUL_MAC_READ, XUL_MAC_ALLOW};
    const xul_mac_rule_t deny_rule = {XUL_MAC_ID_ANY, 200, XUL_MAC_WRITE, XUL_MAC_DENY};
    const xul_mac_rule_t invalid_subject = {XUL_MAC_SUBJECT_KERNEL, 200, XUL_MAC_READ, XUL_MAC_ALLOW};
    const xul_mac_rule_t invalid_object = {100, XUL_MAC_ID_UNLABELED, XUL_MAC_READ, XUL_MAC_ALLOW};
    const xul_mac_policy_t permissive = {"permissive-test", allow_all, 0};
    xul_mac_request_t request = {100, 200, XUL_MAC_READ, 0, 0};
    assert(xul_mac_rules_initialize() == XUL_OK);
    assert(xul_mac_rules_initialize() == XUL_E_STATE);
    assert(xul_mac_register(&permissive) == XUL_OK);
    assert(xul_mac_rule_add(&invalid_subject) == XUL_E_INVALID);
    assert(xul_mac_rule_add(&invalid_object) == XUL_E_INVALID);
    request.object = XUL_MAC_ID_UNLABELED;
    assert(xul_mac_authorize(&request) == XUL_E_ACCESS);
    request.object = 200;
    assert(xul_mac_authorize(&request) == XUL_E_ACCESS);
    assert(xul_mac_rule_add(&read_rule) == XUL_OK);
    assert(xul_mac_rule_add(&read_rule) == XUL_E_DUPLICATE);
    assert(xul_mac_authorize(&request) == XUL_OK);
    request.requested = XUL_MAC_READ | XUL_MAC_WRITE;
    assert(xul_mac_authorize(&request) == XUL_E_ACCESS);
    assert(xul_mac_rule_add(&deny_rule) == XUL_OK);
    request.requested = XUL_MAC_WRITE;
    assert(xul_mac_authorize(&request) == XUL_E_ACCESS);
    assert(xul_mac_rule_count() == 2);
    assert(xul_mac_rule_remove(&deny_rule) == XUL_OK);
    assert(xul_mac_rule_remove(&read_rule) == XUL_OK);
    assert(xul_mac_rule_count() == 0);
    assert(xul_mac_unregister(&permissive) == XUL_OK);
    xul_mac_rules_shutdown();
    assert(xul_mac_policy_count() == 0);
    assert(xul_mac_rule_add(&read_rule) == XUL_E_STATE);
    assert(xul_mac_rule_remove(&read_rule) == XUL_E_STATE);
    assert(xul_mac_rules_initialize() == XUL_OK);
    assert(xul_mac_rule_count() == 0);
    xul_mac_rules_shutdown();
    assert(xul_mac_authorize(&request) == XUL_E_ACCESS);
    return 0;
}
