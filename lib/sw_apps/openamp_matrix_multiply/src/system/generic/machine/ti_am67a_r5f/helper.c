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
 *       helper.c
 *
 * DESCRIPTION
 *
 *       TI AM67A R5F platform initialization for standalone (baremetal)
 *       OpenAMP applications on BeagleY-AI.
 *
 **************************************************************************/

#include <stdio.h>
#include <stdarg.h>
#include "xparameters.h"
#include "xil_exception.h"
#include "xil_printf.h"
#include "xscugic.h"
#include "xil_cache.h"
#include <metal/sys.h>
#include <metal/irq.h>
#include "platform_info.h"

/* GIC device ID for AM67A R5F
 * The AM67A R5F subsystem uses the GIC for interrupt handling
 */
#define INTC_DEVICE_ID		XPAR_SCUGIC_0_DEVICE_ID

static XScuGic xInterruptController;

/**
 * app_gic_initialize - Initialize GIC interrupt controller
 *
 * Configures the ARM GIC (Generic Interrupt Controller) for the R5F core.
 * On AM67A:
 * - Each R5F core has its own GIC interface
 * - Mailbox interrupts are routed through GIC
 * - In split mode, each core gets independent interrupt routing
 *
 * Returns: 0 on success, XST_FAILURE on error
 */
static int32_t app_gic_initialize(void)
{
	uint32_t status;
	XScuGic_Config *int_ctrl_config;
	uint32_t int_id;
	uint32_t mask_cpu_id = ((u32)0x1 << XPAR_CPU_ID);
	uint32_t target_cpu;

	mask_cpu_id |= mask_cpu_id << 8U;
	mask_cpu_id |= mask_cpu_id << 16U;

	Xil_ExceptionDisable();

	/* Initialize the interrupt controller driver */
	int_ctrl_config = XScuGic_LookupConfig(INTC_DEVICE_ID);
	if (NULL == int_ctrl_config) {
		ML_ERR("GIC configuration lookup failed\r\n");
		return XST_FAILURE;
	}

	status = XScuGic_CfgInitialize(&xInterruptController, int_ctrl_config,
				       int_ctrl_config->CpuBaseAddress);
	if (status != XST_SUCCESS) {
		ML_ERR("GIC initialization failed\r\n");
		return XST_FAILURE;
	}

	/* Configure interrupt routing for this R5F core
	 * In split mode (dual independent cores), each interrupt should
	 * be routed to the appropriate core
	 */
	for (int_id = 32U; int_id < XSCUGIC_MAX_NUM_INTR_INPUTS; int_id = int_id + 4U) {
		target_cpu = XScuGic_DistReadReg(&xInterruptController,
						XSCUGIC_SPI_TARGET_OFFSET_CALC(int_id));
		/* Remove current CPU from interrupt target register */
		target_cpu &= ~mask_cpu_id;
		XScuGic_DistWriteReg(&xInterruptController,
					XSCUGIC_SPI_TARGET_OFFSET_CALC(int_id), target_cpu);
	}

	/* Map mailbox interrupt to this R5F core */
	XScuGic_InterruptMaptoCpu(&xInterruptController, XPAR_CPU_ID, MAILBOX_IRQ_VECT_ID);

	/* Register the interrupt handler to the ARM processor */
	Xil_ExceptionRegisterHandler(XIL_EXCEPTION_ID_IRQ_INT,
			(Xil_ExceptionHandler)&XScuGic_InterruptHandler,
			&xInterruptController);

	/* Disable the interrupt before enabling exception to avoid
	 * interrupts received before exception is enabled
	 */
	XScuGic_Disable(&xInterruptController, MAILBOX_IRQ_VECT_ID);

	Xil_ExceptionEnable();

	/* Connect mailbox interrupt ID with libmetal ISR */
	XScuGic_Connect(&xInterruptController, MAILBOX_IRQ_VECT_ID,
			(Xil_ExceptionHandler)&metal_xlnx_irq_isr,
			(void *)MAILBOX_IRQ_VECT_ID);

	ML_INFO("GIC initialized for AM67A R5F core %d\r\n", XPAR_CPU_ID);
	return 0;
}

/**
 * Circular buffer for libmetal trace logging
 * This buffer is shared with Linux via the resource table
 * and can be read via debugfs on the Linux side:
 * /sys/kernel/debug/remoteproc/remoteprocX/trace0
 */
extern char *get_rsc_trace_info(uint32_t *);
static struct {
	char * c_buf;      /* Buffer pointer from resource table */
	uint32_t c_len;    /* Buffer length */
	uint32_t c_pos;    /* Current write position */
	uint32_t c_cnt;    /* Message counter */
} circ;

/**
 * rsc_trace_putchar - Write character to circular trace buffer
 * @c: Character to write
 */
static void rsc_trace_putchar(char c)
{
	if (circ.c_pos >= circ.c_len)
		circ.c_pos = 0;
	circ.c_buf[circ.c_pos++] = c;
}

/**
 * rsc_trace_logger - Custom logger for libmetal
 * @level: Log level
 * @format: Printf-style format string
 *
 * Logs to both the circular trace buffer (visible in Linux debugfs)
 * and the console (if connected).
 */
static void rsc_trace_logger(enum metal_log_level level,
			   const char *format, ...)
{
	char msg[128];
	char *p;
	int32_t len;
	va_list args;

	/* Prefix with record count and log level: "cnt L6 " */
	len = sprintf(msg, "%u L%u ", circ.c_cnt, level);
	if (len < 0 || len >= sizeof(msg))
		len = 0;
	circ.c_cnt++;

	va_start(args, format);
	vsnprintf(msg + len, sizeof(msg) - len, format, args);
	va_end(args);

	/* Copy to circular buffer (visible in Linux via debugfs) */
	for (len = 0, p = msg; *p && len < sizeof(msg); ++len, ++p)
		rsc_trace_putchar(*p);

	/* Also print to console for local debugging */
	xil_printf("%s", msg);
}

/**
 * init_system - Initialize hardware subsystems
 *
 * Main initialization entry point called from main().
 * Initializes:
 * - Libmetal (low-level abstraction layer)
 * - GIC (interrupt controller)
 * - Trace logging
 *
 * Returns: 0 on success, negative on error
 */
int32_t init_system(void)
{
	int32_t ret;
	struct metal_init_params metal_param = METAL_INIT_DEFAULTS;

	/* Setup trace buffer logging */
	circ.c_buf = get_rsc_trace_info(&circ.c_len);
	if (circ.c_buf && circ.c_len) {
		metal_param.log_handler = &rsc_trace_logger;
		metal_param.log_level = METAL_LOG_DEBUG;
		circ.c_pos = circ.c_cnt = 0;
	}

	/* Initialize libmetal (OpenAMP dependency) */
	metal_init(&metal_param);

	/* Configure the GIC for mailbox interrupts */
	app_gic_initialize();

	/* Initialize metal IRQ controller
	 * Note: Using Xilinx metal IRQ API for compatibility
	 * TI platforms can use the same abstraction layer
	 */
	ret = metal_xlnx_irq_init();
	if (ret != 0) {
		ML_ERR("metal IRQ initialization failed: %d\r\n", ret);
	} else {
		ML_INFO("AM67A R5F system initialized successfully\r\n");
	}

	ML_DBG("trace_buf=%p, trace_len=%u\r\n", circ.c_buf, circ.c_len);
	return ret;
}

/**
 * cleanup_system - Cleanup hardware subsystems
 *
 * Called on application exit to clean up resources.
 */
void cleanup_system()
{
	metal_finish();

	/* Disable and invalidate caches */
	Xil_DCacheDisable();
	Xil_ICacheDisable();
	Xil_DCacheInvalidate();
	Xil_ICacheInvalidate();
}
