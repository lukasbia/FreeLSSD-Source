#include <assert.h>
#include "xul/mac.h"

static xul_mac_decision_t allow_read(const xul_mac_request_t *r, void *ctx)
{
    (void)ctx;
    return (r->requested & XUL_MAC_READ) ? XUL_MAC_ALLOW : XUL_MAC_ABSTAIN;
}
static xul_mac_decision_t deny_write(const xul_mac_request_t *r, void *ctx)
{
    (void)ctx;
    return (r->requested & XUL_MAC_WRITE) ? XUL_MAC_DENY : XUL_MAC_ABSTAIN;
}
int main(void)
{
    const xul_mac_policy_t read_policy = {"read-only", allow_read, 0};
    const xul_mac_policy_t write_policy = {"deny-write", deny_write, 0};
    xul_mac_request_t request = {42, 7, XUL_MAC_READ, 1, 0};
    xul_mac_test_reset();
    assert(xul_mac_authorize(&request) == XUL_E_ACCESS);
    assert(xul_mac_register(&read_policy) == XUL_OK);
    assert(xul_mac_register(&read_policy) == XUL_E_DUPLICATE);
    assert(xul_mac_authorize(&request) == XUL_OK);
    request.subject = XUL_MAC_ID_ANY;
    assert(xul_mac_authorize(&request) == XUL_E_ACCESS);
    request.subject = XUL_MAC_ID_UNLABELED;
    assert(xul_mac_authorize(&request) == XUL_E_ACCESS);
    request.subject = 42;
    request.requested = XUL_MAC_EXECUTE;
    assert(xul_mac_authorize(&request) == XUL_E_ACCESS);
    assert(xul_mac_register(&write_policy) == XUL_OK);
    request.requested = XUL_MAC_WRITE;
    assert(xul_mac_authorize(&request) == XUL_E_ACCESS);
    request.subject = XUL_MAC_SUBJECT_KERNEL;
    assert(xul_mac_authorize(&request) == XUL_OK);
    assert(xul_mac_unregister(&write_policy) == XUL_OK);
    assert(xul_mac_unregister(&read_policy) == XUL_OK);
    assert(xul_mac_policy_count() == 0);
    return 0;
}
