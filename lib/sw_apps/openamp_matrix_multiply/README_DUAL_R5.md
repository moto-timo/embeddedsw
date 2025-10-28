# OpenAMP Matrix Multiply - Dual R5 Support

## Overview

This application has been refactored to support running on both Cortex-R5 cores of a Xilinx ZynqMP processor simultaneously. Both R5_0 and R5_1 can independently communicate with the A53 host running Linux, enabling parallel processing of matrix multiplication requests.

## Architecture

### Independent Parallel Processing (Option 1)

The implementation uses an **independent parallel processing** architecture:

- **R5_0** and **R5_1** run identical code with core-specific configurations
- Each core independently communicates with the A53 host via RPMsg
- Each core handles separate matrix multiply requests in parallel
- No inter-core dependencies for maximum reliability

### Communication Flow

```text
         Linux Host (A53)
              |
              +------ RPMsg ------+
              |                   |
         R5_0 Core           R5_1 Core
    (Service: r5-0)      (Service: r5-1)
              |                   |
    Matrix Multiply      Matrix Multiply
    (Independent)        (Independent)
```

## Key Modifications

### 1. Core-Specific Configuration

#### IPI Channel Masks ([platform_info.h:64-95](lib/sw_apps/openamp_matrix_multiply/src/machine/zynqmp_r5/platform_info.h#L64-L95))

- **R5_0**: IPI Channel Mask `0x01000000`
- **R5_1**: IPI Channel Mask `0x02000000`

#### Shared Memory Layout

- **R5_0**: `0x3ED40000 - 0x3EE40000` (1MB)
- **R5_1**: `0x3EF40000 - 0x3F040000` (1MB)

Each core has its own dedicated shared memory region for RPMsg communication with the A53 host.

### 2. RPMsg Service Names ([matrix_multiply.h:8-13](lib/sw_apps/openamp_matrix_multiply/src/system/freertos/matrix_multiply.h#L8-L13))

- **R5_0**: `"rpmsg-openamp-demo-channel-r5-0"`
- **R5_1**: `"rpmsg-openamp-demo-channel-r5-1"`

The host can connect to either core by using the appropriate service name.

### 3. Resource Table Trace Buffers ([rsc_table.c:66-76](lib/sw_apps/openamp_matrix_multiply/src/machine/zynqmp_r5/rsc_table.c#L66-L76))

- **R5_0**: `"r5_0_trace"`
- **R5_1**: `"r5_1_trace"`

Separate trace buffers allow independent debugging via debugfs on the Linux host.

### 4. Core Identification Logging

Both the FreeRTOS and standalone versions now print core identification at startup:

```text
========================================
OpenAMP Matrix Multiply - Core 0
RPMsg Service: rpmsg-openamp-demo-channel-r5-0
========================================
```

## Building for Dual R5 Cores

### Requirements

1. **ZynqMP Platform** with dual R5 cores in split mode (not lockstep)
2. **Vitis/SDK** build environment
3. **OpenAMP and libmetal** libraries

### Build Process

The same source code is used for both cores. The `XPAR_CPU_ID` macro automatically selects the correct configuration:

#### For R5_0

```bash
# Build with XPAR_CPU_ID=0 (usually set automatically by build system)
# The application will use:
#   - Shared memory: 0x3ED40000
#   - IPI mask: 0x01000000
#   - Service name: rpmsg-openamp-demo-channel-r5-0
```

#### For R5_1

```bash
# Build with XPAR_CPU_ID=1 (usually set automatically by build system)
# The application will use:
#   - Shared memory: 0x3EF40000
#   - IPI mask: 0x02000000
#   - Service name: rpmsg-openamp-demo-channel-r5-1
```

### Vitis Configuration

1. Create two application projects in Vitis:
   - `openamp_matrix_multiply_r5_0` targeting `psu_cortexr5_0`
   - `openamp_matrix_multiply_r5_1` targeting `psu_cortexr5_1`

2. Both applications share the same source code

3. The build system automatically sets `XPAR_CPU_ID` based on the target processor

## Linux Host Setup

### Loading Firmware

Load the compiled ELF files onto the respective R5 cores:

```bash
# For R5_0
echo openamp_matrix_multiply_r5_0.elf > /sys/class/remoteproc/remoteproc0/firmware
echo start > /sys/class/remoteproc/remoteproc0/state

# For R5_1
echo openamp_matrix_multiply_r5_1.elf > /sys/class/remoteproc/remoteproc1/firmware
echo start > /sys/class/remoteproc/remoteproc1/state
```

### Verifying Communication

Check that both RPMsg endpoints are created:

```bash
ls /dev/rpmsg_ctrl*
# Should show: /dev/rpmsg_ctrl0 and /dev/rpmsg_ctrl1

# Check trace buffers
cat /sys/kernel/debug/remoteproc/remoteproc0/trace0
cat /sys/kernel/debug/remoteproc/remoteproc1/trace0
```

### Sending Requests

The Linux host can send matrix multiply requests to either core:

```c
// Connect to R5_0
rpmsg_create_ept(fd, "rpmsg-openamp-demo-channel-r5-0");

// Or connect to R5_1
rpmsg_create_ept(fd, "rpmsg-openamp-demo-channel-r5-1");
```

## Memory Map

```text
ZynqMP Memory Layout:

DDR Region (R5 Accessible):
├─ 0x3ED00000 - 0x3ED20000: R5_0 Code/Data
│  └─ 0x3ED20000: R5_0 Resource Table
├─ 0x3ED40000 - 0x3EE40000: R5_0 Shared Memory (RPMsg)
├─ 0x3EE40000 - 0x3EF00000: Available for expansion
├─ 0x3EF00000 - 0x3EF20000: R5_1 Code/Data (if placed here)
│  └─ 0x3EF20000: R5_1 Resource Table (if placed here)
└─ 0x3EF40000 - 0x3F040000: R5_1 Shared Memory (RPMsg)

TCM (Core-Specific):
├─ R5_0 TCM: 0x00000000 - 0x0001FFFF (128KB, local to R5_0)
└─ R5_1 TCM: 0x00000000 - 0x0001FFFF (128KB, local to R5_1)
```

## Performance Considerations

### Parallel Processing Benefits

- **2x throughput**: Both cores can process matrix multiply requests simultaneously
- **Independent operation**: No inter-core synchronization overhead
- **Load balancing**: Host can distribute work across both cores

### Limitations

- Each core processes complete matrices independently
- Single large matrix cannot be split across cores (in this Option 1 implementation)
- Maximum matrix size per request: 6x6 (as per original design)

## Debugging

### Core-Specific Debugging

Each core can be debugged independently:

```bash
# R5_0 UART output (if separate UARTs configured)
cat /dev/ttyPS0

# R5_1 UART output (if separate UARTs configured)
cat /dev/ttyPS1

# Trace buffers via debugfs
cat /sys/kernel/debug/remoteproc/remoteproc0/trace0  # r5_0_trace
cat /sys/kernel/debug/remoteproc/remoteproc1/trace0  # r5_1_trace
```

### Common Issues

#### Issue: Only one core responds

**Solution**: Check that both cores are started and using different IPI masks

#### Issue: IPI conflicts

**Solution**: Verify XPAR_CPU_ID is correctly set during build

#### Issue: Shared memory corruption

**Solution**: Ensure each core uses its designated memory region

## Testing

### Basic Functionality Test

1. Start both R5 cores with the application
2. From Linux host, send a matrix multiply request to R5_0
3. Send another request to R5_1
4. Verify both cores respond correctly with their results
5. Send multiple parallel requests to test concurrent operation

### Linux Host Application (PREEMPT_RT)

A complete Linux userspace client application is provided in the [linux_host/](linux_host/) directory. This application demonstrates high-performance parallel processing with real-time features:

**Key Features:**

- High-resolution timer with 10ms interval
- CPU affinity pinned to Cortex-A53 core 1
- SCHED_FIFO real-time scheduling
- Round-robin distribution to both R5 cores
- Performance statistics and latency measurements

**Quick Start:**

```bash
# Build the client
cd linux_host
make

# Run (requires R5 cores already loaded and started)
sudo ./rpmsg_matrix_client
```

**Sample Output:**

```text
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

See [linux_host/README.md](linux_host/README.md) for detailed documentation, including:

- Building and cross-compilation
- Real-time configuration
- Performance tuning
- Troubleshooting
- Advanced usage examples

## Future Enhancements

### Option 2: Cooperative Work Distribution

For applications requiring true parallel computation on single large matrices, consider implementing:

1. **Inter-core communication**: Add RPMsg channel between R5_0 and R5_1
2. **Work partitioning**: Split matrix rows/columns across cores
3. **Result aggregation**: Combine partial results from both cores

### Option 3: Dynamic Load Balancing

Implement work stealing or dynamic task assignment:

1. **Shared work queue**: Place requests in shared memory
2. **Core coordination**: Simple lock-free queue for task distribution
3. **Adaptive scheduling**: Balance load based on core availability

## References

- [OpenAMP Documentation](https://www.openampproject.org/)
- [ZynqMP Technical Reference Manual](https://www.xilinx.com/support/documentation/user_guides/ug1085-zynq-ultrascale-trm.pdf)
- [RPMsg Protocol Specification](https://www.kernel.org/doc/Documentation/rpmsg.txt)

## License

SPDX-License-Identifier: BSD-3-Clause

Copyright (c) 2024 Advanced Micro Devices, Inc. All Rights Reserved.
