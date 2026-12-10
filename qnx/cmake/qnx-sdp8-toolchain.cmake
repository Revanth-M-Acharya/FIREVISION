# QNX SDP 8.0 CMake Toolchain File for FireVision
#
# Requires QNX SDP 8.0 environment variables QNX_HOST and QNX_TARGET
# (sourced from qnxsdp-env.sh on Linux/macOS or qnxsdp-env.bat on Windows).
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
        "QNX_HOST is not set. Source QNX SDP 8.0 qnxsdp-env.sh (or qnxsdp-env.bat) "
        "before configuring FireVision. Host compiler fallback is disabled.")
endif()

if(NOT DEFINED ENV{QNX_TARGET} OR "$ENV{QNX_TARGET}" STREQUAL "")
    message(FATAL_ERROR
        "QNX_TARGET is not set. Source QNX SDP 8.0 qnxsdp-env.sh (or qnxsdp-env.bat) "
        "before configuring FireVision.")
endif()

# Normalize Windows backslashes to portable CMake forward slashes and keep child try_compile consistent.
file(TO_CMAKE_PATH "$ENV{QNX_HOST}" QNX_HOST)
file(TO_CMAKE_PATH "$ENV{QNX_TARGET}" QNX_TARGET)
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

set(_qnx_bin_dir "${QNX_HOST}/usr/bin")

find_program(FIREVISION_QCC_C_COMPILER
    NAMES qcc qcc.exe
    PATHS "${_qnx_bin_dir}"
    NO_DEFAULT_PATH
)
find_program(FIREVISION_QCC_CXX_COMPILER
    NAMES q++ q++.exe
    PATHS "${_qnx_bin_dir}"
    NO_DEFAULT_PATH
)

if(NOT FIREVISION_QCC_C_COMPILER OR NOT FIREVISION_QCC_CXX_COMPILER)
    message(FATAL_ERROR
        "QNX SDP 8.0 compilers (qcc / q++) were not found in '${_qnx_bin_dir}'. "
        "Verify QNX_HOST points to a valid QNX SDP 8.0 host toolchain.")
endif()

set(CMAKE_C_COMPILER "${FIREVISION_QCC_C_COMPILER}" CACHE FILEPATH "QNX C compiler (qcc)" FORCE)
set(CMAKE_CXX_COMPILER "${FIREVISION_QCC_CXX_COMPILER}" CACHE FILEPATH "QNX C++ compiler (q++)" FORCE)
set(CMAKE_ASM_COMPILER "${FIREVISION_QCC_C_COMPILER}" CACHE FILEPATH "QNX ASM compiler (qcc)" FORCE)

set(CMAKE_C_FLAGS_INIT "-V${QNX_COMPILER_TARGET}")
set(CMAKE_CXX_FLAGS_INIT "-V${QNX_COMPILER_TARGET}")

find_program(FIREVISION_QNX_AR
    NAMES "${QNX_BINUTILS_PREFIX}ar" "${QNX_BINUTILS_PREFIX}ar.exe"
    PATHS "${_qnx_bin_dir}"
    NO_DEFAULT_PATH
)
find_program(FIREVISION_QNX_RANLIB
    NAMES "${QNX_BINUTILS_PREFIX}ranlib" "${QNX_BINUTILS_PREFIX}ranlib.exe"
    PATHS "${_qnx_bin_dir}"
    NO_DEFAULT_PATH
)
find_program(FIREVISION_QNX_LINKER
    NAMES "${QNX_BINUTILS_PREFIX}ld" "${QNX_BINUTILS_PREFIX}ld.exe"
    PATHS "${_qnx_bin_dir}"
    NO_DEFAULT_PATH
)
find_program(FIREVISION_QNX_STRIP
    NAMES "${QNX_BINUTILS_PREFIX}strip" "${QNX_BINUTILS_PREFIX}strip.exe"
    PATHS "${_qnx_bin_dir}"
    NO_DEFAULT_PATH
)
find_program(FIREVISION_QNX_NM
    NAMES "${QNX_BINUTILS_PREFIX}nm" "${QNX_BINUTILS_PREFIX}nm.exe"
    PATHS "${_qnx_bin_dir}"
    NO_DEFAULT_PATH
)
find_program(FIREVISION_QNX_OBJDUMP
    NAMES "${QNX_BINUTILS_PREFIX}objdump" "${QNX_BINUTILS_PREFIX}objdump.exe"
    PATHS "${_qnx_bin_dir}"
    NO_DEFAULT_PATH
)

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
    find_program(FIREVISION_QNX_MAKE
        NAMES make make.exe gmake gmake.exe
        PATHS "${_qnx_bin_dir}"
        NO_DEFAULT_PATH
    )
    if(NOT FIREVISION_QNX_MAKE)
        find_program(FIREVISION_QNX_MAKE NAMES make make.exe gmake gmake.exe)
    endif()
    if(FIREVISION_QNX_MAKE)
        set(CMAKE_MAKE_PROGRAM "${FIREVISION_QNX_MAKE}" CACHE FILEPATH "QNX Make tool" FORCE)
    endif()
elseif(CMAKE_GENERATOR STREQUAL "Ninja")
    find_program(FIREVISION_QNX_NINJA
        NAMES ninja ninja.exe
        HINTS "${_qnx_bin_dir}"
    )
    if(FIREVISION_QNX_NINJA)
        set(CMAKE_MAKE_PROGRAM "${FIREVISION_QNX_NINJA}" CACHE FILEPATH "Ninja build tool" FORCE)
    endif()
endif()

set(CMAKE_SYSROOT "${QNX_TARGET}")
set(CMAKE_FIND_ROOT_PATH
    "${QNX_TARGET}"
    "${QNX_TARGET}/${FIREVISION_QNX_ARCH}"
)

set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)
set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_PACKAGE ONLY)
