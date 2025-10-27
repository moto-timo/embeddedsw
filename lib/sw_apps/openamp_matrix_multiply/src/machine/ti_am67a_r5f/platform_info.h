/*
 * Copyright (c) 2014, Mentor Graphics Corporation
 * All rights reserved.
 * Copyright (c) 2025 Texas Instruments Incorporated - http://www.ti.com/
 * Copyright (c) 2025 BeagleBoard.org Foundation
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#ifndef PLATFORM_INFO_H_
#define PLATFORM_INFO_H_

#include <openamp/remoteproc.h>
#include <openamp/virtio.h>
#include <openamp/rpmsg.h>
#include <metal/log.h>

#if defined __cplusplus
extern "C" {
#endif

/*
 * TI AM67A (J722S) Cortex-R5F Configuration
 * BeagleY-AI Board Support
 *
 * The AM67A has two R5F cores in the MCU domain:
 * - MCU_R5FSS0_CORE0 (CPU_ID 0)
 * - MCU_R5FSS0_CORE1 (CPU_ID 1)
 *
 * These can operate in:
 * - Split mode: Two independent cores
 * - Lockstep mode: Redundant execution on both cores
 */

/* Mailbox configuration for AM67A
 * The AM67A uses mailbox clusters for inter-processor communication
 * instead of IPI used in Xilinx platforms.
 */
#ifndef MAILBOX_IRQ_VECT_ID
/* MCU R5F mailbox interrupt - typically routed to GIC */
#define MAILBOX_IRQ_VECT_ID     70  /* Adjust based on actual GIC mapping */
#endif /* MAILBOX_IRQ_VECT_ID */

#ifndef MAILBOX_BASE_ADDR
/* MCU Mailbox cluster base address for R5F */
#define MAILBOX_BASE_ADDR       0x29000000  /* MCU_MBOX0 base */
#endif /* MAILBOX_BASE_ADDR */

#ifndef MAILBOX_USER_ID
/* Mailbox user ID for this R5F core */
#define MAILBOX_USER_ID         0
#endif /* MAILBOX_USER_ID */

/* Shared memory configuration
 * These addresses MUST match the Linux device tree configuration
 * for the corresponding R5F remoteproc node.
 *
 * Typical Linux DT configuration uses carveout memory in DDR.
 * Example from J722S device tree:
 *   mcu_r5fss0_core0_memory_region: r5f-dma-memory@9c800000 {
 *       compatible = "shared-dma-pool";
 *       reg = <0x00 0x9c800000 0x00 0x01800000>;
 *   };
 */

#if XPAR_CPU_ID == 0
/* MCU R5FSS0 CORE0 shared memory */
#ifndef SHARED_MEM_PA
#define SHARED_MEM_PA  0x9C800000UL  /* 24MB carveout for core0 */
#endif /* !SHARED_MEM_PA */

#else
/* MCU R5FSS0 CORE1 shared memory */
#ifndef SHARED_MEM_PA
#define SHARED_MEM_PA  0x9E000000UL  /* 24MB carveout for core1 */
#endif /* !SHARED_MEM_PA */

#endif /* XPAR_CPU_ID */

#define KICK_DEV_NAME         "mailbox_dev"
#define KICK_BUS_NAME         "generic"

#ifndef SHARED_MEM_SIZE
#define SHARED_MEM_SIZE 0x01800000UL  /* 24MB total per core */
#endif /* !SHARED_MEM_SIZE */

#ifndef SHARED_BUF_OFFSET
#define SHARED_BUF_OFFSET 0x8000UL    /* 32KB offset for RPMsg buffers */
#endif /* !SHARED_BUF_OFFSET */

#ifdef RPMSG_NO_MAILBOX
/* Poll-based communication fallback (for debugging) */
#undef MAILBOX_BASE_ADDR
#define MAILBOX_BASE_ADDR 0x9FF00000
#define POLL_STOP 0x1U
#endif /* RPMSG_NO_MAILBOX */

/**
 * struct remoteproc_priv - Private data for remoteproc
 * @kick_dev_name: Name of the mailbox device
 * @kick_dev_bus_name: Bus name for the mailbox device
 * @kick_dev: Pointer to metal device for mailbox
 * @kick_io: I/O region for mailbox access
 * @mailbox_user_id: Mailbox user ID for this processor
 * @mailbox_nokick: Atomic flag for mailbox notification control
 */
struct remoteproc_priv {
	const char *kick_dev_name;
	const char *kick_dev_bus_name;
	struct metal_device *kick_dev;
	struct metal_io_region *kick_io;
#ifndef RPMSG_NO_MAILBOX
	uint32_t mailbox_user_id;
	atomic_int mailbox_nokick;
#endif /* !RPMSG_NO_MAILBOX */
};

/**
 * platform_init - initialize the platform
 *
 * It will initialize the platform including mailbox and shared memory.
 *
 * @argc: number of arguments
 * @argv: array of the input arguments
 * @platform: pointer to store the platform data pointer
 *
 * return 0 for success or negative value for failure
 */
int32_t platform_init(int32_t argc, char *argv[], void **platform);

/**
 * platform_create_rpmsg_vdev - create rpmsg vdev
 *
 * It will create rpmsg virtio device, and returns the rpmsg virtio
 * device pointer.
 *
 * @platform: pointer to the private data
 * @vdev_index: index of the virtio device, there can more than one vdev
 *              on the platform.
 * @role: virtio driver or virtio device of the vdev
 * @rst_cb: virtio device reset callback
 * @ns_bind_cb: rpmsg name service bind callback
 *
 * return pointer to the rpmsg virtio device
 */
struct rpmsg_device *
platform_create_rpmsg_vdev(void *platform, uint32_t vdev_index,
			   uint32_t role,
			   void (*rst_cb)(struct virtio_device *vdev),
			   rpmsg_ns_bind_cb ns_bind_cb);

/**
 * platform_poll - platform poll function
 *
 * @platform: pointer to the platform
 *
 * return negative value for errors, otherwise 0.
 */
int32_t platform_poll(void *platform);

/**
 * struct rproc_plat_info - Platform info for remoteproc
 * @rpdev: RPMsg device
 * @rproc: Remoteproc instance
 */
struct rproc_plat_info {
	struct rpmsg_device *rpdev;
	struct remoteproc *rproc;
};

/**
 * platform_poll_on_vdev_reset - Poll for virtio device reset
 *
 * @arg: pointer to rproc_plat_info
 * return negative value for errors, otherwise 0.
 */
int32_t platform_poll_on_vdev_reset(void *arg);

/**
 * platform_release_rpmsg_vdev - release rpmsg virtio device
 *
 * @rpdev: pointer to the rpmsg device
 * @platform: pointer to the platform
 */
void platform_release_rpmsg_vdev(struct rpmsg_device *rpdev, void *platform);

/**
 * platform_cleanup - clean up the platform resource
 *
 * @platform: pointer to the platform
 */
void platform_cleanup(void *platform);

#if defined __cplusplus
}
#endif

#endif /* PLATFORM_INFO_H_ */
