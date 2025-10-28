# RPMsg Matrix Multiply Client - Linux Host Application

## Overview

High-performance Linux userspace client application that demonstrates parallel processing using both Cortex-R5 cores on ZynqMP platforms. Designed for PREEMPT_RT Linux kernels with real-time optimizations.

## Features

### Real-Time Performance
- **High-Resolution Timer**: 10ms interval using POSIX `timer_create()`
- **SCHED_FIFO Scheduling**: Real-time priority (80) for deterministic behavior
- **CPU Affinity**: Pinned to Cortex-A53 core 1 for consistent performance
- **Memory Locking**: `mlockall()` to prevent page faults during execution

### Parallel Processing
- **Round-Robin Distribution**: Alternates requests between R5_0 and R5_1 every 10ms
- **Dual RPMsg Channels**: Simultaneous communication with both R5 cores
- **Non-Blocking I/O**: Asynchronous send/receive for maximum throughput

### Performance Monitoring
- **Latency Measurements**: Min/Max/Average round-trip time per core
- **Request Tracking**: Total requests, responses, and error counts
- **Periodic Statistics**: Printed every second (configurable)

## Building

### Native Build (on ZynqMP)

```bash
cd linux_host
make
```

### Cross-Compilation

For ARM64 targets:

```bash
make CROSS_COMPILE=aarch64-linux-gnu-
```

For ARM32 targets:

```bash
make CROSS_COMPILE=arm-linux-gnueabihf-
```

### Debug Build

```bash
make DEBUG=1
```

### Build Options

| Variable | Default | Description |
|----------|---------|-------------|
| `CROSS_COMPILE` | (empty) | Toolchain prefix |
| `DEBUG` | 0 | Enable debug symbols (0=release, 1=debug) |
| `PREEMPT_RT` | 1 | Enable PREEMPT_RT features |
| `PREFIX` | `/usr/local` | Installation prefix |

## Installation

### Install to /usr/local/bin

```bash
sudo make install
```

### Install to Custom Location

```bash
make install PREFIX=/opt/xilinx
```

### Uninstall

```bash
sudo make uninstall
```

## Prerequisites

### Linux Kernel Configuration

Ensure your Linux kernel has PREEMPT_RT patches applied and configured:

```
CONFIG_PREEMPT_RT=y
CONFIG_HIGH_RES_TIMERS=y
CONFIG_NO_HZ_FULL=y
```

### R5 Firmware Setup

1. Load R5 firmware on both cores:

```bash
# R5_0
echo openamp_matrix_multiply_r5_0.elf > /sys/class/remoteproc/remoteproc0/firmware
echo start > /sys/class/remoteproc/remoteproc0/state

# R5_1
echo openamp_matrix_multiply_r5_1.elf > /sys/class/remoteproc/remoteproc1/firmware
echo start > /sys/class/remoteproc/remoteproc1/state
```

2. Verify RPMsg devices are created:

```bash
ls /dev/rpmsg_ctrl*
# Expected output: /dev/rpmsg_ctrl0 /dev/rpmsg_ctrl1
```

### System Configuration

#### Real-Time Limits

To run without `sudo`, configure rtprio limits in `/etc/security/limits.conf`:

```
your_username    -    rtprio    99
your_username    -    memlock   unlimited
```

Log out and back in for changes to take effect.

#### CPU Isolation (Optional)

For best real-time performance, isolate CPU core 1 by adding to kernel command line:

```
isolcpus=1 nohz_full=1 rcu_nocbs=1
```

## Usage

### Basic Usage

```bash
./rpmsg_matrix_client
```

### With sudo (if rtprio limits not configured)

```bash
sudo ./rpmsg_matrix_client
```

### Sample Output

```
============================================
RPMsg Matrix Multiply Client - Dual R5 Demo
PREEMPT_RT Features Enabled
============================================

Setting up real-time features...
Thread pinned to CPU 1
Real-time priority set to 80 (SCHED_FIFO)
Memory locked to prevent page faults

Creating RPMsg endpoints...
Created endpoint: rpmsg-openamp-demo-channel-r5-0 -> /dev/rpmsg0
Created endpoint: rpmsg-openamp-demo-channel-r5-1 -> /dev/rpmsg1

Setting up high-resolution timer...
High-resolution timer started: 10 ms interval

Running... Press Ctrl+C to stop
Statistics will be printed every 1 seconds

===== Performance Statistics =====
Total Requests:  100
Total Responses: 100
Errors:          0

R5_0 Statistics:
  Requests:      50
  Avg Latency:   245.32 us
  Min Latency:   198.45 us
  Max Latency:   312.67 us

R5_1 Statistics:
  Requests:      50
  Avg Latency:   243.89 us
  Min Latency:   201.23 us
  Max Latency:   298.54 us
==================================
```

## Configuration

### Timer Interval

Modify `TIMER_INTERVAL_MS` in `rpmsg_matrix_client.c`:

```c
#define TIMER_INTERVAL_MS       10  /* Change to desired interval */
```

### CPU Affinity

Change target CPU in `rpmsg_matrix_client.c`:

```c
#define TARGET_CPU              1   /* Change to 0, 2, or 3 */
```

### Real-Time Priority

Adjust RT priority (1-99, higher = more priority):

```c
#define RT_PRIORITY             80  /* Valid range: 1-99 */
```

### Statistics Interval

Modify how often statistics are printed:

```c
#define STATS_INTERVAL          100 /* Print every N timer ticks */
```

## Shutdown

### Graceful Shutdown

Press `Ctrl+C` or send SIGINT/SIGTERM:

```bash
killall -SIGINT rpmsg_matrix_client
```

The application will:
1. Stop the timer
2. Send shutdown messages to both R5 cores
3. Close RPMsg endpoints
4. Print final statistics

## Performance Tuning

### Maximize Throughput

1. **Reduce Timer Interval**: Lower `TIMER_INTERVAL_MS` (e.g., 5ms or 1ms)
2. **Increase RT Priority**: Set `RT_PRIORITY` to 90-99
3. **Isolate CPU**: Use `isolcpus` kernel parameter
4. **Disable Power Management**: Set CPU governor to `performance`

```bash
echo performance | sudo tee /sys/devices/system/cpu/cpu1/cpufreq/scaling_governor
```

### Minimize Latency Jitter

1. **Enable CPU Isolation**: `isolcpus=1`
2. **Disable IRQ Balancing**: `irqaffinity=0,2,3`
3. **Use NOHZ_FULL**: `nohz_full=1`
4. **Disable SMIs**: Platform-specific BIOS/UEFI settings

## Troubleshooting

### Error: Failed to open /dev/rpmsg_ctrl0

**Cause**: R5 firmware not loaded or remoteproc not started

**Solution**:
```bash
# Check remoteproc status
cat /sys/class/remoteproc/remoteproc0/state
# Should show "running", not "offline"

# If offline, load firmware
echo start > /sys/class/remoteproc/remoteproc0/state
```

### Error: Failed to set SCHED_FIFO priority

**Cause**: Insufficient permissions or rtprio limits

**Solution**:
```bash
# Option 1: Run with sudo
sudo ./rpmsg_matrix_client

# Option 2: Configure limits in /etc/security/limits.conf
your_username    -    rtprio    99
```

### Error: Failed to set CPU affinity

**Cause**: Invalid CPU number or CPU offline

**Solution**:
```bash
# Check available CPUs
cat /sys/devices/system/cpu/online
# Example output: 0-3

# Ensure target CPU is online
echo 1 | sudo tee /sys/devices/system/cpu/cpu1/online
```

### High Latency or Jitter

**Possible Causes**:
- Page faults (memory not locked)
- CPU frequency scaling
- IRQ interference
- Non-isolated CPU

**Solutions**:
```bash
# Lock memory (should be automatic in app)
ulimit -l unlimited

# Set performance governor
echo performance | sudo tee /sys/devices/system/cpu/cpu*/cpufreq/scaling_governor

# Check IRQ affinity
cat /proc/interrupts
# Move IRQs away from CPU 1 if needed
echo 0,2,3 | sudo tee /proc/irq/*/smp_affinity_list
```

### Missing Responses

**Cause**: R5 firmware crashed or buffer overflow

**Solution**:
```bash
# Check R5 trace logs
cat /sys/kernel/debug/remoteproc/remoteproc0/trace0
cat /sys/kernel/debug/remoteproc/remoteproc1/trace0

# Restart R5 cores if needed
echo stop > /sys/class/remoteproc/remoteproc0/state
echo start > /sys/class/remoteproc/remoteproc0/state
```

## Advanced Usage

### Stress Testing

Run with reduced interval for maximum throughput:

```c
#define TIMER_INTERVAL_MS       1   /* 1ms = 1000 req/sec */
```

### Monitoring System Impact

```bash
# Monitor CPU usage
top -p $(pgrep rpmsg_matrix)

# Monitor context switches
pidstat -w -p $(pgrep rpmsg_matrix) 1

# Monitor scheduling latency
cyclictest -p 80 -a 1 -t 1 -n -m
```

### Integration with systemd

Create `/etc/systemd/system/rpmsg-matrix-client.service`:

```ini
[Unit]
Description=RPMsg Matrix Multiply Client
After=remoteproc.target

[Service]
Type=simple
ExecStart=/usr/local/bin/rpmsg_matrix_client
Restart=on-failure
RestartSec=5s
# Real-time capabilities
Nice=-20
LimitRTPRIO=99
LimitMEMLOCK=infinity

[Install]
WantedBy=multi-user.target
```

Enable and start:

```bash
sudo systemctl daemon-reload
sudo systemctl enable rpmsg-matrix-client.service
sudo systemctl start rpmsg-matrix-client.service
```

## Performance Expectations

### Typical Latency (ZynqMP)

| Configuration | Avg Latency | Min Latency | Max Latency |
|--------------|-------------|-------------|-------------|
| Standard Linux | ~500 us | ~300 us | ~2 ms |
| PREEMPT_RT | ~250 us | ~200 us | ~400 us |
| PREEMPT_RT + Isolated CPU | ~230 us | ~195 us | ~300 us |

### Throughput

- **10ms interval**: ~100 requests/sec to each core (200 total)
- **1ms interval**: ~1000 requests/sec to each core (2000 total)

## Code Structure

```
rpmsg_matrix_client.c
├── Configuration (#defines)
├── Data Structures
│   ├── matrix_t (matches R5 firmware)
│   ├── rpmsg_endpoint_t (per-core state)
│   └── Global state
├── Utility Functions
│   ├── timespec_diff_ns() - Latency calculation
│   └── print_statistics() - Performance reporting
├── Matrix Generation
│   └── generate_test_matrices() - Test data
├── RPMsg Management
│   ├── create_rpmsg_endpoint() - Setup communication
│   └── destroy_rpmsg_endpoint() - Cleanup
├── Send/Receive
│   ├── send_matrix_request() - Non-blocking send
│   └── receive_matrix_result() - Non-blocking receive
├── Timer Handler
│   └── timer_handler() - 10ms periodic callback
├── Real-Time Setup
│   ├── setup_realtime() - CPU affinity + SCHED_FIFO
│   └── setup_timer() - High-resolution timer
└── Main
    └── Initialization and main loop
```

## Contributing

When modifying the client:

1. Maintain compatibility with R5 firmware `matrix_t` structure
2. Keep real-time constraints in mind (no blocking calls in timer handler)
3. Test on actual PREEMPT_RT kernel
4. Update statistics when adding features

## License

SPDX-License-Identifier: BSD-3-Clause

Copyright (c) 2024 Advanced Micro Devices, Inc. All Rights Reserved.

## References

- [Linux PREEMPT_RT Wiki](https://wiki.linuxfoundation.org/realtime/start)
- [POSIX High-Resolution Timers](https://man7.org/linux/man-pages/man2/timer_create.2.html)
- [RPMsg Linux Documentation](https://www.kernel.org/doc/Documentation/rpmsg.txt)
- [Real-Time Linux Best Practices](https://wiki.linuxfoundation.org/realtime/documentation/howto/applications/application_development)
