# FindFreeRTOS.cmake - Find FreeRTOS library
#
# SPDX-License-Identifier: BSD-3-Clause
# Copyright (c) 2024 Advanced Micro Devices, Inc. All Rights Reserved.
#
# This module defines:
#  FreeRTOS_FOUND        - System has FreeRTOS
#  FreeRTOS_INCLUDE_DIRS - FreeRTOS include directories
#  FreeRTOS_LIBRARIES    - FreeRTOS libraries
#  FreeRTOS_VERSION      - FreeRTOS version

# Allow user to specify FreeRTOS root
if(NOT DEFINED FreeRTOS_ROOT)
    if(DEFINED ENV{FREERTOS_ROOT})
        set(FreeRTOS_ROOT $ENV{FREERTOS_ROOT})
    elseif(DEFINED ENV{OECORE_TARGET_SYSROOT})
        set(FreeRTOS_ROOT $ENV{OECORE_TARGET_SYSROOT}/usr)
    endif()
endif()

# Search for include files
find_path(FreeRTOS_INCLUDE_DIR
    NAMES FreeRTOS.h
    HINTS
        ${FreeRTOS_ROOT}
        ${CMAKE_SYSROOT}
    PATH_SUFFIXES
        include
        usr/include
        include/freertos
        usr/include/freertos
    DOC "FreeRTOS include directory"
)

# Search for library
find_library(FreeRTOS_LIBRARY
    NAMES freertos FreeRTOS libfreertos
    HINTS
        ${FreeRTOS_ROOT}
        ${CMAKE_SYSROOT}
    PATH_SUFFIXES
        lib
        usr/lib
        lib/arm-none-eabi
    DOC "FreeRTOS library"
)

# Extract version if possible
if(FreeRTOS_INCLUDE_DIR AND EXISTS "${FreeRTOS_INCLUDE_DIR}/FreeRTOS.h")
    file(READ "${FreeRTOS_INCLUDE_DIR}/FreeRTOS.h" _freertos_header)
    string(REGEX MATCH "#define[ \t]+tskKERNEL_VERSION_NUMBER[ \t]+\"V([0-9]+)\\.([0-9]+)\\.([0-9]+)\"" _tmp "${_freertos_header}")
    if(_tmp)
        set(FreeRTOS_VERSION "${CMAKE_MATCH_1}.${CMAKE_MATCH_2}.${CMAKE_MATCH_3}")
    endif()
endif()

# Handle standard arguments
include(FindPackageHandleStandardArgs)
find_package_handle_standard_args(FreeRTOS
    REQUIRED_VARS
        FreeRTOS_LIBRARY
        FreeRTOS_INCLUDE_DIR
    VERSION_VAR
        FreeRTOS_VERSION
)

# Create imported target
if(FreeRTOS_FOUND)
    set(FreeRTOS_INCLUDE_DIRS ${FreeRTOS_INCLUDE_DIR})
    set(FreeRTOS_LIBRARIES ${FreeRTOS_LIBRARY})

    if(NOT TARGET FreeRTOS::FreeRTOS)
        add_library(FreeRTOS::FreeRTOS UNKNOWN IMPORTED)
        set_target_properties(FreeRTOS::FreeRTOS PROPERTIES
            IMPORTED_LOCATION "${FreeRTOS_LIBRARY}"
            INTERFACE_INCLUDE_DIRECTORIES "${FreeRTOS_INCLUDE_DIR}"
        )
    endif()

    mark_as_advanced(FreeRTOS_INCLUDE_DIR FreeRTOS_LIBRARY)

    message(STATUS "Found FreeRTOS: ${FreeRTOS_LIBRARY} (version ${FreeRTOS_VERSION})")
else()
    message(STATUS "FreeRTOS not found. Set FreeRTOS_ROOT or FREERTOS_ROOT environment variable.")
endif()
