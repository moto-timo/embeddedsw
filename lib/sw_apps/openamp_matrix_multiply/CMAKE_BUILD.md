# CMake Build System for OpenAMP Matrix Multiply

## Overview

This document describes how to build the OpenAMP Matrix Multiply application for ZynqMP Cortex-R5 cores using CMake.

## Prerequisites

### Required Tools

1. **CMake 3.15 or later**
   ```bash
   cmake --version
   ```

2. **ARM GCC Toolchain**
   - ARM GCC for bare-metal (arm-none-eabi)
   - Or Xilinx ARM toolchain

   ```bash
   arm-none-eabi-gcc --version
   ```

3. **Libraries**
   - OpenAMP (libopen_amp)
   - LibMetal (libmetal)
   - FreeRTOS (optional, for FreeRTOS builds)

### Installing ARM GCC Toolchain

#### Ubuntu/Debian
```bash
sudo apt-get install gcc-arm-none-eabi
```

#### Fedora/RHEL
```bash
sudo dnf install arm-none-eabi-gcc-cs arm-none-eabi-newlib
```

#### Manual Installation
Download from [ARM Developer](https://developer.arm.com/tools-and-software/open-source-software/developer-tools/gnu-toolchain/gnu-rm):
```bash
wget https://developer.arm.com/-/media/Files/downloads/gnu-rm/10.3-2021.10/gcc-arm-none-eabi-10.3-2021.10-x86_64-linux.tar.bz2
tar xjf gcc-arm-none-eabi-10.3-2021.10-x86_64-linux.tar.bz2
export PATH=$PATH:$PWD/gcc-arm-none-eabi-10.3-2021.10/bin
```

## Quick Start

### Using the Build Script (Recommended)

The easiest way to build is using the provided shell script:

```bash
cd lib/sw_apps/openamp_matrix_multiply

# Build both R5 cores with FreeRTOS (Release)
./build-r5.sh

# Build in debug mode
./build-r5.sh --debug

# Build standalone (baremetal) version
./build-r5.sh --standalone

# Build only R5_0
./build-r5.sh --r5-0-only

# Clean and rebuild
./build-r5.sh --clean

# Verbose output
./build-r5.sh --verbose
```

### Manual CMake Build

For more control, use CMake directly:

```bash
cd lib/sw_apps/openamp_matrix_multiply

# Create build directory
mkdir build && cd build

# Configure
cmake -DCMAKE_TOOLCHAIN_FILE=../cmake/toolchain-arm-none-eabi-r5.cmake \
      -DCMAKE_BUILD_TYPE=Release \
      ..

# Build
cmake --build . -j$(nproc)

# Output files are in build/bin/
ls -l bin/
```

## Build Options

### CMake Options

| Option | Default | Description |
|--------|---------|-------------|
| `BUILD_FREERTOS` | `ON` | Build with FreeRTOS |
| `BUILD_STANDALONE` | `OFF` | Build standalone (baremetal) |
| `BUILD_R5_0` | `ON` | Build for R5_0 core |
| `BUILD_R5_1` | `ON` | Build for R5_1 core |
| `PLATFORM` | `zynqmp_r5` | Target platform |
| `CMAKE_BUILD_TYPE` | `Release` | Build type (Debug/Release) |

### Example Configurations

#### Build only FreeRTOS for R5_0
```bash
cmake -DCMAKE_TOOLCHAIN_FILE=../cmake/toolchain-arm-none-eabi-r5.cmake \
      -DBUILD_R5_1=OFF \
      ..
```

#### Build only Standalone for R5_1
```bash
cmake -DCMAKE_TOOLCHAIN_FILE=../cmake/toolchain-arm-none-eabi-r5.cmake \
      -DBUILD_FREERTOS=OFF \
      -DBUILD_STANDALONE=ON \
      -DBUILD_R5_0=OFF \
      ..
```

#### Build all variants (4 targets)
```bash
cmake -DCMAKE_TOOLCHAIN_FILE=../cmake/toolchain-arm-none-eabi-r5.cmake \
      -DBUILD_FREERTOS=ON \
      -DBUILD_STANDALONE=ON \
      ..
```

#### Debug build
```bash
cmake -DCMAKE_TOOLCHAIN_FILE=../cmake/toolchain-arm-none-eabi-r5.cmake \
      -DCMAKE_BUILD_TYPE=Debug \
      ..
```

## Library Dependencies

### Setting Library Paths

Libraries can be specified via environment variables or CMake variables:

#### Environment Variables
```bash
export OPENAMP_ROOT=/path/to/openamp/install
export LIBMETAL_ROOT=/path/to/libmetal/install
export FREERTOS_ROOT=/path/to/freertos/install

cmake -DCMAKE_TOOLCHAIN_FILE=../cmake/toolchain-arm-none-eabi-r5.cmake ..
```

#### CMake Variables
```bash
cmake -DCMAKE_TOOLCHAIN_FILE=../cmake/toolchain-arm-none-eabi-r5.cmake \
      -DOpenAMP_ROOT=/path/to/openamp/install \
      -DLibMetal_ROOT=/path/to/libmetal/install \
      -DFreeRTOS_ROOT=/path/to/freertos/install \
      ..
```

### Yocto/PetaLinux SDK

If using Yocto/PetaLinux SDK:

```bash
source /path/to/sdk/environment-setup-cortexa72-cortexa53-xilinx-linux

# Libraries should be auto-detected from sysroot
cmake -DCMAKE_TOOLCHAIN_FILE=../cmake/toolchain-arm-none-eabi-r5.cmake ..
```

## Toolchain Configuration

### Using Different Toolchain

#### Via Environment Variable
```bash
export ARM_TOOLCHAIN_PREFIX=aarch64-none-elf-
cmake -DCMAKE_TOOLCHAIN_FILE=../cmake/toolchain-arm-none-eabi-r5.cmake ..
```

#### Via Build Script
```bash
./build-r5.sh --toolchain aarch64-none-elf-
```

### Custom Toolchain File

You can create your own toolchain file based on `cmake/toolchain-arm-none-eabi-r5.cmake`:

```bash
cmake -DCMAKE_TOOLCHAIN_FILE=/path/to/your/toolchain.cmake ..
```

## Build Targets

### Generated Executables

Each build configuration generates a target with the naming pattern:
```
openamp_matrix_multiply_<os>_r5_<core_id>
```

Examples:
- `openamp_matrix_multiply_freertos_r5_0` - FreeRTOS for R5_0
- `openamp_matrix_multiply_freertos_r5_1` - FreeRTOS for R5_1
- `openamp_matrix_multiply_standalone_r5_0` - Standalone for R5_0
- `openamp_matrix_multiply_standalone_r5_1` - Standalone for R5_1

### Output Files

For each target, the following files are generated in `build/bin/`:

| File | Description |
|------|-------------|
| `*.elf` | Executable ELF file (use for remoteproc) |
| `*.bin` | Raw binary image |
| `*.hex` | Intel HEX format |
| `*.map` | Linker map file (in build root) |

## Advanced Usage

### Specifying Linker Scripts

Custom linker scripts can be specified per core:

```bash
cmake -DCMAKE_TOOLCHAIN_FILE=../cmake/toolchain-arm-none-eabi-r5.cmake \
      -DLINKER_SCRIPT_0=/path/to/r5_0.ld \
      -DLINKER_SCRIPT_1=/path/to/r5_1.ld \
      ..
```

If not specified, default linker scripts from `src/system/<os>/machine/<platform>/lscript.ld` are used.

### Adding Custom Compiler Flags

```bash
cmake -DCMAKE_TOOLCHAIN_FILE=../cmake/toolchain-arm-none-eabi-r5.cmake \
      -DCMAKE_C_FLAGS="-DCUSTOM_DEFINE=1 -O3" \
      ..
```

### Building Specific Target

```bash
# Build only one specific target
cmake --build . --target openamp_matrix_multiply_freertos_r5_0
```

### Installation

```bash
# Install to default prefix (/usr/local)
sudo cmake --build . --target install

# Install to custom location
cmake -DCMAKE_INSTALL_PREFIX=/opt/xilinx ..
cmake --build .
sudo cmake --build . --target install
```

Installed files:
- `/usr/local/bin/openamp_matrix_multiply_*.elf`
- `/usr/local/bin/openamp_matrix_multiply_*.bin`
- `/usr/local/bin/openamp_matrix_multiply_*.hex`

## Building OpenAMP and LibMetal from Source

If you need to build OpenAMP and LibMetal from source:

### LibMetal

```bash
git clone https://github.com/OpenAMP/libmetal.git
cd libmetal
mkdir build && cd build

cmake -DCMAKE_TOOLCHAIN_FILE=<path-to-your-toolchain> \
      -DCMAKE_INSTALL_PREFIX=/opt/libmetal \
      -DWITH_STATIC_LIB=ON \
      ..

cmake --build . -j$(nproc)
sudo cmake --build . --target install
```

### OpenAMP

```bash
git clone https://github.com/OpenAMP/open-amp.git
cd open-amp
mkdir build && cd build

cmake -DCMAKE_TOOLCHAIN_FILE=<path-to-your-toolchain> \
      -DCMAKE_INSTALL_PREFIX=/opt/openamp \
      -DLIBMETAL_INCLUDE_DIR=/opt/libmetal/include \
      -DLIBMETAL_LIB=/opt/libmetal/lib/libmetal.a \
      -DWITH_STATIC_LIB=ON \
      ..

cmake --build . -j$(nproc)
sudo cmake --build . --target install
```

Then build openamp_matrix_multiply:

```bash
export LIBMETAL_ROOT=/opt/libmetal
export OPENAMP_ROOT=/opt/openamp

cd lib/sw_apps/openamp_matrix_multiply
./build-r5.sh
```

## Troubleshooting

### Error: Could not find arm-none-eabi-gcc

**Solution**: Install ARM GCC toolchain or set `ARM_TOOLCHAIN_PREFIX`:
```bash
export ARM_TOOLCHAIN_PREFIX=/path/to/toolchain/bin/arm-none-eabi-
```

### Error: OpenAMP not found

**Solution**: Set OpenAMP installation path:
```bash
export OPENAMP_ROOT=/path/to/openamp/install
```

Or install to system location:
```bash
sudo apt-get install libopen-amp-dev  # If available
```

### Error: LibMetal not found

**Solution**: Set LibMetal installation path:
```bash
export LIBMETAL_ROOT=/path/to/libmetal/install
```

### Error: FreeRTOS not found

**Solution**: Either:
1. Build standalone version: `./build-r5.sh --standalone`
2. Or set FreeRTOS path: `export FREERTOS_ROOT=/path/to/freertos`

### Linker errors about missing symbols

**Cause**: Missing startup files or linker script

**Solution**: Ensure linker script is properly specified or use default:
```bash
# Use default linker script from source tree
cmake -DCMAKE_TOOLCHAIN_FILE=../cmake/toolchain-arm-none-eabi-r5.cmake ..
```

### Build succeeds but ELF won't load

**Cause**: Incorrect memory layout or missing sections

**Solution**: Verify linker script matches your hardware configuration:
- Check TCM addresses (0x00000000)
- Check DDR addresses (0x3ED00000 for R5_0, 0x3EF00000 for R5_1)
- Ensure resource table is in correct section

## Integration with IDEs

### Visual Studio Code

Create `.vscode/settings.json`:

```json
{
    "cmake.configureArgs": [
        "-DCMAKE_TOOLCHAIN_FILE=${workspaceFolder}/cmake/toolchain-arm-none-eabi-r5.cmake"
    ],
    "cmake.buildDirectory": "${workspaceFolder}/build"
}
```

### CLion

1. Go to **Settings → Build, Execution, Deployment → CMake**
2. Add CMake options:
   ```
   -DCMAKE_TOOLCHAIN_FILE=cmake/toolchain-arm-none-eabi-r5.cmake
   ```

### Eclipse

1. Import as CMake project
2. Set CMake arguments:
   ```
   -DCMAKE_TOOLCHAIN_FILE=cmake/toolchain-arm-none-eabi-r5.cmake
   ```

## Continuous Integration

### GitHub Actions Example

```yaml
name: Build R5 Firmware

on: [push, pull_request]

jobs:
  build:
    runs-on: ubuntu-latest
    steps:
      - uses: actions/checkout@v3

      - name: Install ARM GCC
        run: sudo apt-get install -y gcc-arm-none-eabi

      - name: Install dependencies
        run: |
          # Install OpenAMP and LibMetal
          # Or use pre-built packages

      - name: Build
        run: |
          cd lib/sw_apps/openamp_matrix_multiply
          ./build-r5.sh

      - name: Upload artifacts
        uses: actions/upload-artifact@v3
        with:
          name: r5-firmware
          path: build/bin/*.elf
```

## Reference

### CMake Variables Summary

| Variable | Type | Description |
|----------|------|-------------|
| `CMAKE_TOOLCHAIN_FILE` | Path | Toolchain file for cross-compilation |
| `CMAKE_BUILD_TYPE` | String | Debug or Release |
| `BUILD_FREERTOS` | Bool | Build FreeRTOS variant |
| `BUILD_STANDALONE` | Bool | Build standalone variant |
| `BUILD_R5_0` | Bool | Build for R5_0 core |
| `BUILD_R5_1` | Bool | Build for R5_1 core |
| `PLATFORM` | String | Target platform (zynqmp_r5) |
| `OpenAMP_ROOT` | Path | OpenAMP installation root |
| `LibMetal_ROOT` | Path | LibMetal installation root |
| `FreeRTOS_ROOT` | Path | FreeRTOS installation root |
| `ARM_TOOLCHAIN_PREFIX` | String | Toolchain prefix |
| `LINKER_SCRIPT_0` | Path | Linker script for R5_0 |
| `LINKER_SCRIPT_1` | Path | Linker script for R5_1 |

### File Structure

```
lib/sw_apps/openamp_matrix_multiply/
├── CMakeLists.txt              # Main CMake file
├── CMAKE_BUILD.md              # This file
├── build-r5.sh                 # Build script
├── cmake/
│   ├── toolchain-arm-none-eabi-r5.cmake  # Toolchain file
│   ├── FindOpenAMP.cmake       # Find OpenAMP module
│   ├── FindLibMetal.cmake      # Find LibMetal module
│   └── FindFreeRTOS.cmake      # Find FreeRTOS module
└── src/
    ├── machine/                # Platform-specific code
    └── system/                 # OS-specific code
```

## License

SPDX-License-Identifier: BSD-3-Clause

Copyright (c) 2024 Advanced Micro Devices, Inc. All Rights Reserved.
