# CMake Toolchain File for ARM Cortex-R5 (ZynqMP)
#
# SPDX-License-Identifier: BSD-3-Clause
# Copyright (c) 2024 Advanced Micro Devices, Inc. All Rights Reserved.
#
# Usage:
#   cmake -DCMAKE_TOOLCHAIN_FILE=cmake/toolchain-arm-none-eabi-r5.cmake ..

set(CMAKE_SYSTEM_NAME Generic)
set(CMAKE_SYSTEM_PROCESSOR arm)

# Toolchain prefix - can be overridden via environment or command line
if(NOT DEFINED ARM_TOOLCHAIN_PREFIX)
    if(DEFINED ENV{ARM_TOOLCHAIN_PREFIX})
        set(ARM_TOOLCHAIN_PREFIX $ENV{ARM_TOOLCHAIN_PREFIX})
    else()
        set(ARM_TOOLCHAIN_PREFIX "arm-none-eabi-")
    endif()
endif()

# Find toolchain programs
find_program(CMAKE_C_COMPILER ${ARM_TOOLCHAIN_PREFIX}gcc)
find_program(CMAKE_CXX_COMPILER ${ARM_TOOLCHAIN_PREFIX}g++)
find_program(CMAKE_ASM_COMPILER ${ARM_TOOLCHAIN_PREFIX}gcc)
find_program(CMAKE_AR ${ARM_TOOLCHAIN_PREFIX}ar)
find_program(CMAKE_OBJCOPY ${ARM_TOOLCHAIN_PREFIX}objcopy)
find_program(CMAKE_OBJDUMP ${ARM_TOOLCHAIN_PREFIX}objdump)
find_program(CMAKE_SIZE ${ARM_TOOLCHAIN_PREFIX}size)
find_program(CMAKE_RANLIB ${ARM_TOOLCHAIN_PREFIX}ranlib)

# Validate toolchain
if(NOT CMAKE_C_COMPILER)
    message(FATAL_ERROR "Could not find ${ARM_TOOLCHAIN_PREFIX}gcc. Please install ARM GCC toolchain or set ARM_TOOLCHAIN_PREFIX.")
endif()

# Toolchain information
execute_process(
    COMMAND ${CMAKE_C_COMPILER} --version
    OUTPUT_VARIABLE ARM_GCC_VERSION
    OUTPUT_STRIP_TRAILING_WHITESPACE
)
string(REGEX MATCH "[0-9]+\\.[0-9]+\\.[0-9]+" ARM_GCC_VERSION_NUMBER "${ARM_GCC_VERSION}")
message(STATUS "ARM GCC Toolchain: ${CMAKE_C_COMPILER}")
message(STATUS "ARM GCC Version:   ${ARM_GCC_VERSION_NUMBER}")

# Cortex-R5 specific flags
set(CPU_FLAGS "-mcpu=cortex-r5 -mfloat-abi=hard -mfpu=vfpv3-d16")
set(CMAKE_C_FLAGS_INIT "${CPU_FLAGS} -mthumb")
set(CMAKE_CXX_FLAGS_INIT "${CPU_FLAGS} -mthumb")
set(CMAKE_ASM_FLAGS_INIT "${CPU_FLAGS}")

# Common compiler flags
add_compile_options(
    -Wall
    -Wextra
    -ffunction-sections
    -fdata-sections
    -fno-common
)

# Linker flags
add_link_options(
    ${CPU_FLAGS}
    -Wl,--gc-sections
    -Wl,--build-id=none
    -specs=nosys.specs
    -nostartfiles
)

# Search paths
set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)
set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_PACKAGE ONLY)

# Don't run the linker for compiler checks (requires custom linker script)
set(CMAKE_TRY_COMPILE_TARGET_TYPE STATIC_LIBRARY)
