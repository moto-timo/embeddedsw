# FindLibMetal.cmake - Find LibMetal library
#
# SPDX-License-Identifier: BSD-3-Clause
# Copyright (c) 2024 Advanced Micro Devices, Inc. All Rights Reserved.
#
# This module defines:
#  LibMetal_FOUND        - System has LibMetal
#  LibMetal_INCLUDE_DIRS - LibMetal include directories
#  LibMetal_LIBRARIES    - LibMetal libraries
#  LibMetal_VERSION      - LibMetal version

# Allow user to specify LibMetal root
if(NOT DEFINED LibMetal_ROOT)
    if(DEFINED ENV{LIBMETAL_ROOT})
        set(LibMetal_ROOT $ENV{LIBMETAL_ROOT})
    elseif(DEFINED ENV{OECORE_TARGET_SYSROOT})
        set(LibMetal_ROOT $ENV{OECORE_TARGET_SYSROOT}/usr)
    endif()
endif()

# Search for include files
find_path(LibMetal_INCLUDE_DIR
    NAMES metal/sys.h
    HINTS
        ${LibMetal_ROOT}
        ${CMAKE_SYSROOT}
    PATH_SUFFIXES
        include
        usr/include
    DOC "LibMetal include directory"
)

# Search for library
find_library(LibMetal_LIBRARY
    NAMES metal libmetal
    HINTS
        ${LibMetal_ROOT}
        ${CMAKE_SYSROOT}
    PATH_SUFFIXES
        lib
        usr/lib
        lib/arm-none-eabi
    DOC "LibMetal library"
)

# Extract version if possible
if(LibMetal_INCLUDE_DIR AND EXISTS "${LibMetal_INCLUDE_DIR}/metal/version.h")
    file(READ "${LibMetal_INCLUDE_DIR}/metal/version.h" _libmetal_header)
    string(REGEX MATCH "#define[ \t]+METAL_VER_MAJOR[ \t]+([0-9]+)" _tmp "${_libmetal_header}")
    if(_tmp)
        set(LibMetal_VERSION_MAJOR "${CMAKE_MATCH_1}")
        string(REGEX MATCH "#define[ \t]+METAL_VER_MINOR[ \t]+([0-9]+)" _tmp "${_libmetal_header}")
        set(LibMetal_VERSION_MINOR "${CMAKE_MATCH_1}")
        string(REGEX MATCH "#define[ \t]+METAL_VER_PATCH[ \t]+([0-9]+)" _tmp "${_libmetal_header}")
        set(LibMetal_VERSION_PATCH "${CMAKE_MATCH_1}")
        set(LibMetal_VERSION "${LibMetal_VERSION_MAJOR}.${LibMetal_VERSION_MINOR}.${LibMetal_VERSION_PATCH}")
    endif()
endif()

# Handle standard arguments
include(FindPackageHandleStandardArgs)
find_package_handle_standard_args(LibMetal
    REQUIRED_VARS
        LibMetal_LIBRARY
        LibMetal_INCLUDE_DIR
    VERSION_VAR
        LibMetal_VERSION
)

# Create imported target
if(LibMetal_FOUND)
    set(LibMetal_INCLUDE_DIRS ${LibMetal_INCLUDE_DIR})
    set(LibMetal_LIBRARIES ${LibMetal_LIBRARY})

    if(NOT TARGET LibMetal::LibMetal)
        add_library(LibMetal::LibMetal UNKNOWN IMPORTED)
        set_target_properties(LibMetal::LibMetal PROPERTIES
            IMPORTED_LOCATION "${LibMetal_LIBRARY}"
            INTERFACE_INCLUDE_DIRECTORIES "${LibMetal_INCLUDE_DIR}"
        )
    endif()

    mark_as_advanced(LibMetal_INCLUDE_DIR LibMetal_LIBRARY)

    message(STATUS "Found LibMetal: ${LibMetal_LIBRARY} (version ${LibMetal_VERSION})")
else()
    message(STATUS "LibMetal not found. Set LibMetal_ROOT or LIBMETAL_ROOT environment variable.")
endif()
