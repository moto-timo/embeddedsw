#!/bin/bash
# Build script for OpenAMP Matrix Multiply - Cortex-R5
#
# SPDX-License-Identifier: BSD-3-Clause
# Copyright (c) 2024 Advanced Micro Devices, Inc. All Rights Reserved.

set -e

# Default values
BUILD_TYPE="Release"
OS_TYPE="freertos"
BUILD_R5_0=true
BUILD_R5_1=true
BUILD_DIR="build"
CLEAN=false
VERBOSE=false

# Colors for output
RED='\033[0;31m'
GREEN='\033[0;32m'
YELLOW='\033[1;33m'
NC='\033[0m' # No Color

# Print usage
usage() {
    cat << EOF
Usage: $0 [OPTIONS]

Build OpenAMP Matrix Multiply for ZynqMP Cortex-R5 cores

OPTIONS:
    -h, --help              Show this help message
    -d, --debug             Build in debug mode (default: Release)
    -s, --standalone        Build standalone (baremetal) instead of FreeRTOS
    -0, --r5-0-only         Build only for R5_0 core
    -1, --r5-1-only         Build only for R5_1 core
    -c, --clean             Clean build directory before building
    -v, --verbose           Verbose build output
    -b, --build-dir DIR     Specify build directory (default: build)
    -t, --toolchain PREFIX  Specify toolchain prefix (default: arm-none-eabi-)

ENVIRONMENT VARIABLES:
    ARM_TOOLCHAIN_PREFIX    Toolchain prefix (e.g., arm-none-eabi-)
    OPENAMP_ROOT            Path to OpenAMP installation
    LIBMETAL_ROOT           Path to LibMetal installation
    FREERTOS_ROOT           Path to FreeRTOS installation

EXAMPLES:
    $0                                      # Build both cores with FreeRTOS (Release)
    $0 --debug --r5-0-only                  # Build R5_0 only in debug mode
    $0 --standalone                         # Build standalone (baremetal) version
    $0 --toolchain aarch64-none-elf-        # Use different toolchain
    $0 --clean                              # Clean and rebuild

EOF
    exit 0
}

# Parse command line arguments
while [[ $# -gt 0 ]]; do
    case $1 in
        -h|--help)
            usage
            ;;
        -d|--debug)
            BUILD_TYPE="Debug"
            shift
            ;;
        -s|--standalone)
            OS_TYPE="standalone"
            shift
            ;;
        -0|--r5-0-only)
            BUILD_R5_0=true
            BUILD_R5_1=false
            shift
            ;;
        -1|--r5-1-only)
            BUILD_R5_0=false
            BUILD_R5_1=true
            shift
            ;;
        -c|--clean)
            CLEAN=true
            shift
            ;;
        -v|--verbose)
            VERBOSE=true
            shift
            ;;
        -b|--build-dir)
            BUILD_DIR="$2"
            shift 2
            ;;
        -t|--toolchain)
            export ARM_TOOLCHAIN_PREFIX="$2"
            shift 2
            ;;
        *)
            echo -e "${RED}Error: Unknown option $1${NC}"
            usage
            ;;
    esac
done

# Print configuration
echo -e "${GREEN}======================================${NC}"
echo -e "${GREEN}OpenAMP Matrix Multiply Build Script${NC}"
echo -e "${GREEN}======================================${NC}"
echo "Build Type:    $BUILD_TYPE"
echo "OS:            $OS_TYPE"
echo "Build R5_0:    $BUILD_R5_0"
echo "Build R5_1:    $BUILD_R5_1"
echo "Build Dir:     $BUILD_DIR"
echo "Toolchain:     ${ARM_TOOLCHAIN_PREFIX:-arm-none-eabi-}"
echo -e "${GREEN}======================================${NC}"
echo ""

# Clean if requested
if [ "$CLEAN" = true ]; then
    echo -e "${YELLOW}Cleaning build directory...${NC}"
    rm -rf "$BUILD_DIR"
fi

# Create build directory
mkdir -p "$BUILD_DIR"
cd "$BUILD_DIR"

# Configure CMake options
CMAKE_OPTS="-DCMAKE_BUILD_TYPE=$BUILD_TYPE"
CMAKE_OPTS="$CMAKE_OPTS -DCMAKE_TOOLCHAIN_FILE=../cmake/toolchain-arm-none-eabi-r5.cmake"

if [ "$OS_TYPE" = "freertos" ]; then
    CMAKE_OPTS="$CMAKE_OPTS -DBUILD_FREERTOS=ON -DBUILD_STANDALONE=OFF"
else
    CMAKE_OPTS="$CMAKE_OPTS -DBUILD_FREERTOS=OFF -DBUILD_STANDALONE=ON"
fi

if [ "$BUILD_R5_0" = true ]; then
    CMAKE_OPTS="$CMAKE_OPTS -DBUILD_R5_0=ON"
else
    CMAKE_OPTS="$CMAKE_OPTS -DBUILD_R5_0=OFF"
fi

if [ "$BUILD_R5_1" = true ]; then
    CMAKE_OPTS="$CMAKE_OPTS -DBUILD_R5_1=ON"
else
    CMAKE_OPTS="$CMAKE_OPTS -DBUILD_R5_1=OFF"
fi

# Configure
echo -e "${YELLOW}Configuring...${NC}"
if [ "$VERBOSE" = true ]; then
    cmake $CMAKE_OPTS ..
else
    cmake $CMAKE_OPTS .. > /dev/null
fi

if [ $? -ne 0 ]; then
    echo -e "${RED}Configuration failed!${NC}"
    exit 1
fi

# Build
echo -e "${YELLOW}Building...${NC}"
if [ "$VERBOSE" = true ]; then
    cmake --build . -- -j$(nproc)
else
    cmake --build . -- -j$(nproc) 2>&1 | grep -v "^\\[" || true
fi

if [ $? -ne 0 ]; then
    echo -e "${RED}Build failed!${NC}"
    exit 1
fi

# Success
echo ""
echo -e "${GREEN}======================================${NC}"
echo -e "${GREEN}Build Complete!${NC}"
echo -e "${GREEN}======================================${NC}"
echo "Output directory: $BUILD_DIR/bin"
echo ""
echo "Built targets:"
ls -lh bin/*.elf 2>/dev/null || echo "No ELF files found"
echo ""
echo -e "${GREEN}To load on ZynqMP:${NC}"
if [ "$BUILD_R5_0" = true ]; then
    echo "  echo openamp_matrix_multiply_${OS_TYPE}_r5_0.elf > /sys/class/remoteproc/remoteproc0/firmware"
    echo "  echo start > /sys/class/remoteproc/remoteproc0/state"
fi
if [ "$BUILD_R5_1" = true ]; then
    echo "  echo openamp_matrix_multiply_${OS_TYPE}_r5_1.elf > /sys/class/remoteproc/remoteproc1/firmware"
    echo "  echo start > /sys/class/remoteproc/remoteproc1/state"
fi
echo ""
