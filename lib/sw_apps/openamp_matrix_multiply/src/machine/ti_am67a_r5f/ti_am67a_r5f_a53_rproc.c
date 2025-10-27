/*
 * Copyright (c) 2014, Mentor Graphics Corporation
 * All rights reserved.
 * Copyright (c) 2025 Texas Instruments Incorporated - http://www.ti.com/
 * Copyright (c) 2025 BeagleBoard.org Foundation
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

/**************************************************************************
 * FILE NAME
 *
 *       ti_am67a_r5f_a53_rproc.c
 *
 * DESCRIPTION
 *
 *       This file defines TI AM67A (J722S) R5F to A53 platform specific
 *       remoteproc implementation for BeagleY-AI.
 *
 *       The AM67A uses mailbox clusters instead of IPI for inter-processor
 *       communication. This implementation handles:
 *       - Mailbox interrupt handling
 *       - Shared memory mapping
 *       - Dual R5F core support (split mode)
 *
 **************************************************************************/

#include <metal/atomic.h>
#include <metal/assert.h>
#include <metal/device.h>
#include <metal/irq.h>
#include <metal/utilities.h>
#include <openamp/rpmsg_virtio.h>
#include "platform_info.h"

#ifndef RPMSG_NO_MAILBOX
/* TI Mailbox Register Offsets
 * The AM67A mailbox uses a message queue architecture
 */
#define MAILBOX_MESSAGE_OFFSET     0x00000000    /* Message register */
#define MAILBOX_FIFOSTATUS_OFFSET  0x00000080    /* FIFO status */
#define MAILBOX_MSGSTATUS_OFFSET   0x000000C0    /* Message status */
#define MAILBOX_IRQSTATUS_RAW_OFFSET 0x00000100  /* Raw interrupt status */
#define MAILBOX_IRQSTATUS_CLR_OFFSET 0x00000104  /* Clear interrupt status */
#define MAILBOX_IRQENABLE_SET_OFFSET 0x00000108  /* Enable interrupt */
#define MAILBOX_IRQENABLE_CLR_OFFSET 0x0000010C  /* Disable interrupt */

/* Mailbox user offsets - each user has separate registers */
#define MAILBOX_USER_OFFSET(user_id) (0x200 * (user_id))

/**
 * ti_am67a_r5f_a53_proc_irq_handler - Mailbox interrupt handler
 * @vect_id: Interrupt vector ID
 * @data: Remoteproc instance pointer
 *
 * Handles mailbox interrupts from the A53 host processor.
 * Clears the interrupt and signals OpenAMP to process messages.
 */
static int32_t ti_am67a_r5f_a53_proc_irq_handler(int32_t vect_id, void *data)
{
	struct remoteproc *rproc = data;
	struct remoteproc_priv *prproc;
	uint32_t mailbox_irq_status;
	uint32_t user_offset;

	(void)vect_id;
	if (!rproc)
		return METAL_IRQ_NOT_HANDLED;

	prproc = rproc->priv;
	user_offset = MAILBOX_USER_OFFSET(prproc->mailbox_user_id);

	/* Read interrupt status for this mailbox user */
	mailbox_irq_status = (uint32_t)metal_io_read32(prproc->kick_io,
		user_offset + MAILBOX_IRQSTATUS_RAW_OFFSET);

	if (mailbox_irq_status) {
		/* Clear the mailbox notification flag */
		atomic_flag_clear(&prproc->mailbox_nokick);

		/* Clear interrupt status */
		metal_io_write32(prproc->kick_io,
				 user_offset + MAILBOX_IRQSTATUS_CLR_OFFSET,
				 mailbox_irq_status);
		return METAL_IRQ_HANDLED;
	}
	return METAL_IRQ_NOT_HANDLED;
}
#endif /* !RPMSG_NO_MAILBOX */

/**
 * ti_am67a_r5f_a53_proc_init - Initialize remoteproc
 * @rproc: Remoteproc instance
 * @ops: Remoteproc operations
 * @arg: Private data (remoteproc_priv)
 *
 * Initializes the mailbox device and interrupt handling.
 */
static struct remoteproc *
ti_am67a_r5f_a53_proc_init(struct remoteproc *rproc,
            struct remoteproc_ops *ops, void *arg)
{
	struct remoteproc_priv *prproc = arg;
	struct metal_device *kick_dev = NULL;
	uint32_t irq_vect;
	uint32_t user_offset;
	int32_t ret;

	if (!rproc || !prproc || !ops)
		return NULL;

	ret = metal_device_open(prproc->kick_dev_bus_name,
				prproc->kick_dev_name,
				&kick_dev);
	ML_DBG("metal_device_open(%s, %s, %p)\r\n", prproc->kick_dev_bus_name,
		prproc->kick_dev_name, kick_dev);
	if (ret != 0) {
		ML_ERR("failed to open mailbox device: %d.\r\n", ret);
		return NULL;
	}

	rproc->priv = prproc;
	prproc->kick_dev = kick_dev;
	prproc->kick_io = metal_device_io_region(kick_dev, 0);
	if (!prproc->kick_io)
		goto err1;

#ifndef RPMSG_NO_MAILBOX
	atomic_store(&prproc->mailbox_nokick, 1);

	/* Calculate user-specific register offset */
	user_offset = MAILBOX_USER_OFFSET(prproc->mailbox_user_id);

	/* Register interrupt handler and enable interrupt */
	irq_vect = (uintptr_t)kick_dev->irq_info;
	metal_irq_register(irq_vect, &ti_am67a_r5f_a53_proc_irq_handler, rproc);
	metal_irq_enable(irq_vect);

	/* Enable mailbox new message interrupt */
	metal_io_write32(prproc->kick_io,
			 user_offset + MAILBOX_IRQENABLE_SET_OFFSET,
			 0x1);  /* Enable new message interrupt */
#else
	(void)irq_vect;
	(void)user_offset;
	metal_io_write32(prproc->kick_io, 0, !POLL_STOP);
#endif /* !RPMSG_NO_MAILBOX */
	rproc->ops = ops;

	ML_INFO("AM67A R5F remoteproc initialized successfully\r\n");
	return rproc;

err1:
	ML_ERR("Failed to get mailbox I/O region\r\n");
	metal_device_close(kick_dev);
	return NULL;
}

/**
 * ti_am67a_r5f_a53_proc_remove - Cleanup remoteproc
 * @rproc: Remoteproc instance
 *
 * Disables interrupts and closes mailbox device.
 */
static void ti_am67a_r5f_a53_proc_remove(struct remoteproc *rproc)
{
	struct remoteproc_priv *prproc;
	struct metal_device *dev;
	uint32_t user_offset;

	if (!rproc)
		return;

	prproc = rproc->priv;
#ifndef RPMSG_NO_MAILBOX
	user_offset = MAILBOX_USER_OFFSET(prproc->mailbox_user_id);

	/* Disable mailbox interrupts */
	metal_io_write32(prproc->kick_io,
			 user_offset + MAILBOX_IRQENABLE_CLR_OFFSET,
			 0x1);

	dev = prproc->kick_dev;
	if (dev != 0) {
		metal_irq_disable((uintptr_t)dev->irq_info);
		metal_irq_unregister((uintptr_t)dev->irq_info);
	}
#else /* RPMSG_NO_MAILBOX */
	(void)dev;
	(void)user_offset;
#endif /* !RPMSG_NO_MAILBOX */
	metal_device_close(prproc->kick_dev);
}

/**
 * ti_am67a_r5f_a53_proc_mmap - Map memory region
 * @rproc: Remoteproc instance
 * @pa: Physical address pointer
 * @da: Device address pointer
 * @size: Memory region size
 * @attribute: Memory attributes
 * @io: I/O region pointer
 *
 * Maps shared memory regions for communication with A53 host.
 */
static void *
ti_am67a_r5f_a53_proc_mmap(struct remoteproc *rproc, metal_phys_addr_t *pa,
			metal_phys_addr_t *da, size_t size,
			unsigned int attribute, struct metal_io_region **io)
{
	struct remoteproc_mem *mem = NULL;
	metal_phys_addr_t lpa, lda;
	struct metal_io_region *tmpio = NULL;

	lpa = *pa;
	lda = *da;
	ML_DBG("lpa,lda= %p,%p\r\n", lpa, lda);

	if (lpa == METAL_BAD_PHYS && lda == METAL_BAD_PHYS)
		return NULL;
	if (lpa == METAL_BAD_PHYS)
		lpa = lda;
	if (lda == METAL_BAD_PHYS)
		lda = lpa;

	if (!attribute)
		attribute = NORM_SHARED_NCACHE | PRIV_RW_USER_RW;

	mem = metal_allocate_memory(sizeof(*mem));
	ML_DBG("mem= %p\r\n", mem);
	if (!mem)
		return NULL;
	memset(mem, 0, sizeof(*mem));

	tmpio = metal_allocate_memory(sizeof(*tmpio));
	ML_DBG("tmpio= %p\r\n", tmpio);
	if (!tmpio) {
		metal_free_memory(mem);
		return NULL;
	}
	memset(tmpio, 0, sizeof(*tmpio));

	remoteproc_init_mem(mem, NULL, lpa, lda, size, tmpio);
	/* va is the same as pa in this platform */
	metal_io_init(tmpio, (void *)lpa, &mem->pa, size,
		      sizeof(metal_phys_addr_t) << 3, attribute, NULL);
	remoteproc_add_mem(rproc, mem);
	*pa = lpa;
	*da = lda;
	if (io)
		*io = tmpio;

	return metal_io_phys_to_virt(tmpio, mem->pa);
}

/**
 * ti_am67a_r5f_a53_proc_notify - Send notification to A53
 * @rproc: Remoteproc instance
 * @id: Notification ID
 *
 * Sends mailbox message to notify A53 host of new RPMsg data.
 */
static int ti_am67a_r5f_a53_proc_notify(struct remoteproc *rproc, uint32_t id)
{
	struct remoteproc_priv *prproc;
	uint32_t user_offset;

	(void)id;
	if (!rproc)
		return -1;

	prproc = rproc->priv;

#ifdef RPMSG_NO_MAILBOX
	metal_io_write32(prproc->kick_io, 0, POLL_STOP);
#else
	user_offset = MAILBOX_USER_OFFSET(prproc->mailbox_user_id);

	/* Write message to mailbox FIFO to trigger interrupt on A53 */
	metal_io_write32(prproc->kick_io,
			 user_offset + MAILBOX_MESSAGE_OFFSET,
			 0x1);  /* Simple notification message */
#endif /* RPMSG_NO_MAILBOX */
	return 0;
}

/**
 * ti_am67a_r5f_a53_proc_ops - Remoteproc operations for AM67A R5F
 *
 * Processor operations from R5F to A53. It defines notification
 * operation and remote processor management operations specific
 * to the TI AM67A mailbox architecture.
 */
struct remoteproc_ops ti_am67a_r5f_a53_proc_ops = {
	.init = &ti_am67a_r5f_a53_proc_init,
	.remove = &ti_am67a_r5f_a53_proc_remove,
	.mmap = &ti_am67a_r5f_a53_proc_mmap,
	.notify = &ti_am67a_r5f_a53_proc_notify,
	.start = NULL,
	.stop = NULL,
	.shutdown = NULL,
};
