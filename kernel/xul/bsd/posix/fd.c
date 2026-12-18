/*
 * This file has been modified by L,Studio.
 *
 * Copyright (c) 2026 L,Studio. All rights reserved.
 */

#include "xul/posix.h"

static xul_status_t posix_mac_check(const xul_posix_process_t *process,
                                     const xul_file_t *file,
                                     xul_mac_rights_t rights)
{
    xul_mac_request_t request;
    request.subject = process->security_subject;
    request.object = file->vnode.security_label;
    request.requested = rights;
    request.object_type = 0;
    request.flags = 0;
    return xul_mac_authorize(&request);
}

void xul_posix_process_init_as(xul_posix_process_t *process,
                                  xul_mac_id_t subject_id)
{
    size_t i;
    if (process == 0) return;
    for (i = 0; i < XUL_POSIX_FD_MAX; ++i) process->files[i] = 0;
    /* Kernel authority is never a process credential. */
    if (subject_id == XUL_MAC_SUBJECT_KERNEL ||
        subject_id == XUL_MAC_ID_ANY ||
        subject_id == XUL_MAC_ID_UNLABELED)
        subject_id = XUL_MAC_ID_UNLABELED;
    process->security_subject = subject_id;
}

void xul_posix_process_init(xul_posix_process_t *process)
{
    xul_posix_process_init_as(process, XUL_MAC_SUBJECT_ROOT);
}

xul_status_t xul_posix_fd_open(xul_posix_process_t *process,
                                  xul_mount_t *mount, const char *path,
                                  uint32_t flags, int *descriptor)
{
    xul_file_t *file = 0;
    xul_status_t status;
    if (process == 0 || descriptor == 0) return XUL_E_INVALID;
    status = xul_vfs_open_as(mount, path, flags, process->security_subject,
                             &file);
    if (status != XUL_OK) return status;
    status = xul_posix_fd_install(process, file, descriptor);
    if (status != XUL_OK) (void)xul_vfs_close(file);
    return status;
}

xul_status_t xul_posix_fd_install(xul_posix_process_t *process,
                                     xul_file_t *file, int *descriptor)
{
    size_t i;
    if (process == 0 || file == 0 || !file->active || descriptor == 0)
        return XUL_E_INVALID;
    if (file->mac_subject != process->security_subject) return XUL_E_ACCESS;
    for (i = 0; i < XUL_POSIX_FD_MAX; ++i)
        if (process->files[i] == file) return XUL_E_DUPLICATE;
    for (i = 0; i < XUL_POSIX_FD_MAX; ++i) {
        if (process->files[i] != 0) continue;
        process->files[i] = file;
        *descriptor = (int)i;
        return XUL_OK;
    }
    return XUL_E_CAPACITY;
}

xul_status_t xul_posix_fd_close(xul_posix_process_t *process, int descriptor)
{
    xul_status_t status;
    if (process == 0 || descriptor < 0 || descriptor >= (int)XUL_POSIX_FD_MAX)
        return XUL_E_INVALID;
    if (process->files[descriptor] == 0) return XUL_E_NOT_FOUND;
    status = xul_vfs_close(process->files[descriptor]);
    if (status == XUL_OK) process->files[descriptor] = 0;
    return status;
}

xul_status_t xul_posix_fd_read(xul_posix_process_t *process, int descriptor,
                                  void *buffer, size_t length, size_t *transferred)
{
    if (process == 0 || descriptor < 0 || descriptor >= (int)XUL_POSIX_FD_MAX)
        return XUL_E_INVALID;
    if (process->files[descriptor] == 0) return XUL_E_NOT_FOUND;
    if (transferred == 0) return XUL_E_INVALID;
    *transferred = 0;
    {
        xul_status_t status = posix_mac_check(process, process->files[descriptor], XUL_MAC_READ);
        if (status != XUL_OK) return status;
    }
    return xul_vfs_read(process->files[descriptor], buffer, length, transferred);
}

xul_status_t xul_posix_fd_write(xul_posix_process_t *process, int descriptor,
                                   const void *buffer, size_t length,
                                   size_t *transferred)
{
    if (process == 0 || descriptor < 0 || descriptor >= (int)XUL_POSIX_FD_MAX)
        return XUL_E_INVALID;
    if (process->files[descriptor] == 0) return XUL_E_NOT_FOUND;
    if (transferred == 0) return XUL_E_INVALID;
    *transferred = 0;
    {
        xul_status_t status = posix_mac_check(process, process->files[descriptor], XUL_MAC_WRITE);
        if (status != XUL_OK) return status;
    }
    return xul_vfs_write(process->files[descriptor], buffer, length, transferred);
}

xul_status_t xul_posix_process_destroy(xul_posix_process_t *process)
{
    size_t i;
    xul_status_t first_error = XUL_OK;
    if (process == 0) return XUL_E_INVALID;
    for (i = 0; i < XUL_POSIX_FD_MAX; ++i) {
        if (process->files[i] == 0) continue;
        {
            xul_status_t status = xul_vfs_close(process->files[i]);
            if (status == XUL_OK) process->files[i] = 0;
            else if (first_error == XUL_OK) first_error = status;
        }
    }
    return first_error;
}
