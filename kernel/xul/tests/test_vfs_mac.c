#include <assert.h>
#include "xul/posix.h"

static const xul_vnode_ops_t vnode_ops;
static xul_status_t fs_mount(xul_mount_t *m, const char *s, void *o)
{ (void)m; (void)s; (void)o; return XUL_OK; }
static xul_status_t fs_unmount(xul_mount_t *m)
{ (void)m; return XUL_OK; }
static xul_status_t fs_open(xul_mount_t *m, const char *p, uint32_t f, xul_vnode_t *v)
{ (void)m; (void)p; (void)f; v->operations = &vnode_ops; v->security_label = 11; return XUL_OK; }
static xul_status_t fs_read(xul_vnode_t *v, uint64_t o, void *b, size_t n, size_t *done)
{ (void)v; (void)o; (void)b; *done = n; return XUL_OK; }
static xul_status_t fs_write(xul_vnode_t *v, uint64_t o, const void *b, size_t n, size_t *done)
{ (void)v; (void)o; (void)b; *done = n; return XUL_OK; }
static xul_status_t fs_close(xul_vnode_t *v) { (void)v; return XUL_OK; }
static const xul_vnode_ops_t vnode_ops = {fs_read, fs_write, fs_close};
static const xul_filesystem_t filesystem = {"testmac", fs_mount, fs_unmount, fs_open};
static xul_mac_decision_t read_only(const xul_mac_request_t *r, void *ctx)
{ (void)ctx; return (r->subject == 7 && r->object == 11 && (r->requested & XUL_MAC_READ)) ? XUL_MAC_ALLOW : XUL_MAC_DENY; }
static xul_mac_decision_t deny_all(const xul_mac_request_t *r, void *ctx)
{ (void)r; (void)ctx; return XUL_MAC_DENY; }

int main(void)
{
    const xul_mac_policy_t ro = {"read-only", read_only, 0};
    const xul_mac_policy_t deny = {"deny-all", deny_all, 0};
    xul_mount_t *mount;
    xul_file_t *file;
    xul_file_t *foreign_file;
    size_t done;
    char buffer[4];
    xul_posix_process_t process;
    int descriptor = -1;
    xul_mac_test_reset();
    xul_vfs_test_reset();
    xul_posix_process_init_as(&process, 7);
    assert(xul_vfs_register(&filesystem) == XUL_OK);
    assert(xul_vfs_mount("testmac", "mem0", 0, &mount) == XUL_OK);
    assert(xul_vfs_open_as(mount, "/data", XUL_VFS_OPEN_READ, 7, &file) == XUL_E_ACCESS);
    assert(xul_mac_register(&ro) == XUL_OK);
    assert(xul_vfs_open_as(mount, "/data", XUL_VFS_OPEN_WRITE, 7, &file) == XUL_E_ACCESS);
    assert(xul_vfs_open_as(mount, "/data", XUL_VFS_OPEN_EXECUTE, 7, &file) == XUL_E_ACCESS);
    xul_posix_process_init_as(&process, XUL_MAC_SUBJECT_KERNEL);
    assert(process.security_subject == XUL_MAC_ID_UNLABELED);
    assert(xul_posix_fd_open(&process, mount, "/data", XUL_VFS_OPEN_READ, &descriptor) == XUL_E_ACCESS);
    xul_posix_process_init_as(&process, 7);
    assert(xul_posix_fd_open(&process, mount, "/data", XUL_VFS_OPEN_WRITE, &descriptor) == XUL_E_ACCESS);
    assert(xul_vfs_open_as(mount, "/data", XUL_VFS_OPEN_READ, 7, &foreign_file) == XUL_OK);
    process.security_subject = 8;
    assert(xul_posix_fd_install(&process, foreign_file, &descriptor) == XUL_E_ACCESS);
    process.security_subject = 7;
    assert(xul_vfs_close(foreign_file) == XUL_OK);
    assert(xul_posix_fd_open(&process, mount, "/data", XUL_VFS_OPEN_READ, &descriptor) == XUL_OK);
    assert(descriptor == 0);
    file = process.files[descriptor];
    process.security_subject = 8;
    assert(xul_posix_fd_read(&process, descriptor, buffer, sizeof(buffer), &done) == XUL_E_ACCESS);
    process.security_subject = 7;
    file->vnode.security_label = 12;
    assert(xul_vfs_read(file, buffer, sizeof(buffer), &done) == XUL_E_ACCESS);
    file->vnode.security_label = 11;
    assert(xul_mac_register(&deny) == XUL_OK);
    assert(xul_vfs_read(file, buffer, sizeof(buffer), &done) == XUL_E_ACCESS);
    assert(xul_posix_fd_close(&process, descriptor) == XUL_OK);
    assert(xul_vfs_unmount(mount) == XUL_OK);
    assert(xul_vfs_unregister(&filesystem) == XUL_OK);
    return 0;
}
