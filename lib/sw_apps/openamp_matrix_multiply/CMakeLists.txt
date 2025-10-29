# CMakeLists.txt for OpenAMP Matrix Multiply - ZynqMP Cortex-R5
#
# SPDX-License-Identifier: BSD-3-Clause
# Copyright (c) 2024 Advanced Micro Devices, Inc. All Rights Reserved.

cmake_minimum_required(VERSION 3.15)

# Project definition
project(openamp_matrix_multiply
    VERSION 1.0.0
    LANGUAGES C ASM
    DESCRIPTION "OpenAMP Matrix Multiply for Dual Cortex-R5"
)

# Build options
option(BUILD_FREERTOS "Build with FreeRTOS" ON)
option(BUILD_STANDALONE "Build standalone (baremetal)" OFF)
option(BUILD_R5_0 "Build for R5_0 core" ON)
option(BUILD_R5_1 "Build for R5_1 core" ON)

# Platform and machine selection
set(PLATFORM "zynqmp_r5" CACHE STRING "Target platform (zynqmp_r5 or zynq7)")
set(XPAR_CPU_ID "0" CACHE STRING "CPU ID (0 for R5_0, 1 for R5_1)")

# Set output directories
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/lib)

# Include CMake modules
list(APPEND CMAKE_MODULE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/cmake")

# Find required libraries
find_package(OpenAMP REQUIRED)
find_package(LibMetal REQUIRED)

# Common compiler flags for Cortex-R5
set(CMAKE_C_FLAGS "${CMAKE_C_FLAGS} -Wall -Wextra")
set(CMAKE_C_FLAGS "${CMAKE_C_FLAGS} -mcpu=cortex-r5 -mfloat-abi=hard -mfpu=vfpv3-d16")
set(CMAKE_C_FLAGS "${CMAKE_C_FLAGS} -ffunction-sections -fdata-sections")
set(CMAKE_C_FLAGS_DEBUG "-O0 -g3 -DDEBUG")
set(CMAKE_C_FLAGS_RELEASE "-O2 -DNDEBUG")

# Linker flags
set(CMAKE_EXE_LINKER_FLAGS "${CMAKE_EXE_LINKER_FLAGS} -Wl,--gc-sections")
set(CMAKE_EXE_LINKER_FLAGS "${CMAKE_EXE_LINKER_FLAGS} -Wl,--build-id=none")
set(CMAKE_EXE_LINKER_FLAGS "${CMAKE_EXE_LINKER_FLAGS} -Wl,-Map=${CMAKE_CURRENT_BINARY_DIR}/openamp_matrix_multiply.map")

# Platform-specific sources
set(PLATFORM_DIR "${CMAKE_CURRENT_SOURCE_DIR}/src/machine/${PLATFORM}")
set(PLATFORM_SOURCES
    ${PLATFORM_DIR}/platform_info.c
    ${PLATFORM_DIR}/rsc_table.c
)

if(PLATFORM STREQUAL "zynqmp_r5")
    list(APPEND PLATFORM_SOURCES ${PLATFORM_DIR}/zynqmp_r5_a53_rproc.c)
elseif(PLATFORM STREQUAL "zynq7")
    list(APPEND PLATFORM_SOURCES ${PLATFORM_DIR}/zynq_a9_rproc.c)
endif()

# Common include directories
set(COMMON_INCLUDES
    ${PLATFORM_DIR}
    ${OpenAMP_INCLUDE_DIRS}
    ${LibMetal_INCLUDE_DIRS}
)

# Function to create target for specific OS and core
function(add_matrix_multiply_target TARGET_NAME OS_TYPE CORE_ID)
    if(OS_TYPE STREQUAL "freertos")
        set(SYSTEM_DIR "${CMAKE_CURRENT_SOURCE_DIR}/src/system/freertos")
        set(APP_SOURCE ${SYSTEM_DIR}/matrix_multiply.c)
        set(HELPER_SOURCE ${SYSTEM_DIR}/machine/${PLATFORM}/helper.c)
        set(TARGET_FULL_NAME "${TARGET_NAME}_freertos_r5_${CORE_ID}")
    else()
        set(SYSTEM_DIR "${CMAKE_CURRENT_SOURCE_DIR}/src/system/generic")
        set(APP_SOURCE ${SYSTEM_DIR}/matrix_multiplyd.c)
        set(HELPER_SOURCE ${SYSTEM_DIR}/machine/${PLATFORM}/helper.c)
        set(TARGET_FULL_NAME "${TARGET_NAME}_standalone_r5_${CORE_ID}")
    endif()

    # Check if helper file exists
    if(NOT EXISTS ${HELPER_SOURCE})
        message(WARNING "Helper file not found: ${HELPER_SOURCE}")
        return()
    endif()

    # Create executable
    add_executable(${TARGET_FULL_NAME}
        ${APP_SOURCE}
        ${HELPER_SOURCE}
        ${PLATFORM_SOURCES}
    )

    # Set CPU ID for this target
    target_compile_definitions(${TARGET_FULL_NAME} PRIVATE
        XPAR_CPU_ID=${CORE_ID}
    )

    # Add platform-specific definitions
    if(PLATFORM STREQUAL "zynqmp_r5")
        # Add ZynqMP-specific defines if needed
        target_compile_definitions(${TARGET_FULL_NAME} PRIVATE
            PLATFORM_ZYNQMP=1
        )
    endif()

    # Include directories
    target_include_directories(${TARGET_FULL_NAME} PRIVATE
        ${COMMON_INCLUDES}
        ${SYSTEM_DIR}
    )

    # Link libraries
    target_link_libraries(${TARGET_FULL_NAME} PRIVATE
        ${OpenAMP_LIBRARIES}
        ${LibMetal_LIBRARIES}
    )

    # Add FreeRTOS if required
    if(OS_TYPE STREQUAL "freertos")
        find_package(FreeRTOS REQUIRED)
        target_include_directories(${TARGET_FULL_NAME} PRIVATE
            ${FreeRTOS_INCLUDE_DIRS}
        )
        target_link_libraries(${TARGET_FULL_NAME} PRIVATE
            ${FreeRTOS_LIBRARIES}
        )
    endif()

    # Set linker script if provided
    if(DEFINED LINKER_SCRIPT_${CORE_ID})
        set_target_properties(${TARGET_FULL_NAME} PROPERTIES
            LINK_FLAGS "-T ${LINKER_SCRIPT_${CORE_ID}}"
        )
    elseif(EXISTS "${SYSTEM_DIR}/machine/${PLATFORM}/lscript.ld")
        # Use default linker script from source tree
        set_target_properties(${TARGET_FULL_NAME} PROPERTIES
            LINK_FLAGS "-T ${SYSTEM_DIR}/machine/${PLATFORM}/lscript.ld"
        )
    endif()

    # Generate additional output formats
    add_custom_command(TARGET ${TARGET_FULL_NAME} POST_BUILD
        COMMAND ${CMAKE_OBJCOPY} -O binary $<TARGET_FILE:${TARGET_FULL_NAME}> ${TARGET_FULL_NAME}.bin
        COMMAND ${CMAKE_OBJCOPY} -O ihex $<TARGET_FILE:${TARGET_FULL_NAME}> ${TARGET_FULL_NAME}.hex
        COMMAND ${CMAKE_SIZE} $<TARGET_FILE:${TARGET_FULL_NAME}>
        WORKING_DIRECTORY ${CMAKE_RUNTIME_OUTPUT_DIRECTORY}
        COMMENT "Generating binary and hex files for ${TARGET_FULL_NAME}"
    )

    message(STATUS "Added target: ${TARGET_FULL_NAME} (OS=${OS_TYPE}, CPU=${CORE_ID})")
endfunction()

# Build targets based on options
if(BUILD_FREERTOS)
    if(BUILD_R5_0)
        add_matrix_multiply_target(openamp_matrix_multiply freertos 0)
    endif()
    if(BUILD_R5_1)
        add_matrix_multiply_target(openamp_matrix_multiply freertos 1)
    endif()
endif()

if(BUILD_STANDALONE)
    if(BUILD_R5_0)
        add_matrix_multiply_target(openamp_matrix_multiply standalone 0)
    endif()
    if(BUILD_R5_1)
        add_matrix_multiply_target(openamp_matrix_multiply standalone 1)
    endif()
endif()

# Install targets
install(DIRECTORY ${CMAKE_RUNTIME_OUTPUT_DIRECTORY}/
    DESTINATION bin
    FILES_MATCHING
    PATTERN "*.elf"
    PATTERN "*.bin"
    PATTERN "*.hex"
)

# Print configuration summary
message(STATUS "===========================================")
message(STATUS "OpenAMP Matrix Multiply Configuration")
message(STATUS "===========================================")
message(STATUS "Platform:        ${PLATFORM}")
message(STATUS "Build FreeRTOS:  ${BUILD_FREERTOS}")
message(STATUS "Build Standalone: ${BUILD_STANDALONE}")
message(STATUS "Build R5_0:      ${BUILD_R5_0}")
message(STATUS "Build R5_1:      ${BUILD_R5_1}")
message(STATUS "C Compiler:      ${CMAKE_C_COMPILER}")
message(STATUS "Build Type:      ${CMAKE_BUILD_TYPE}")
message(STATUS "===========================================")
