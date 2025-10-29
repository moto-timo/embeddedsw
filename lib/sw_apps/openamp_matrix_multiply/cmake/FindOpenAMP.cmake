# FindOpenAMP.cmake - Find OpenAMP library
#
# SPDX-License-Identifier: BSD-3-Clause
# Copyright (c) 2024 Advanced Micro Devices, Inc. All Rights Reserved.
#
# This module defines:
#  OpenAMP_FOUND        - System has OpenAMP
#  OpenAMP_INCLUDE_DIRS - OpenAMP include directories
#  OpenAMP_LIBRARIES    - OpenAMP libraries
#  OpenAMP_VERSION      - OpenAMP version

# Allow user to specify OpenAMP root
if(NOT DEFINED OpenAMP_ROOT)
    if(DEFINED ENV{OPENAMP_ROOT})
        set(OpenAMP_ROOT $ENV{OPENAMP_ROOT})
    elseif(DEFINED ENV{OECORE_TARGET_SYSROOT})
        set(OpenAMP_ROOT $ENV{OECORE_TARGET_SYSROOT}/usr)
    endif()
endif()

# Search for include files
find_path(OpenAMP_INCLUDE_DIR
    NAMES openamp/open_amp.h
    HINTS
        ${OpenAMP_ROOT}
        ${CMAKE_SYSROOT}
    PATH_SUFFIXES
        include
        usr/include
    DOC "OpenAMP include directory"
)

# Search for library
find_library(OpenAMP_LIBRARY
    NAMES open_amp openamp libopen_amp
    HINTS
        ${OpenAMP_ROOT}
        ${CMAKE_SYSROOT}
    PATH_SUFFIXES
        lib
        usr/lib
        lib/arm-none-eabi
    DOC "OpenAMP library"
)

# Extract version if possible
if(OpenAMP_INCLUDE_DIR AND EXISTS "${OpenAMP_INCLUDE_DIR}/openamp/open_amp.h")
    file(READ "${OpenAMP_INCLUDE_DIR}/openamp/open_amp.h" _openamp_header)
    string(REGEX MATCH "#define[ \t]+OPENAMP_VERSION_MAJOR[ \t]+([0-9]+)" _tmp "${_openamp_header}")
    if(_tmp)
        set(OpenAMP_VERSION_MAJOR "${CMAKE_MATCH_1}")
        string(REGEX MATCH "#define[ \t]+OPENAMP_VERSION_MINOR[ \t]+([0-9]+)" _tmp "${_openamp_header}")
        set(OpenAMP_VERSION_MINOR "${CMAKE_MATCH_1}")
        string(REGEX MATCH "#define[ \t]+OPENAMP_VERSION_PATCH[ \t]+([0-9]+)" _tmp "${_openamp_header}")
        set(OpenAMP_VERSION_PATCH "${CMAKE_MATCH_1}")
        set(OpenAMP_VERSION "${OpenAMP_VERSION_MAJOR}.${OpenAMP_VERSION_MINOR}.${OpenAMP_VERSION_PATCH}")
    endif()
endif()

# Handle standard arguments
include(FindPackageHandleStandardArgs)
find_package_handle_standard_args(OpenAMP
    REQUIRED_VARS
        OpenAMP_LIBRARY
        OpenAMP_INCLUDE_DIR
    VERSION_VAR
        OpenAMP_VERSION
)

# Create imported target
if(OpenAMP_FOUND)
    set(OpenAMP_INCLUDE_DIRS ${OpenAMP_INCLUDE_DIR})
    set(OpenAMP_LIBRARIES ${OpenAMP_LIBRARY})

    if(NOT TARGET OpenAMP::OpenAMP)
        add_library(OpenAMP::OpenAMP UNKNOWN IMPORTED)
        set_target_properties(OpenAMP::OpenAMP PROPERTIES
            IMPORTED_LOCATION "${OpenAMP_LIBRARY}"
            INTERFACE_INCLUDE_DIRECTORIES "${OpenAMP_INCLUDE_DIR}"
        )
    endif()

    mark_as_advanced(OpenAMP_INCLUDE_DIR OpenAMP_LIBRARY)

    message(STATUS "Found OpenAMP: ${OpenAMP_LIBRARY} (version ${OpenAMP_VERSION})")
else()
    message(STATUS "OpenAMP not found. Set OpenAMP_ROOT or OPENAMP_ROOT environment variable.")
endif()
