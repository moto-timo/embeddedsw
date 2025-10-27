/*
 * Copyright (c) 2014, Mentor Graphics Corporation
 * All rights reserved.
 * Copyright (c) 2025 Texas Instruments Incorporated - http://www.ti.com/
 * Copyright (c) 2025 BeagleBoard.org Foundation
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

/*
 * This file populates resource table for baremetal R5F remote
 * for use by the Linux host on TI AM67A (BeagleY-AI)
 *
 * Resource table provides information to Linux remoteproc about:
 * - VirtIO devices (RPMsg)
 * - Vrings for bi-directional communication
 * - Trace buffer for logging
 */

#include <openamp/open_amp.h>
#include "rsc_table.h"

/* Place resource table in special ELF section */
#define __section_t(S)          __attribute__((__section__(#S)))
#define __resource              __section_t(.resource_table)

/* RPMsg device features - name service support */
#define RPMSG_VDEV_DFEATURES        (1 << VIRTIO_RPMSG_F_NS)

/* VirtIO rpmsg device id */
#define VIRTIO_ID_RPMSG_             7

/* Vring configuration
 * NUM_VRINGS: 2 vrings (TX and RX)
 * VRING_ALIGN: 4KB alignment required
 * VRING_SIZE: 256 descriptors per ring
 */
#define NUM_VRINGS                  0x02
#define VRING_ALIGN                 0x1000
#ifndef RING_TX
#define RING_TX                     FW_RSC_U32_ADDR_ANY
#endif /* !RING_TX */
#ifndef RING_RX
#define RING_RX                     FW_RSC_U32_ADDR_ANY
#endif /* RING_RX */
#define VRING_SIZE                  256

#define NUM_TABLE_ENTRIES           2

/* Trace buffer for logging - accessible via Linux debugfs
 * Path: /sys/kernel/debug/remoteproc/remoteprocX/trace0
 */
#if !defined(RSC_TRACE_SZ)
#define RSC_TRACE_SZ (4*1024)
#endif /* RSC_TRACE_SZ */
static char rsc_trace_buf[RSC_TRACE_SZ];

/**
 * resources - Remote processor resource table
 *
 * This structure is placed in the .resource_table section and is
 * parsed by the Linux remoteproc driver during firmware loading.
 *
 * The resource table defines:
 * 1. RPMsg virtio device with 2 vrings for communication
 * 2. Trace buffer for debug logging
 *
 * Linux will allocate vring buffers in the carveout memory region
 * defined in the device tree for this R5F core.
 */
struct remote_resource_table __resource resources = {
	.version = 1,
	.num = NUM_TABLE_ENTRIES,
	.reserved = {0, 0},
	.offset[0] = offsetof(struct remote_resource_table, rpmsg_vdev),
	.offset[1] = offsetof(struct remote_resource_table, rsc_trace),

	/* Virtio device entry for RPMsg */
	.rpmsg_vdev = {
		.type =		RSC_VDEV,
		.id =		VIRTIO_ID_RPMSG_,
		.notifyid =	31,  /* Notification ID for virtqueue kicks */
		.dfeatures =	RPMSG_VDEV_DFEATURES,
		.gfeatures =	0,
		.config_len =	0,
		.status =	0,
		.num_of_vrings = NUM_VRINGS,
		.reserved =	{0, 0},
	},

	/* Vring rsc entry - part of vdev rsc entry
	 * RING_TX: Linux -> R5F (from Linux perspective)
	 * RING_RX: R5F -> Linux (from Linux perspective)
	 */
	.rpmsg_vring0 = {RING_TX, VRING_ALIGN, VRING_SIZE, 1, 0},
	.rpmsg_vring1 = {RING_RX, VRING_ALIGN, VRING_SIZE, 2, 0},

	/* Trace buffer for logs, accessible via debugfs
	 * Can be read on Linux:
	 * cat /sys/kernel/debug/remoteproc/remoteprocX/trace0
	 */
	.rsc_trace = {
		.type =		RSC_TRACE,
		.da =		(uint32_t)rsc_trace_buf,
		.len =		sizeof(rsc_trace_buf),
		.reserved =	0,
		.name =		"r5f_trace",  /* Updated name for R5F */
	},
};

/**
 * get_rsc_trace_info - Get trace buffer information
 * @len: Pointer to store trace buffer length
 *
 * Returns pointer to trace buffer
 */
char *get_rsc_trace_info(uint32_t *len)
{
	*len = sizeof(rsc_trace_buf);
	return rsc_trace_buf;
}

/**
 * get_resource_table - Get resource table pointer
 * @rsc_id: Resource table ID (unused)
 * @len: Pointer to store table length
 *
 * Returns pointer to resource table structure
 */
void *get_resource_table (uint32_t rsc_id, uint32_t *len)
{
	(void) rsc_id;
	*len = sizeof(resources);
	return &resources;
}
