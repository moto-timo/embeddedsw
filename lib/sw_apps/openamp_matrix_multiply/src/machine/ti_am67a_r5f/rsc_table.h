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
 */

#ifndef RSC_TABLE_H_
#define RSC_TABLE_H_

#include <stddef.h>
#include <openamp/open_amp.h>

#if defined __cplusplus
extern "C" {
#endif

#define NO_RESOURCE_ENTRIES         8

/**
 * struct remote_resource_table - Resource table for remote processor
 * @version: Resource table version
 * @num: Number of resource entries
 * @reserved: Reserved for alignment
 * @offset: Array of offsets to resource entries
 * @rpmsg_vdev: RPMsg virtio device entry
 * @rpmsg_vring0: TX vring descriptor
 * @rpmsg_vring1: RX vring descriptor
 * @rsc_trace: Trace buffer resource entry
 *
 * This structure is placed in a special ELF section (.resource_table)
 * and is used by the Linux remoteproc framework to configure the
 * remote processor communication.
 */
struct remote_resource_table {
	uint32_t version;
	uint32_t num;
	uint32_t reserved[2];
	uint32_t offset[NO_RESOURCE_ENTRIES];
	/* rpmsg vdev entry */
	struct fw_rsc_vdev rpmsg_vdev;
	struct fw_rsc_vdev_vring rpmsg_vring0;
	struct fw_rsc_vdev_vring rpmsg_vring1;
	struct fw_rsc_trace rsc_trace;
}__attribute__((packed, aligned(0x100)));

/**
 * get_resource_table - Get pointer to resource table
 * @rsc_id: Resource table ID (unused, for compatibility)
 * @len: Pointer to store length of resource table
 *
 * Returns pointer to the resource table structure
 */
void *get_resource_table (uint32_t rsc_id, uint32_t *len);

#if defined __cplusplus
}
#endif

#endif /* RSC_TABLE_H_ */
