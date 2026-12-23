/*
 * libqos driver framework: virtio-gpu
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#ifndef TESTS_LIBQOS_VIRTIO_GPU_H
#define TESTS_LIBQOS_VIRTIO_GPU_H

#include "qgraph.h"
#include "virtio.h"
#include "virtio-pci.h"

typedef struct QVirtioGPU QVirtioGPU;
typedef struct QVirtioGPUPCI QVirtioGPUPCI;

struct QVirtioGPU {
    QVirtioDevice *vdev;
    QVirtQueue *ctrl_vq;
    QVirtQueue *cursor_vq;
};

struct QVirtioGPUPCI {
    QVirtioPCIDevice pci_vdev;
    QVirtioGPU gpu;
};

#endif
