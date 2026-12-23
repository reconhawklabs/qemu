/*
 * QTest testcase for virtio-gpu
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#include "qemu/osdep.h"
#include "libqtest-single.h"
#include "qemu/bswap.h"
#include "qemu/module.h"
#include "libqos/qgraph.h"
#include "libqos/virtio-gpu.h"
#include "standard-headers/linux/virtio_gpu.h"

#define QVIRTIO_GPU_TIMEOUT_US (30 * 1000 * 1000)
#define CURSOR_SIZE 64
#define CURSOR_BYTES (CURSOR_SIZE * CURSOR_SIZE * 4)

typedef struct {
    uint64_t req;
    uint64_t resp;
    uint32_t head;
} CtrlCmd;

/* Put a control command on the control queue without notifying the device. */
static CtrlCmd ctrl_queue(QTestState *qts, QVirtioGPU *gpu,
                          QGuestAllocator *alloc, const void *req, size_t len)
{
    struct virtio_gpu_ctrl_hdr resp = {};
    CtrlCmd cmd;

    cmd.req = guest_alloc(alloc, len);
    cmd.resp = guest_alloc(alloc, sizeof(resp));
    qtest_memwrite(qts, cmd.req, req, len);
    qtest_memwrite(qts, cmd.resp, &resp, sizeof(resp));
    cmd.head = qvirtqueue_add(qts, gpu->ctrl_vq, cmd.req, len, false, true);
    qvirtqueue_add(qts, gpu->ctrl_vq, cmd.resp, sizeof(resp), true, false);

    return cmd;
}

static uint32_t ctrl_resp_type(QTestState *qts, CtrlCmd *cmd)
{
    struct virtio_gpu_ctrl_hdr resp;

    qtest_memread(qts, cmd->resp, &resp, sizeof(resp));
    return le32_to_cpu(resp.type);
}

/* Run a control command the usual way: notify, then wait for the answer. */
static void ctrl_run(QTestState *qts, QVirtioGPU *gpu, QGuestAllocator *alloc,
                     const void *req, size_t len)
{
    CtrlCmd cmd = ctrl_queue(qts, gpu, alloc, req, len);

    qvirtqueue_kick(qts, gpu->vdev, gpu->ctrl_vq, cmd.head);
    qvirtio_wait_used_elem(qts, gpu->vdev, gpu->ctrl_vq, cmd.head, NULL,
                           QVIRTIO_GPU_TIMEOUT_US);
    g_assert_cmphex(ctrl_resp_type(qts, &cmd), ==,
                    VIRTIO_GPU_RESP_OK_NODATA);
    guest_free(alloc, cmd.req);
    guest_free(alloc, cmd.resp);
}

/*
 * A driver may put the upload of a new cursor image on the control queue and
 * the UPDATE_CURSOR for it on the cursor queue without waiting in between
 * (the Windows driver does).  The cursor update must then see the uploaded
 * image: every control command that is already queued is processed before a
 * cursor command.
 */
static void cursor_update_after_queued_upload(void *obj, void *data,
                                              QGuestAllocator *alloc)
{
    QVirtioGPU *gpu = obj;
    QTestState *qts = global_qtest;
    g_autofree uint8_t *image = g_malloc0(CURSOR_BYTES);
    uint64_t backing = guest_alloc(alloc, CURSOR_BYTES);
    uint64_t cursor_addr;
    uint32_t cursor_head, used_head;
    CtrlCmd upload;

    struct virtio_gpu_resource_create_2d create = {
        .hdr.type = cpu_to_le32(VIRTIO_GPU_CMD_RESOURCE_CREATE_2D),
        .resource_id = cpu_to_le32(1),
        .format = cpu_to_le32(VIRTIO_GPU_FORMAT_B8G8R8A8_UNORM),
        .width = cpu_to_le32(CURSOR_SIZE),
        .height = cpu_to_le32(CURSOR_SIZE),
    };
    struct {
        struct virtio_gpu_resource_attach_backing cmd;
        struct virtio_gpu_mem_entry entry;
    } QEMU_PACKED attach = {
        .cmd.hdr.type = cpu_to_le32(VIRTIO_GPU_CMD_RESOURCE_ATTACH_BACKING),
        .cmd.resource_id = cpu_to_le32(1),
        .cmd.nr_entries = cpu_to_le32(1),
        .entry.addr = cpu_to_le64(backing),
        .entry.length = cpu_to_le32(CURSOR_BYTES),
    };
    struct virtio_gpu_transfer_to_host_2d transfer = {
        .hdr.type = cpu_to_le32(VIRTIO_GPU_CMD_TRANSFER_TO_HOST_2D),
        .r.width = cpu_to_le32(CURSOR_SIZE),
        .r.height = cpu_to_le32(CURSOR_SIZE),
        .resource_id = cpu_to_le32(1),
    };
    struct virtio_gpu_update_cursor cursor = {
        .hdr.type = cpu_to_le32(VIRTIO_GPU_CMD_UPDATE_CURSOR),
        .resource_id = cpu_to_le32(1),
    };

    qtest_memwrite(qts, backing, image, CURSOR_BYTES);
    ctrl_run(qts, gpu, alloc, &create, sizeof(create));
    ctrl_run(qts, gpu, alloc, &attach, sizeof(attach));

    /* The upload is queued and made available, but the device is not told. */
    upload = ctrl_queue(qts, gpu, alloc, &transfer, sizeof(transfer));
    qvirtqueue_make_available(qts, gpu->vdev, gpu->ctrl_vq, upload.head);

    /* Only the cursor queue is notified. */
    cursor_addr = guest_alloc(alloc, sizeof(cursor));
    qtest_memwrite(qts, cursor_addr, &cursor, sizeof(cursor));
    cursor_head = qvirtqueue_add(qts, gpu->cursor_vq, cursor_addr,
                                 sizeof(cursor), false, false);
    qvirtqueue_kick(qts, gpu->vdev, gpu->cursor_vq, cursor_head);
    qvirtio_wait_used_elem(qts, gpu->vdev, gpu->cursor_vq, cursor_head, NULL,
                           QVIRTIO_GPU_TIMEOUT_US);

    /* By the time the cursor update is done, the upload has been done too. */
    g_assert_true(qvirtqueue_get_buf(qts, gpu->ctrl_vq, &used_head, NULL));
    g_assert_cmpuint(used_head, ==, upload.head);
    g_assert_cmphex(ctrl_resp_type(qts, &upload), ==,
                    VIRTIO_GPU_RESP_OK_NODATA);

    guest_free(alloc, upload.req);
    guest_free(alloc, upload.resp);
    guest_free(alloc, cursor_addr);
    guest_free(alloc, backing);
}

static void register_virtio_gpu_test(void)
{
    qos_add_test("cursor-update-after-queued-upload", "virtio-gpu",
                 cursor_update_after_queued_upload, NULL);
}

libqos_init(register_virtio_gpu_test);
