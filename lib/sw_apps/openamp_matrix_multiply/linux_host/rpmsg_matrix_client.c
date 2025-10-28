/*
 * RPMsg Matrix Multiply Client - Dual R5 PREEMPT_RT Demo
 *
 * This application demonstrates high-performance parallel processing using
 * both Cortex-R5 cores with PREEMPT_RT Linux kernel features.
 *
 * Features:
 * - High-resolution timer with 10ms interval
 * - CPU affinity pinned to Cortex-A53 core 1
 * - Real-time thread priority (SCHED_FIFO)
 * - Round-robin request distribution to R5_0 and R5_1
 * - Performance statistics and latency measurements
 *
 * SPDX-License-Identifier: BSD-3-Clause
 * Copyright (c) 2024 Advanced Micro Devices, Inc. All Rights Reserved.
 */

#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <errno.h>
#include <time.h>
#include <signal.h>
#include <pthread.h>
#include <sched.h>
#include <sys/ioctl.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <linux/rpmsg.h>

/* Configuration */
#define RPMSG_DEV_R5_0          "/dev/rpmsg_ctrl0"
#define RPMSG_DEV_R5_1          "/dev/rpmsg_ctrl1"
#define RPMSG_SERVICE_R5_0      "rpmsg-openamp-demo-channel-r5-0"
#define RPMSG_SERVICE_R5_1      "rpmsg-openamp-demo-channel-r5-1"

#define TIMER_INTERVAL_MS       10
#define TIMER_INTERVAL_NS       (TIMER_INTERVAL_MS * 1000000L)
#define MAX_SIZE                6
#define NUM_MATRIX              2
#define SHUTDOWN_MSG            0xEF56A55A

/* CPU affinity - pin to A53 core 1 */
#define TARGET_CPU              1

/* Real-time priority */
#define RT_PRIORITY             80

/* Statistics interval (in timer ticks) */
#define STATS_INTERVAL          100  /* Print stats every 1 second */

/* Matrix structure - must match R5 firmware */
typedef struct _matrix {
    uint32_t size;
    uint32_t elements[MAX_SIZE][MAX_SIZE];
} matrix_t;

/* Per-core endpoint info */
typedef struct {
    int fd;
    int ept_fd;
    const char *dev_name;
    const char *service_name;
    uint32_t request_count;
    uint64_t total_latency_ns;
    uint64_t min_latency_ns;
    uint64_t max_latency_ns;
    struct timespec last_send_time;
} rpmsg_endpoint_t;

/* Global state */
static struct {
    rpmsg_endpoint_t r5_0;
    rpmsg_endpoint_t r5_1;
    timer_t timer_id;
    volatile int running;
    uint32_t total_requests;
    uint32_t total_responses;
    uint32_t errors;
    uint32_t tick_count;
} g_state = {
    .r5_0 = {
        .fd = -1,
        .ept_fd = -1,
        .dev_name = RPMSG_DEV_R5_0,
        .service_name = RPMSG_SERVICE_R5_0,
        .min_latency_ns = UINT64_MAX,
    },
    .r5_1 = {
        .fd = -1,
        .ept_fd = -1,
        .dev_name = RPMSG_DEV_R5_1,
        .service_name = RPMSG_SERVICE_R5_1,
        .min_latency_ns = UINT64_MAX,
    },
    .running = 1,
};

/*-----------------------------------------------------------------------------
 * Utility Functions
 *-----------------------------------------------------------------------------*/

static uint64_t timespec_diff_ns(struct timespec *start, struct timespec *end)
{
    uint64_t ns = (end->tv_sec - start->tv_sec) * 1000000000ULL;
    ns += (end->tv_nsec - start->tv_nsec);
    return ns;
}

static void print_statistics(void)
{
    printf("\n===== Performance Statistics =====\n");
    printf("Total Requests:  %u\n", g_state.total_requests);
    printf("Total Responses: %u\n", g_state.total_responses);
    printf("Errors:          %u\n", g_state.errors);
    printf("\nR5_0 Statistics:\n");
    printf("  Requests:      %u\n", g_state.r5_0.request_count);
    if (g_state.r5_0.request_count > 0) {
        printf("  Avg Latency:   %.2f us\n",
               (double)g_state.r5_0.total_latency_ns / g_state.r5_0.request_count / 1000.0);
        printf("  Min Latency:   %.2f us\n", (double)g_state.r5_0.min_latency_ns / 1000.0);
        printf("  Max Latency:   %.2f us\n", (double)g_state.r5_0.max_latency_ns / 1000.0);
    }
    printf("\nR5_1 Statistics:\n");
    printf("  Requests:      %u\n", g_state.r5_1.request_count);
    if (g_state.r5_1.request_count > 0) {
        printf("  Avg Latency:   %.2f us\n",
               (double)g_state.r5_1.total_latency_ns / g_state.r5_1.request_count / 1000.0);
        printf("  Min Latency:   %.2f us\n", (double)g_state.r5_1.min_latency_ns / 1000.0);
        printf("  Max Latency:   %.2f us\n", (double)g_state.r5_1.max_latency_ns / 1000.0);
    }
    printf("==================================\n\n");
}

/*-----------------------------------------------------------------------------
 * Matrix Generation
 *-----------------------------------------------------------------------------*/

static void generate_test_matrices(matrix_t *m1, matrix_t *m2, uint32_t size)
{
    uint32_t i, j;

    m1->size = size;
    m2->size = size;

    for (i = 0; i < size; i++) {
        for (j = 0; j < size; j++) {
            m1->elements[i][j] = (i + j) & 0xFF;
            m2->elements[i][j] = (i * j) & 0xFF;
        }
    }
}

/*-----------------------------------------------------------------------------
 * RPMsg Endpoint Management
 *-----------------------------------------------------------------------------*/

static int create_rpmsg_endpoint(rpmsg_endpoint_t *ept)
{
    struct rpmsg_endpoint_info eptinfo;
    char ept_dev_name[32];
    int ret;

    /* Open control device */
    ept->fd = open(ept->dev_name, O_RDWR);
    if (ept->fd < 0) {
        fprintf(stderr, "Failed to open %s: %s\n", ept->dev_name, strerror(errno));
        return -1;
    }

    /* Create endpoint */
    strncpy(eptinfo.name, ept->service_name, sizeof(eptinfo.name));
    eptinfo.src = 0;
    eptinfo.dst = 0xFFFFFFFF;

    ret = ioctl(ept->fd, RPMSG_CREATE_EPT_IOCTL, &eptinfo);
    if (ret < 0) {
        fprintf(stderr, "Failed to create endpoint for %s: %s\n",
                ept->service_name, strerror(errno));
        close(ept->fd);
        ept->fd = -1;
        return -1;
    }

    /* Open endpoint device */
    snprintf(ept_dev_name, sizeof(ept_dev_name), "/dev/rpmsg%d", ret);
    ept->ept_fd = open(ept_dev_name, O_RDWR | O_NONBLOCK);
    if (ept->ept_fd < 0) {
        fprintf(stderr, "Failed to open endpoint %s: %s\n",
                ept_dev_name, strerror(errno));
        close(ept->fd);
        ept->fd = -1;
        return -1;
    }

    printf("Created endpoint: %s -> %s\n", ept->service_name, ept_dev_name);
    return 0;
}

static void destroy_rpmsg_endpoint(rpmsg_endpoint_t *ept)
{
    if (ept->ept_fd >= 0) {
        close(ept->ept_fd);
        ept->ept_fd = -1;
    }
    if (ept->fd >= 0) {
        close(ept->fd);
        ept->fd = -1;
    }
}

/*-----------------------------------------------------------------------------
 * Send/Receive Operations
 *-----------------------------------------------------------------------------*/

static int send_matrix_request(rpmsg_endpoint_t *ept, matrix_t *m1, matrix_t *m2)
{
    matrix_t matrices[NUM_MATRIX];
    ssize_t bytes_written;

    memcpy(&matrices[0], m1, sizeof(matrix_t));
    memcpy(&matrices[1], m2, sizeof(matrix_t));

    /* Record send time for latency measurement */
    clock_gettime(CLOCK_MONOTONIC, &ept->last_send_time);

    bytes_written = write(ept->ept_fd, matrices, sizeof(matrices));
    if (bytes_written < 0) {
        if (errno != EAGAIN && errno != EWOULDBLOCK) {
            fprintf(stderr, "Write to %s failed: %s\n",
                    ept->service_name, strerror(errno));
            return -1;
        }
        return 0; /* Would block, try again later */
    }

    if (bytes_written != sizeof(matrices)) {
        fprintf(stderr, "Partial write to %s: %zd/%zu bytes\n",
                ept->service_name, bytes_written, sizeof(matrices));
        return -1;
    }

    ept->request_count++;
    g_state.total_requests++;

    return 1;
}

static int receive_matrix_result(rpmsg_endpoint_t *ept)
{
    matrix_t result;
    ssize_t bytes_read;
    struct timespec now;
    uint64_t latency_ns;

    bytes_read = read(ept->ept_fd, &result, sizeof(result));
    if (bytes_read < 0) {
        if (errno == EAGAIN || errno == EWOULDBLOCK) {
            return 0; /* No data available */
        }
        fprintf(stderr, "Read from %s failed: %s\n",
                ept->service_name, strerror(errno));
        g_state.errors++;
        return -1;
    }

    if (bytes_read != sizeof(result)) {
        fprintf(stderr, "Partial read from %s: %zd/%zu bytes\n",
                ept->service_name, bytes_read, sizeof(result));
        g_state.errors++;
        return -1;
    }

    /* Calculate latency */
    clock_gettime(CLOCK_MONOTONIC, &now);
    latency_ns = timespec_diff_ns(&ept->last_send_time, &now);

    /* Update statistics */
    ept->total_latency_ns += latency_ns;
    if (latency_ns < ept->min_latency_ns)
        ept->min_latency_ns = latency_ns;
    if (latency_ns > ept->max_latency_ns)
        ept->max_latency_ns = latency_ns;

    g_state.total_responses++;

    return 1;
}

/*-----------------------------------------------------------------------------
 * Timer Handler
 *-----------------------------------------------------------------------------*/

static void timer_handler(int sig, siginfo_t *si, void *uc)
{
    static int alternate = 0;
    matrix_t m1, m2;
    rpmsg_endpoint_t *ept;

    (void)sig;
    (void)si;
    (void)uc;

    if (!g_state.running)
        return;

    /* Receive any pending responses from both cores */
    receive_matrix_result(&g_state.r5_0);
    receive_matrix_result(&g_state.r5_1);

    /* Alternate between R5_0 and R5_1 */
    ept = (alternate == 0) ? &g_state.r5_0 : &g_state.r5_1;
    alternate = !alternate;

    /* Generate random-sized matrices (2x2 to 6x6) */
    generate_test_matrices(&m1, &m2, 2 + (rand() % 5));

    /* Send request */
    send_matrix_request(ept, &m1, &m2);

    /* Increment tick counter */
    g_state.tick_count++;

    /* Print statistics periodically */
    if (g_state.tick_count % STATS_INTERVAL == 0) {
        print_statistics();
    }
}

/*-----------------------------------------------------------------------------
 * Real-time Setup
 *-----------------------------------------------------------------------------*/

static int setup_realtime(void)
{
    struct sched_param param;
    cpu_set_t cpuset;
    int ret;

    /* Set CPU affinity to core 1 (A53 core 1) */
    CPU_ZERO(&cpuset);
    CPU_SET(TARGET_CPU, &cpuset);

    ret = sched_setaffinity(0, sizeof(cpuset), &cpuset);
    if (ret < 0) {
        fprintf(stderr, "Failed to set CPU affinity to core %d: %s\n",
                TARGET_CPU, strerror(errno));
        fprintf(stderr, "Warning: Continuing without CPU affinity\n");
    } else {
        printf("Thread pinned to CPU %d\n", TARGET_CPU);
    }

    /* Set real-time scheduling policy (SCHED_FIFO) */
    param.sched_priority = RT_PRIORITY;
    ret = sched_setscheduler(0, SCHED_FIFO, &param);
    if (ret < 0) {
        fprintf(stderr, "Failed to set SCHED_FIFO priority %d: %s\n",
                RT_PRIORITY, strerror(errno));
        fprintf(stderr, "Warning: Continuing without RT priority\n");
        fprintf(stderr, "Note: You may need to run with sudo or set rtprio limits\n");
    } else {
        printf("Real-time priority set to %d (SCHED_FIFO)\n", RT_PRIORITY);
    }

    /* Lock memory to prevent page faults */
    ret = mlockall(MCL_CURRENT | MCL_FUTURE);
    if (ret < 0) {
        fprintf(stderr, "Warning: Failed to lock memory: %s\n", strerror(errno));
    } else {
        printf("Memory locked to prevent page faults\n");
    }

    return 0;
}

/*-----------------------------------------------------------------------------
 * High-Resolution Timer Setup
 *-----------------------------------------------------------------------------*/

static int setup_timer(void)
{
    struct sigevent sev;
    struct sigaction sa;
    struct itimerspec its;
    int ret;

    /* Setup signal handler */
    sa.sa_flags = SA_SIGINFO;
    sa.sa_sigaction = timer_handler;
    sigemptyset(&sa.sa_mask);

    ret = sigaction(SIGRTMIN, &sa, NULL);
    if (ret < 0) {
        fprintf(stderr, "Failed to setup signal handler: %s\n", strerror(errno));
        return -1;
    }

    /* Create timer */
    sev.sigev_notify = SIGEV_SIGNAL;
    sev.sigev_signo = SIGRTMIN;
    sev.sigev_value.sival_ptr = &g_state.timer_id;

    ret = timer_create(CLOCK_MONOTONIC, &sev, &g_state.timer_id);
    if (ret < 0) {
        fprintf(stderr, "Failed to create timer: %s\n", strerror(errno));
        return -1;
    }

    /* Configure timer for 10ms interval */
    its.it_value.tv_sec = 0;
    its.it_value.tv_nsec = TIMER_INTERVAL_NS;
    its.it_interval.tv_sec = 0;
    its.it_interval.tv_nsec = TIMER_INTERVAL_NS;

    ret = timer_settime(g_state.timer_id, 0, &its, NULL);
    if (ret < 0) {
        fprintf(stderr, "Failed to start timer: %s\n", strerror(errno));
        timer_delete(g_state.timer_id);
        return -1;
    }

    printf("High-resolution timer started: %d ms interval\n", TIMER_INTERVAL_MS);
    return 0;
}

/*-----------------------------------------------------------------------------
 * Signal Handler for Clean Shutdown
 *-----------------------------------------------------------------------------*/

static void shutdown_handler(int sig)
{
    (void)sig;
    printf("\nShutdown requested...\n");
    g_state.running = 0;
}

/*-----------------------------------------------------------------------------
 * Main
 *-----------------------------------------------------------------------------*/

int main(int argc, char *argv[])
{
    struct sigaction sa;
    int ret;

    (void)argc;
    (void)argv;

    printf("============================================\n");
    printf("RPMsg Matrix Multiply Client - Dual R5 Demo\n");
    printf("PREEMPT_RT Features Enabled\n");
    printf("============================================\n\n");

    /* Setup signal handler for graceful shutdown */
    sa.sa_handler = shutdown_handler;
    sigemptyset(&sa.sa_mask);
    sa.sa_flags = 0;
    sigaction(SIGINT, &sa, NULL);
    sigaction(SIGTERM, &sa, NULL);

    /* Initialize random seed */
    srand(time(NULL));

    /* Setup real-time features */
    printf("Setting up real-time features...\n");
    setup_realtime();
    printf("\n");

    /* Create RPMsg endpoints */
    printf("Creating RPMsg endpoints...\n");
    if (create_rpmsg_endpoint(&g_state.r5_0) < 0) {
        fprintf(stderr, "Failed to create endpoint for R5_0\n");
        return 1;
    }

    if (create_rpmsg_endpoint(&g_state.r5_1) < 0) {
        fprintf(stderr, "Failed to create endpoint for R5_1\n");
        destroy_rpmsg_endpoint(&g_state.r5_0);
        return 1;
    }
    printf("\n");

    /* Setup high-resolution timer */
    printf("Setting up high-resolution timer...\n");
    if (setup_timer() < 0) {
        fprintf(stderr, "Failed to setup timer\n");
        destroy_rpmsg_endpoint(&g_state.r5_0);
        destroy_rpmsg_endpoint(&g_state.r5_1);
        return 1;
    }
    printf("\n");

    printf("Running... Press Ctrl+C to stop\n");
    printf("Statistics will be printed every %d seconds\n\n",
           STATS_INTERVAL * TIMER_INTERVAL_MS / 1000);

    /* Main loop - just wait for signals */
    while (g_state.running) {
        pause();
    }

    /* Cleanup */
    printf("\nCleaning up...\n");
    timer_delete(g_state.timer_id);

    /* Send shutdown message to both R5 cores */
    uint32_t shutdown_msg = SHUTDOWN_MSG;
    write(g_state.r5_0.ept_fd, &shutdown_msg, sizeof(shutdown_msg));
    write(g_state.r5_1.ept_fd, &shutdown_msg, sizeof(shutdown_msg));

    usleep(100000); /* Wait 100ms for shutdown */

    destroy_rpmsg_endpoint(&g_state.r5_0);
    destroy_rpmsg_endpoint(&g_state.r5_1);

    /* Print final statistics */
    print_statistics();

    printf("Shutdown complete.\n");
    return 0;
}
