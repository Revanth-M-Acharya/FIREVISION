# QNX SDP 8.0 CMake Toolchain File for FireVision
#
# Cross-platform across Windows (qcc.exe / q++.exe), Linux, and macOS hosts.
# Requires QNX SDP 8.0 environment variables QNX_HOST and QNX_TARGET
# (from qnxsdp-env.bat on Windows or qnxsdp-env.sh on Linux/macOS).
# Enforces native QNX cross-compilation with qcc/q++ and strictly forbids
# Visual Studio, MSVC, or host compiler fallback.

cmake_minimum_required(VERSION 3.23)

if(CMAKE_GENERATOR MATCHES "Visual Studio")
    message(FATAL_ERROR
        "Visual Studio generator ('${CMAKE_GENERATOR}') is unsupported for QNX SDP 8.0 builds. "
        "Use a CMake QNX preset ('cmake --preset qnx-sdp8-x86_64' or 'qnx-sdp8-aarch64') "
        "with '-G \"Unix Makefiles\"'.")
endif()

if(NOT DEFINED ENV{QNX_HOST} OR "$ENV{QNX_HOST}" STREQUAL "")
    message(FATAL_ERROR
        "QNX_HOST is not set. Source QNX SDP 8.0 qnxsdp-env.bat (Windows) or "
        "qnxsdp-env.sh (Linux/macOS) before configuring FireVision. Host compiler fallback is disabled.")
endif()

if(NOT DEFINED ENV{QNX_TARGET} OR "$ENV{QNX_TARGET}" STREQUAL "")
    message(FATAL_ERROR
        "QNX_TARGET is not set. Source QNX SDP 8.0 qnxsdp-env.bat (Windows) or "
        "qnxsdp-env.sh (Linux/macOS) before configuring FireVision.")
endif()

# Normalize Windows backslashes to portable CMake forward slashes and keep child try_compile consistent.
file(TO_CMAKE_PATH "$ENV{QNX_HOST}" QNX_HOST)
file(TO_CMAKE_PATH "$ENV{QNX_TARGET}" QNX_TARGET)
get_filename_component(QNX_HOST "${QNX_HOST}" ABSOLUTE)
get_filename_component(QNX_TARGET "${QNX_TARGET}" ABSOLUTE)
set(ENV{QNX_HOST} "${QNX_HOST}")
set(ENV{QNX_TARGET} "${QNX_TARGET}")

if(NOT EXISTS "${QNX_TARGET}/usr/include/unistd.h" OR NOT EXISTS "${QNX_TARGET}/usr/include/sys/resource.h")
    message(FATAL_ERROR
        "QNX_TARGET sysroot '${QNX_TARGET}' is incomplete: expected POSIX headers "
        "usr/include/unistd.h and usr/include/sys/resource.h were not found.")
endif()

set(CMAKE_SYSTEM_NAME QNX)
set(CMAKE_SYSTEM_VERSION 8.0)

if(NOT DEFINED FIREVISION_QNX_ARCH OR "${FIREVISION_QNX_ARCH}" STREQUAL "")
    set(FIREVISION_QNX_ARCH "aarch64le" CACHE STRING "QNX target architecture (aarch64le or x86_64)")
endif()

if(FIREVISION_QNX_ARCH STREQUAL "aarch64le")
    set(CMAKE_SYSTEM_PROCESSOR aarch64)
    set(QNX_COMPILER_TARGET "gcc_ntoaarch64le")
    set(QNX_BINUTILS_PREFIX "ntoaarch64-")
elseif(FIREVISION_QNX_ARCH STREQUAL "x86_64")
    set(CMAKE_SYSTEM_PROCESSOR x86_64)
    set(QNX_COMPILER_TARGET "gcc_ntox86_64")
    set(QNX_BINUTILS_PREFIX "ntox86_64-")
else()
    message(FATAL_ERROR
        "Unsupported FIREVISION_QNX_ARCH='${FIREVISION_QNX_ARCH}'. Expected 'aarch64le' or 'x86_64'.")
endif()

# Configure cross-compilation root policies before invoking host tool lookup.
set(CMAKE_SYSROOT "${QNX_TARGET}")
set(CMAKE_FIND_ROOT_PATH
    "${QNX_TARGET}"
    "${QNX_TARGET}/${FIREVISION_QNX_ARCH}"
)
set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)
set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_PACKAGE ONLY)

# Resolve QNX host executable paths without assuming extensionless binaries on Windows.
function(_firevision_find_qnx_tool out_var tool_names bin_dir use_default_path)
    set(_ordered_names "")
    foreach(_name IN LISTS tool_names)
        if(CMAKE_HOST_WIN32)
            list(APPEND _ordered_names "${_name}.exe" "${_name}")
        else()
            list(APPEND _ordered_names "${_name}")
        endif()
    endforeach()

    find_program(_found_tool
        NAMES ${_ordered_names}
        PATHS "${bin_dir}"
        NO_DEFAULT_PATH
        NO_CACHE
    )
    if(NOT _found_tool AND use_default_path)
        find_program(_found_tool
            NAMES ${_ordered_names}
            NO_CACHE
        )
    endif()

    if(_found_tool AND EXISTS "${_found_tool}" AND NOT IS_DIRECTORY "${_found_tool}")
        get_filename_component(_abs_tool "${_found_tool}" ABSOLUTE)
        set(${out_var} "${_abs_tool}" PARENT_SCOPE)
    else()
        set(${out_var} "" PARENT_SCOPE)
    endif()
endfunction()

set(_qnx_bin_dir "${QNX_HOST}/usr/bin")

_firevision_find_qnx_tool(FIREVISION_QCC_C_COMPILER "qcc" "${_qnx_bin_dir}" FALSE)
_firevision_find_qnx_tool(FIREVISION_QCC_CXX_COMPILER "q++" "${_qnx_bin_dir}" FALSE)

if(NOT FIREVISION_QCC_C_COMPILER OR NOT FIREVISION_QCC_CXX_COMPILER)
    message(FATAL_ERROR
        "QNX SDP 8.0 compilers (qcc / q++) were not found as executable files in '${_qnx_bin_dir}'. "
        "Verify QNX_HOST points to a valid QNX SDP 8.0 host toolchain.")
endif()

set(CMAKE_C_COMPILER "${FIREVISION_QCC_C_COMPILER}" CACHE FILEPATH "QNX C compiler (qcc)" FORCE)
set(CMAKE_CXX_COMPILER "${FIREVISION_QCC_CXX_COMPILER}" CACHE FILEPATH "QNX C++ compiler (q++)" FORCE)
set(CMAKE_ASM_COMPILER "${FIREVISION_QCC_C_COMPILER}" CACHE FILEPATH "QNX ASM compiler (qcc)" FORCE)

if(NOT IS_ABSOLUTE "${CMAKE_C_COMPILER}" OR NOT EXISTS "${CMAKE_C_COMPILER}" OR IS_DIRECTORY "${CMAKE_C_COMPILER}")
    message(FATAL_ERROR "Resolved CMAKE_C_COMPILER '${CMAKE_C_COMPILER}' is invalid.")
endif()
if(NOT IS_ABSOLUTE "${CMAKE_CXX_COMPILER}" OR NOT EXISTS "${CMAKE_CXX_COMPILER}" OR IS_DIRECTORY "${CMAKE_CXX_COMPILER}")
    message(FATAL_ERROR "Resolved CMAKE_CXX_COMPILER '${CMAKE_CXX_COMPILER}' is invalid.")
endif()

set(CMAKE_C_FLAGS_INIT "-V${QNX_COMPILER_TARGET}")
set(CMAKE_CXX_FLAGS_INIT "-V${QNX_COMPILER_TARGET}")

_firevision_find_qnx_tool(FIREVISION_QNX_AR "${QNX_BINUTILS_PREFIX}ar" "${_qnx_bin_dir}" FALSE)
_firevision_find_qnx_tool(FIREVISION_QNX_RANLIB "${QNX_BINUTILS_PREFIX}ranlib" "${_qnx_bin_dir}" FALSE)
_firevision_find_qnx_tool(FIREVISION_QNX_LINKER "${QNX_BINUTILS_PREFIX}ld" "${_qnx_bin_dir}" FALSE)
_firevision_find_qnx_tool(FIREVISION_QNX_STRIP "${QNX_BINUTILS_PREFIX}strip" "${_qnx_bin_dir}" FALSE)
_firevision_find_qnx_tool(FIREVISION_QNX_NM "${QNX_BINUTILS_PREFIX}nm" "${_qnx_bin_dir}" FALSE)
_firevision_find_qnx_tool(FIREVISION_QNX_OBJDUMP "${QNX_BINUTILS_PREFIX}objdump" "${_qnx_bin_dir}" FALSE)

if(FIREVISION_QNX_AR)
    set(CMAKE_AR "${FIREVISION_QNX_AR}" CACHE FILEPATH "QNX archiver" FORCE)
endif()
if(FIREVISION_QNX_RANLIB)
    set(CMAKE_RANLIB "${FIREVISION_QNX_RANLIB}" CACHE FILEPATH "QNX ranlib" FORCE)
endif()
if(FIREVISION_QNX_LINKER)
    set(CMAKE_LINKER "${FIREVISION_QNX_LINKER}" CACHE FILEPATH "QNX linker" FORCE)
endif()
if(FIREVISION_QNX_STRIP)
    set(CMAKE_STRIP "${FIREVISION_QNX_STRIP}" CACHE FILEPATH "QNX strip" FORCE)
endif()
if(FIREVISION_QNX_NM)
    set(CMAKE_NM "${FIREVISION_QNX_NM}" CACHE FILEPATH "QNX nm" FORCE)
endif()
if(FIREVISION_QNX_OBJDUMP)
    set(CMAKE_OBJDUMP "${FIREVISION_QNX_OBJDUMP}" CACHE FILEPATH "QNX objdump" FORCE)
endif()

if(CMAKE_GENERATOR MATCHES "Makefiles")
    _firevision_find_qnx_tool(FIREVISION_QNX_MAKE "make;gmake" "${_qnx_bin_dir}" TRUE)
    if(FIREVISION_QNX_MAKE)
        set(CMAKE_MAKE_PROGRAM "${FIREVISION_QNX_MAKE}" CACHE FILEPATH "QNX Make tool" FORCE)
    endif()
elseif(CMAKE_GENERATOR STREQUAL "Ninja")
    _firevision_find_qnx_tool(FIREVISION_QNX_NINJA "ninja" "${_qnx_bin_dir}" TRUE)
    if(FIREVISION_QNX_NINJA)
        set(CMAKE_MAKE_PROGRAM "${FIREVISION_QNX_NINJA}" CACHE FILEPATH "Ninja build tool" FORCE)
    endif()
endif()
