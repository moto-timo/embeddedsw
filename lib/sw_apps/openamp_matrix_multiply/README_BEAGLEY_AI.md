# OpenAMP Matrix Multiply for BeagleY-AI (TI AM67A)

## Overview

This document describes how to use the OpenAMP matrix multiplication demo on the BeagleY-AI board, which features the Texas Instruments AM67A (J722S family) processor.

The AM67A has:
- **4x Cortex-A53 cores** @ 1.4GHz (running Linux)
- **2x Cortex-R5F cores** @ 800MHz (MCU domain - running this firmware)
- **Mailbox subsystem** for inter-processor communication
- **Shared DDR memory** for data exchange

## Architecture

```
┌─────────────────────────────────────────────────────────────┐
│                    BeagleY-AI (AM67A)                       │
│                                                             │
│  ┌──────────────────┐         ┌────────────────────────┐  │
│  │  Cortex-A53      │         │   Cortex-R5F Core 0    │  │
│  │  (Linux Host)    │◄───────►│   Matrix Multiply App  │  │
│  │                  │ Mailbox │   (This Firmware)      │  │
│  │  - remoteproc    │   +     │                        │  │
│  │  - rpmsg         │ Shared  │   OpenAMP Remote       │  │
│  │  - virtio        │ Memory  │   VirtIO RPMsg         │  │
│  └──────────────────┘         └────────────────────────┘  │
│                                                             │
│                               ┌────────────────────────┐  │
│                               │   Cortex-R5F Core 1    │  │
│                               │   Matrix Multiply App  │  │
│                               │   (Optional Instance)  │  │
│                               └────────────────────────┘  │
└─────────────────────────────────────────────────────────────┘
```

## Dual-Core R5F Modes

The AM67A R5F subsystem supports two operational modes:

### 1. **Lockstep Mode** (Safety-Critical)
- Both R5F cores execute the **same code** simultaneously
- Hardware compares outputs for error detection
- Used for functional safety (automotive, industrial)
- Appears as **single remoteproc** to Linux
- **Not recommended** for this demo (lower performance)

### 2. **Split Mode** (Independent Cores) ⭐ **Recommended**
- Each R5F core runs **independently**
- Can run different applications or same app on different data
- Appears as **two separate remoteprocs** to Linux
- **Better performance** for parallel workloads like matrix multiplication

## Building for BeagleY-AI

### Prerequisites
1. Xilinx/AMD Vitis or Embedded Software Development Kit
2. ARM GCC toolchain for Cortex-R5F
3. OpenAMP and libmetal libraries (included in embeddedsw)

### Build Steps

1. **Configure for TI AM67A processor:**
   ```bash
   cd lib/sw_apps/openamp_matrix_multiply
   # Select processor: ti_am67a_r5f
   # Select OS: standalone or freertos10_xilinx
   ```

2. **Build the application:**
   ```bash
   # For standalone (baremetal)
   make PROC=ti_am67a_r5f OS=standalone

   # For FreeRTOS
   make PROC=ti_am67a_r5f OS=freertos10_xilinx
   ```

3. **Output:**
   - ELF file: `openamp_matrix_multiply.elf`
   - Contains `.resource_table` section for Linux remoteproc

## Linux Device Tree Configuration

To use both R5F cores in **split mode**, configure the Linux device tree:

### Device Tree Changes

```dts
/* AM67A R5F remoteproc nodes for split mode */

/* Reserve memory for R5F firmware and communication */
reserved-memory {
    #address-cells = <2>;
    #size-cells = <2>;

    /* R5F Core 0 carveout */
    mcu_r5fss0_core0_dma_memory: r5f-dma-memory@9c800000 {
        compatible = "shared-dma-pool";
        reg = <0x00 0x9c800000 0x00 0x01800000>; /* 24MB */
        no-map;
    };

    mcu_r5fss0_core0_memory: r5f-memory@9ca00000 {
        compatible = "shared-dma-pool";
        reg = <0x00 0x9ca00000 0x00 0x00f00000>; /* 15MB */
        no-map;
    };

    /* R5F Core 1 carveout */
    mcu_r5fss0_core1_dma_memory: r5f-dma-memory@9e000000 {
        compatible = "shared-dma-pool";
        reg = <0x00 0x9e000000 0x00 0x01800000>; /* 24MB */
        no-map;
    };

    mcu_r5fss0_core1_memory: r5f-memory@9e200000 {
        compatible = "shared-dma-pool";
        reg = <0x00 0x9e200000 0x00 0x00f00000>; /* 15MB */
        no-map;
    };
};

/* R5F subsystem - SPLIT MODE configuration */
&mcu_r5fss0 {
    ti,cluster-mode = <0>; /* 0 = split mode, 1 = lockstep */
};

/* R5F Core 0 */
&mcu_r5fss0_core0 {
    firmware-name = "openamp_matrix_multiply_core0.elf";
    memory-region = <&mcu_r5fss0_core0_dma_memory>,
                    <&mcu_r5fss0_core0_memory>;
    mboxes = <&mailbox0_cluster0 &mbox_mcu_r5fss0_core0>;
};

/* R5F Core 1 */
&mcu_r5fss0_core1 {
    firmware-name = "openamp_matrix_multiply_core1.elf";
    memory-region = <&mcu_r5fss0_core1_dma_memory>,
                    <&mcu_r5fss0_core1_memory>;
    mboxes = <&mailbox0_cluster0 &mbox_mcu_r5fss0_core1>;
};
```

### Key Configuration Parameters

| Parameter | Core 0 | Core 1 | Description |
|-----------|--------|--------|-------------|
| **Shared Memory Base** | 0x9C800000 | 0x9E000000 | RPMsg communication buffer |
| **Shared Memory Size** | 24MB | 24MB | DMA-capable memory region |
| **Firmware Memory** | 0x9CA00000 | 0x9E200000 | Code/data sections |
| **Mailbox** | mbox_mcu_r5fss0_core0 | mbox_mcu_r5fss0_core1 | IPC channel |

## Firmware Deployment

### Option 1: Linux remoteproc (Recommended)

1. **Copy firmware to Linux:**
   ```bash
   scp openamp_matrix_multiply.elf root@beagley-ai:/lib/firmware/
   ```

2. **Load firmware on Core 0:**
   ```bash
   # Find remoteproc device for Core 0
   ls /sys/class/remoteproc/
   # Usually remoteproc0 for Core 0, remoteproc1 for Core 1

   # Load firmware
   echo "openamp_matrix_multiply.elf" > /sys/class/remoteproc/remoteproc0/firmware
   echo start > /sys/class/remoteproc/remoteproc0/state
   ```

3. **Load firmware on Core 1 (optional):**
   ```bash
   echo "openamp_matrix_multiply.elf" > /sys/class/remoteproc/remoteproc1/firmware
   echo start > /sys/class/remoteproc/remoteproc1/state
   ```

4. **Check status:**
   ```bash
   cat /sys/class/remoteproc/remoteproc0/state  # Should show "running"
   dmesg | grep remoteproc
   ```

### Option 2: U-Boot SPL (Boot-time Loading)

For loading firmware before Linux boots:

```c
// In U-Boot binman device tree
&binman {
    ti-spl {
        ti-board-config {
            core-opts = <2>;  // 2 = split mode, 0 = lockstep
        };
    };
};
```

## Testing the Application

### Linux Test Application

Create a test app to send matrices to R5F cores:

```c
// test_matrix_multiply.c
#include <stdio.h>
#include <fcntl.h>
#include <unistd.h>
#include <string.h>

#define MAX_SIZE 6
#define RPMSG_DEV "/dev/rpmsg_ctrl0"  // Adjust based on your system

typedef struct {
    unsigned int size;
    unsigned int elements[MAX_SIZE][MAX_SIZE];
} matrix;

int main() {
    int fd;
    matrix mat_a = {.size = 3};
    matrix mat_b = {.size = 3};
    matrix mat_result;
    char buf[sizeof(matrix) * 2];

    // Initialize matrices
    for (int i = 0; i < 3; i++) {
        for (int j = 0; j < 3; j++) {
            mat_a.elements[i][j] = i + j;
            mat_b.elements[i][j] = i * j;
        }
    }

    // Open RPMsg endpoint
    fd = open("/dev/rpmsg0", O_RDWR);
    if (fd < 0) {
        perror("Failed to open rpmsg device");
        return 1;
    }

    // Send matrices
    memcpy(buf, &mat_a, sizeof(matrix));
    memcpy(buf + sizeof(matrix), &mat_b, sizeof(matrix));
    write(fd, buf, sizeof(matrix) * 2);

    // Receive result
    read(fd, &mat_result, sizeof(matrix));

    printf("Result matrix (%dx%d):\n", mat_result.size, mat_result.size);
    for (int i = 0; i < mat_result.size; i++) {
        for (int j = 0; j < mat_result.size; j++) {
            printf("%4u ", mat_result.elements[i][j]);
        }
        printf("\n");
    }

    close(fd);
    return 0;
}
```

Compile and run:
```bash
gcc -o test_matrix_multiply test_matrix_multiply.c
./test_matrix_multiply
```

## Debugging

### View R5F Logs (Trace Buffer)

The R5F firmware logs to a trace buffer visible via Linux debugfs:

```bash
# Core 0 logs
cat /sys/kernel/debug/remoteproc/remoteproc0/trace0

# Core 1 logs
cat /sys/kernel/debug/remoteproc/remoteproc1/trace0

# Monitor live logs
tail -f /sys/kernel/debug/remoteproc/remoteproc0/trace0
```

### Check RPMsg Endpoints

```bash
# List available rpmsg devices
ls -l /dev/rpmsg*

# View endpoint info
cat /sys/kernel/debug/rpmsg_endpoints
```

### Common Issues

1. **Firmware fails to load:**
   - Check device tree memory regions don't overlap
   - Verify ELF contains `.resource_table` section: `readelf -S openamp_matrix_multiply.elf | grep resource`
   - Check dmesg for remoteproc errors

2. **No RPMsg device appears:**
   - Firmware may not have started
   - Check mailbox configuration in device tree
   - Verify R5F code creates RPMsg endpoint

3. **Communication timeout:**
   - Verify shared memory addresses match between firmware and device tree
   - Check cache coherency settings
   - Ensure mailbox interrupts are properly routed

## Performance Optimization

### Dual-Core Parallel Processing

To leverage both R5F cores, you can:

1. **Data Parallelism:** Split large matrix computations across both cores
2. **Pipeline:** Core 0 does computation while Core 1 handles I/O
3. **Independent Tasks:** Each core processes different matrix pairs

Example workflow for parallel processing:
```
Linux App → splits matrices → Core 0 (half) + Core 1 (half) → merge results
```

### Memory Considerations

- Use **non-cached shared memory** for RPMsg buffers (NORM_NSHARED_NCACHE)
- R5F has **64KB TCM** (Tightly Coupled Memory) - use for performance-critical code
- DDR access latency: ~100ns, TCM access: ~1 cycle

## Platform Differences: AM67A vs ZynqMP

| Feature | Xilinx ZynqMP | TI AM67A (BeagleY-AI) |
|---------|---------------|------------------------|
| **IPC Mechanism** | IPI (Inter-Processor Interrupt) | Mailbox clusters |
| **R5 Configuration** | Hardware fuses | Device tree `ti,cluster-mode` |
| **GIC** | GIC-400 | GIC-500 |
| **Shared Memory** | OCM + DDR | DDR only |
| **Boot Flow** | FSBL → PMUFW → Linux | R5 SPL → U-Boot → Linux |

## References

- [TI AM67A Technical Reference Manual](https://www.ti.com/product/AM67A)
- [TI Processor SDK Documentation](https://software-dl.ti.com/jacinto7/esd/processor-sdk-linux-am67a/)
- [OpenAMP Documentation](https://openampproject.github.io/)
- [BeagleY-AI Documentation](https://docs.beagle.cc/boards/beagley/ai/)
- [Linux remoteproc Framework](https://www.kernel.org/doc/Documentation/remoteproc.txt)

## License

This software is licensed under the BSD-3-Clause license. See source files for details.

## Contributing

For issues or improvements specific to BeagleY-AI support, please contribute to:
- [embeddedsw repository](https://github.com/Xilinx/embeddedsw)
- [BeagleBoard forums](https://forum.beagleboard.org/)
