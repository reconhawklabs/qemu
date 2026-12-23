/*
 * libqos driver framework: virtio-gpu
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#include "qemu/osdep.h"
#include "../libqtest.h"
#include "qemu/module.h"
#include "qgraph.h"
#include "virtio-gpu.h"
#include "standard-headers/linux/virtio_ring.h"

static QGuestAllocator *alloc;

static void *qvirtio_gpu_pci_get_driver(void *object, const char *interface)
{
    QVirtioGPUPCI *v_gpu = object;

    if (!g_strcmp0(interface, "pci-device")) {
        return v_gpu->pci_vdev.pdev;
    }
    if (!g_strcmp0(interface, "virtio-gpu")) {
        return &v_gpu->gpu;
    }
    if (!g_strcmp0(interface, "virtio")) {
        return v_gpu->gpu.vdev;
    }

    fprintf(stderr, "%s not present in virtio-gpu-pci\n", interface);
    g_assert_not_reached();
}

static void qvirtio_gpu_pci_destructor(QOSGraphObject *obj)
{
    QVirtioGPUPCI *gpu_pci = (QVirtioGPUPCI *) obj;
    QVirtioGPU *gpu = &gpu_pci->gpu;

    qvirtqueue_cleanup(gpu->vdev->bus, gpu->ctrl_vq, alloc);
    qvirtqueue_cleanup(gpu->vdev->bus, gpu->cursor_vq, alloc);
    qvirtio_pci_destructor(&gpu_pci->pci_vdev.obj);
}

static void qvirtio_gpu_pci_start_hw(QOSGraphObject *obj)
{
    QVirtioGPUPCI *gpu_pci = (QVirtioGPUPCI *) obj;
    QVirtioGPU *gpu = &gpu_pci->gpu;
    uint64_t features;

    qvirtio_pci_start_hw(&gpu_pci->pci_vdev.obj);

    features = qvirtio_get_features(gpu->vdev);
    features &= ~(QVIRTIO_F_BAD_FEATURE |
                  (1ull << VIRTIO_RING_F_INDIRECT_DESC) |
                  (1ull << VIRTIO_RING_F_EVENT_IDX));
    qvirtio_set_features(gpu->vdev, features);

    gpu->ctrl_vq = qvirtqueue_setup(gpu->vdev, alloc, 0);
    gpu->cursor_vq = qvirtqueue_setup(gpu->vdev, alloc, 1);
    qvirtio_set_driver_ok(gpu->vdev);
}

static void *virtio_gpu_pci_create(void *pci_bus, QGuestAllocator *t_alloc,
                                   void *addr)
{
    QVirtioGPUPCI *gpu_pci = g_new0(QVirtioGPUPCI, 1);
    QOSGraphObject *obj = &gpu_pci->pci_vdev.obj;

    virtio_pci_init(&gpu_pci->pci_vdev, pci_bus, addr);
    gpu_pci->gpu.vdev = &gpu_pci->pci_vdev.vdev;
    alloc = t_alloc;

    obj->get_driver = qvirtio_gpu_pci_get_driver;
    obj->start_hw = qvirtio_gpu_pci_start_hw;
    obj->destructor = qvirtio_gpu_pci_destructor;

    return obj;
}

static void virtio_gpu_register_nodes(void)
{
    QPCIAddress addr = {
        .devfn = QPCI_DEVFN(4, 0),
    };

    QOSGraphEdgeOptions opts = {
        .extra_device_opts = "addr=04.0",
    };

    add_qpci_address(&opts, &addr);
    qos_node_create_driver("virtio-gpu-pci", virtio_gpu_pci_create);
    qos_node_consumes("virtio-gpu-pci", "pci-bus", &opts);
    qos_node_produces("virtio-gpu-pci", "pci-device");
    qos_node_produces("virtio-gpu-pci", "virtio");
    qos_node_produces("virtio-gpu-pci", "virtio-gpu");
}

libqos_init(virtio_gpu_register_nodes);
