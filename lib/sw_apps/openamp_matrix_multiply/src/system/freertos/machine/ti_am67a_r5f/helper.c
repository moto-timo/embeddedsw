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
 *       TI AM67A R5F platform initialization for FreeRTOS
 *       OpenAMP applications on BeagleY-AI.
 *
 **************************************************************************/

#include <stdio.h>
#include <stdarg.h>
#include "xparameters.h"
#include "xil_exception.h"
#include "xil_printf.h"
#include "FreeRTOS.h"
#include "xil_cache.h"
#include <metal/sys.h>
#include <metal/irq.h>
#include "platform_info.h"

/**
 * app_gic_initialize - Interrupt Controller setup for FreeRTOS
 *
 * With FreeRTOS, the interrupt controller is already initialized by the
 * FreeRTOS porting layer. We only need to register our ISR.
 *
 * The mailbox interrupt (MAILBOX_IRQ_VECT_ID) can also be enabled via
 * vPortEnableInterrupt() which calls XScuGic_Enable().
 *
 * For this demo, vPortEnableInterrupt() is not needed as the interrupt
 * is enabled via metal_irq_enable() in ti_am67a_r5f_a53_rproc.c.
 *
 * Returns: 0 on success
 */
static int app_gic_initialize(void)
{
	/*
	 * Register the ISR with the interrupt controller instance
	 * initialized by FreeRTOS porting layer.
	 */
	xPortInstallInterruptHandler(MAILBOX_IRQ_VECT_ID,
				     (Xil_ExceptionHandler)metal_xlnx_irq_isr,
				     (void *)MAILBOX_IRQ_VECT_ID);

	ML_INFO("FreeRTOS GIC configured for AM67A R5F mailbox interrupt\r\n");
	return 0;
}

/**
 * Circular buffer for libmetal trace logging
 * This buffer is shared with Linux via the resource table
 * and can be read via debugfs on the Linux side.
 *
 * Note: In a multi-threaded FreeRTOS environment, proper locking
 * may be needed if multiple tasks log simultaneously.
 */
extern char *get_rsc_trace_info(unsigned int *);
static struct {
	char * c_buf;         /* Buffer pointer from resource table */
	unsigned int c_len;   /* Buffer length */
	unsigned int c_pos;   /* Current write position */
	unsigned int c_cnt;   /* Message counter */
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
 * rsc_trace_logger - Custom logger for libmetal with FreeRTOS timestamps
 * @level: Log level
 * @format: Printf-style format string
 *
 * Logs to both the circular trace buffer (visible in Linux debugfs)
 * and the console. Includes FreeRTOS tick count for timing analysis.
 */
static void rsc_trace_logger(enum metal_log_level level,
			   const char *format, ...)
{
	char msg[128];
	char *p;
	int len;
	va_list args;

	/* Prefix with timestamp (FreeRTOS ticks), count, and log level */
	len = sprintf(msg, "%u %u L%u ", xTaskGetTickCount(),
			circ.c_cnt, level);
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
 * init_system - Initialize hardware subsystems for FreeRTOS
 *
 * Main initialization entry point called from main().
 * With FreeRTOS, the OS has already initialized basic hardware.
 * We initialize:
 * - Libmetal (low-level abstraction layer)
 * - Mailbox interrupt handling
 * - Trace logging
 *
 * Returns: 0 on success, non-zero on error
 */
int init_system(void)
{
	int ret;
	struct metal_init_params metal_param = METAL_INIT_DEFAULTS;

	/* Setup trace buffer logging */
	circ.c_buf = get_rsc_trace_info(&circ.c_len);
	if (circ.c_buf && circ.c_len) {
		metal_param.log_handler = rsc_trace_logger;
		metal_param.log_level = METAL_LOG_DEBUG;
		circ.c_pos = circ.c_cnt = 0;
	}

	/* Initialize libmetal (OpenAMP dependency) */
	metal_init(&metal_param);

	/* Configure GIC for mailbox interrupts */
	app_gic_initialize();

	/* Initialize metal IRQ controller
	 * Note: Using Xilinx metal IRQ API for compatibility
	 */
	ret = metal_xlnx_irq_init();
	if (ret) {
		ML_ERR("metal IRQ initialization failed: %d\r\n", ret);
	} else {
		ML_INFO("AM67A R5F system with FreeRTOS initialized\r\n");
	}

	ML_DBG("trace_buf=%p, trace_len=%u, FreeRTOS_tick_rate=%u\r\n",
		circ.c_buf, circ.c_len, configTICK_RATE_HZ);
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
