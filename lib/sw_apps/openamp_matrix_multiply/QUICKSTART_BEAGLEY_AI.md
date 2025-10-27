# Quick Start Guide: BeagleY-AI Dual R5F Matrix Multiply

## 5-Minute Setup

This guide gets you running the OpenAMP matrix multiply demo on **both Cortex-R5F cores** of your BeagleY-AI.

## Prerequisites

- BeagleY-AI board with Linux running on A53 cores
- ARM cross-compiler for R5F (`arm-none-eabi-gcc` or `arm-linux-gnueabihf-gcc`)
- Serial console access to BeagleY-AI

## Step 1: Build Firmware (On Development Machine)

```bash
cd embeddedsw/lib/sw_apps/openamp_matrix_multiply

# Build for AM67A R5F (baremetal)
make PROC=ti_am67a_r5f OS=standalone

# Output: openamp_matrix_multiply.elf
```

## Step 2: Configure Linux Device Tree (One-Time Setup)

Edit your BeagleY-AI device tree to enable **split mode** (dual independent cores):

```dts
&mcu_r5fss0 {
    ti,cluster-mode = <0>; /* 0 = split mode, 1 = lockstep */
};
```

Rebuild and flash the device tree, then reboot.

## Step 3: Deploy Firmware

```bash
# Copy firmware to BeagleY-AI
scp openamp_matrix_multiply.elf root@192.168.7.2:/lib/firmware/

# SSH into BeagleY-AI
ssh root@192.168.7.2
```

## Step 4: Load Firmware on Both Cores

```bash
# Core 0
echo "openamp_matrix_multiply.elf" > /sys/class/remoteproc/remoteproc0/firmware
echo start > /sys/class/remoteproc/remoteproc0/state

# Core 1
echo "openamp_matrix_multiply.elf" > /sys/class/remoteproc/remoteproc1/firmware
echo start > /sys/class/remoteproc/remoteproc1/state

# Verify both are running
cat /sys/class/remoteproc/remoteproc0/state  # Should show "running"
cat /sys/class/remoteproc/remoteproc1/state  # Should show "running"
```

## Step 5: Test Communication

Check that RPMsg channels are created:

```bash
ls -l /dev/rpmsg*
# Should see: /dev/rpmsg0, /dev/rpmsg1 (one per core)

# View debug logs from R5F cores
cat /sys/kernel/debug/remoteproc/remoteproc0/trace0
cat /sys/kernel/debug/remoteproc/remoteproc1/trace0
```

## Step 6: Send Test Data

Create a simple test (save as `test.c`):

```c
#include <stdio.h>
#include <fcntl.h>
#include <unistd.h>
#include <string.h>

#define MAX_SIZE 6

typedef struct {
    unsigned int size;
    unsigned int elements[MAX_SIZE][MAX_SIZE];
} matrix;

int main(int argc, char *argv[]) {
    int fd;
    matrix mat_a = {.size = 3};
    matrix mat_b = {.size = 3};
    matrix result;
    char *device = (argc > 1) ? argv[1] : "/dev/rpmsg0";

    // Initialize test matrices
    for (int i = 0; i < 3; i++) {
        for (int j = 0; j < 3; j++) {
            mat_a.elements[i][j] = i + 1;
            mat_b.elements[i][j] = j + 1;
        }
    }

    fd = open(device, O_RDWR);
    if (fd < 0) {
        perror("Failed to open rpmsg device");
        return 1;
    }

    // Send two matrices
    write(fd, &mat_a, sizeof(matrix));
    write(fd, &mat_b, sizeof(matrix));

    // Receive result
    if (read(fd, &result, sizeof(matrix)) > 0) {
        printf("Result from %s (%dx%d):\n", device, result.size, result.size);
        for (int i = 0; i < result.size; i++) {
            for (int j = 0; j < result.size; j++) {
                printf("%4u ", result.elements[i][j]);
            }
            printf("\n");
        }
    }

    close(fd);
    return 0;
}
```

Compile and test both cores:

```bash
gcc -o test test.c

# Test Core 0
./test /dev/rpmsg0

# Test Core 1
./test /dev/rpmsg1
```

## Expected Output

```
Result from /dev/rpmsg0 (3x3):
   6   12   18
   6   12   18
   6   12   18
```

## Troubleshooting

### Firmware won't load
```bash
# Check device tree configuration
cat /sys/firmware/devicetree/base/mcu_r5fss0/ti,cluster-mode
# Should output: <00> (for split mode)

# Check memory regions
dmesg | grep remoteproc
# Look for carveout memory allocation
```

### No /dev/rpmsg* devices
```bash
# Check if firmware is running
cat /sys/class/remoteproc/remoteproc0/state

# View R5F logs
cat /sys/kernel/debug/remoteproc/remoteproc0/trace0

# Check kernel modules
lsmod | grep rpmsg
# Should see: rpmsg_char, rpmsg_core
```

### Communication timeout
```bash
# Verify shared memory addresses match
# Check firmware build used correct SHARED_MEM_PA

# Restart firmware
echo stop > /sys/class/remoteproc/remoteproc0/state
echo start > /sys/class/remoteproc/remoteproc0/state
```

## Performance Test

Run parallel matrix operations on both cores:

```bash
# Send work to both cores simultaneously
./test /dev/rpmsg0 & ./test /dev/rpmsg1 &
wait

# Monitor performance
time for i in {1..100}; do ./test /dev/rpmsg0 > /dev/null; done
```

## Next Steps

1. **Optimize workload distribution:** Split large matrices across both cores
2. **Add error handling:** Implement timeout and retry logic
3. **Profile performance:** Use perf tools to analyze IPC overhead
4. **Scale up:** Test with larger matrices (up to 6x6 supported)

## Quick Reference

| Command | Purpose |
|---------|---------|
| `cat /sys/class/remoteproc/*/state` | Check R5F status |
| `cat /sys/kernel/debug/remoteproc/*/trace0` | View R5F logs |
| `ls /dev/rpmsg*` | List RPMsg devices |
| `echo stop > /sys/class/remoteproc/*/state` | Stop R5F core |
| `dmesg \| grep -i remoteproc` | View kernel remoteproc logs |

## Files Created

```
embeddedsw/lib/sw_apps/openamp_matrix_multiply/
├── src/machine/ti_am67a_r5f/          # Platform layer
│   ├── platform_info.h
│   ├── platform_info.c
│   ├── ti_am67a_r5f_a53_rproc.c
│   ├── rsc_table.h
│   └── rsc_table.c
├── src/system/generic/machine/ti_am67a_r5f/
│   └── helper.c                        # Baremetal init
├── src/system/freertos/machine/ti_am67a_r5f/
│   └── helper.c                        # FreeRTOS init
├── data/openamp_matrix_multiply.yaml   # Updated config
├── README_BEAGLEY_AI.md               # Full documentation
├── REFACTORING_SUMMARY.md             # Technical details
└── QUICKSTART_BEAGLEY_AI.md           # This file
```

## Support

- **Documentation:** [README_BEAGLEY_AI.md](README_BEAGLEY_AI.md)
- **Technical Details:** [REFACTORING_SUMMARY.md](REFACTORING_SUMMARY.md)
- **BeagleBoard Forums:** https://forum.beagleboard.org/
- **TI E2E Forums:** https://e2e.ti.com/

---

**You're now running matrix multiplication on dual Cortex-R5F cores!** 🎉
