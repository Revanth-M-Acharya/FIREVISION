# QNX SDP 8.0 CMake Toolchain File for FireVision
#
# Requires a sourced QNX SDP 8.0 environment (qnxsdp-env.sh) so that
# QNX_HOST and QNX_TARGET are defined. This file intentionally fails
# fast rather than falling back to a host compiler.

cmake_minimum_required(VERSION 3.23)

if(NOT DEFINED ENV{QNX_HOST} OR "$ENV{QNX_HOST}" STREQUAL "")
    message(FATAL_ERROR
        "QNX_HOST is not set. Source QNX SDP 8.0 qnxsdp-env.sh before configuring a QNX target. "
        "Do not fall back to a host compiler for QNX targets.")
endif()

if(NOT DEFINED ENV{QNX_TARGET} OR "$ENV{QNX_TARGET}" STREQUAL "")
    message(FATAL_ERROR
        "QNX_TARGET is not set. Source QNX SDP 8.0 qnxsdp-env.sh before configuring a QNX target.")
endif()

set(CMAKE_SYSTEM_NAME QNX)

if(NOT DEFINED FIREVISION_QNX_ARCH)
    set(FIREVISION_QNX_ARCH "aarch64le" CACHE STRING "QNX target architecture (aarch64le or x86_64)")
endif()

if(FIREVISION_QNX_ARCH STREQUAL "aarch64le")
    set(CMAKE_SYSTEM_PROCESSOR aarch64)
    set(QNX_COMPILER_TARGET "gcc_ntoaarch64le")
elseif(FIREVISION_QNX_ARCH STREQUAL "x86_64")
    set(CMAKE_SYSTEM_PROCESSOR x86_64)
    set(QNX_COMPILER_TARGET "gcc_ntox86_64")
else()
    message(FATAL_ERROR
        "Unsupported FIREVISION_QNX_ARCH='${FIREVISION_QNX_ARCH}'. Expected 'aarch64le' or 'x86_64'.")
endif()

set(QNX_HOST "$ENV{QNX_HOST}")
set(QNX_TARGET "$ENV{QNX_TARGET}")

set(CMAKE_C_COMPILER "${QNX_HOST}/usr/bin/qcc")
set(CMAKE_CXX_COMPILER "${QNX_HOST}/usr/bin/q++")

set(CMAKE_C_FLAGS_INIT "-V${QNX_COMPILER_TARGET}")
set(CMAKE_CXX_FLAGS_INIT "-V${QNX_COMPILER_TARGET}")

set(CMAKE_SYSROOT "${QNX_TARGET}")
set(CMAKE_FIND_ROOT_PATH "${QNX_TARGET}")

set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)
set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_PACKAGE ONLY)
