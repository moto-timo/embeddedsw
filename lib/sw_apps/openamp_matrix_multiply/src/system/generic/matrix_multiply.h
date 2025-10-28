/*
 * SPDX-License-Identifier: BSD-3-Clause
 */

#ifndef MATRIX_MULTIPLY_H
#define MATRIX_MULTIPLY_H

/* Core-specific RPMsg service names for dual R5 support */
#if XPAR_CPU_ID == 0
#define RPMSG_SERVICE_NAME         "rpmsg-openamp-demo-channel-r5-0"
#else
#define RPMSG_SERVICE_NAME         "rpmsg-openamp-demo-channel-r5-1"
#endif

#endif /* MATRIX_MULTIPLY_H */
