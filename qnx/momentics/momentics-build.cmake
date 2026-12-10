# FireVision QNX Momentics -> Canonical CMake Configuration Bridge
#
# Invoked by Eclipse CDT / QNX Momentics (.cproject) using `cmake -P` so
# every native Momentics build configuration delegates cleanly to the
# canonical CMakeLists.txt + CMakePresets.json build system without
# duplicating build rules, sources, or toolchain definitions.
#
# Supported entry arguments:
#   -DPRESET=<qnx-sdp8-aarch64|qnx-sdp8-x86_64|host-only-debug>
#   -DCONFIG=<Debug|Release|Profile|Coverage|ASan|UBSan|TSan|Host|QNX x86_64|QNX aarch64>
#   -DACTION=<build|clean> (or trailing CLI argument `clean`)

cmake_minimum_required(VERSION 3.23)

if(NOT DEFINED ACTION OR "${ACTION}" STREQUAL "")
    set(ACTION "build")
endif()

# CDT clean invocations append cleanBuildTarget (`clean`) as a trailing argument.
if(CMAKE_ARGC GREATER 0)
    math(EXPR _last_idx "${CMAKE_ARGC} - 1")
    foreach(_i RANGE 0 ${_last_idx})
        if("${CMAKE_ARGV${_i}}" STREQUAL "clean")
            set(ACTION "clean")
        endif()
    endforeach()
endif()

get_filename_component(_momentics_dir "${CMAKE_CURRENT_LIST_DIR}" REALPATH)
get_filename_component(_qnx_dir "${_momentics_dir}" DIRECTORY)
get_filename_component(FIREVISION_ROOT "${_qnx_dir}" DIRECTORY)

set(_use_preset "")
if(DEFINED PRESET AND NOT "${PRESET}" STREQUAL "")
    set(_use_preset "${PRESET}")
elseif(DEFINED CONFIG AND NOT "${CONFIG}" STREQUAL "")
    if(CONFIG STREQUAL "QNX aarch64" OR CONFIG STREQUAL "qnx-sdp8-aarch64")
        set(_use_preset "qnx-sdp8-aarch64")
    elseif(CONFIG STREQUAL "QNX x86_64" OR CONFIG STREQUAL "qnx-sdp8-x86_64")
        set(_use_preset "qnx-sdp8-x86_64")
    elseif(CONFIG STREQUAL "Host" OR CONFIG STREQUAL "host-only-debug")
        set(_use_preset "host-only-debug")
    endif()
else()
    message(FATAL_ERROR "FireVision Momentics bridge requires -DCONFIG=<name> or -DPRESET=<preset>.")
endif()

# Direct delegation to canonical CMakePresets.json presets
if(NOT "${_use_preset}" STREQUAL "")
    set(_build_dir "${FIREVISION_ROOT}/build/${_use_preset}")
    set(_cache_file "${_build_dir}/CMakeCache.txt")

    if(ACTION STREQUAL "clean")
        if(EXISTS "${_cache_file}")
            message(STATUS "FireVision Momentics: Cleaning CMake preset '${_use_preset}' in ${_build_dir}")
            execute_process(
                COMMAND "${CMAKE_COMMAND}" --build --preset "${_use_preset}" --target clean
                WORKING_DIRECTORY "${FIREVISION_ROOT}"
                RESULT_VARIABLE _clean_rc
            )
            if(NOT _clean_rc EQUAL 0)
                message(FATAL_ERROR "CMake clean failed for preset '${_use_preset}' (exit=${_clean_rc}).")
            endif()
        else()
            message(STATUS "FireVision Momentics: Clean skipped (${_cache_file} not yet configured).")
        endif()
        return()
    endif()

    if(NOT EXISTS "${_cache_file}" OR (NOT EXISTS "${_build_dir}/Makefile" AND NOT EXISTS "${_build_dir}/build.ninja"))
        message(STATUS "FireVision Momentics: Configuring canonical CMake preset '${_use_preset}'...")
        execute_process(
            COMMAND "${CMAKE_COMMAND}" --preset "${_use_preset}"
            WORKING_DIRECTORY "${FIREVISION_ROOT}"
            RESULT_VARIABLE _cfg_rc
        )
        if(NOT _cfg_rc EQUAL 0)
            if(NOT EXISTS "${_build_dir}/Makefile" AND NOT EXISTS "${_build_dir}/build.ninja")
                file(REMOVE "${_cache_file}")
                file(REMOVE_RECURSE "${_build_dir}/CMakeFiles")
            endif()
            message(FATAL_ERROR
                "CMake preset configure '${_use_preset}' failed (exit=${_cfg_rc}). "
                "For QNX presets, verify qnxsdp-env.sh is sourced (QNX_HOST and QNX_TARGET set).")
        endif()
    endif()

    message(STATUS "FireVision Momentics: Building canonical CMake preset '${_use_preset}'...")
    execute_process(
        COMMAND "${CMAKE_COMMAND}" --build --preset "${_use_preset}" --parallel
        WORKING_DIRECTORY "${FIREVISION_ROOT}"
        RESULT_VARIABLE _build_rc
    )
    if(NOT _build_rc EQUAL 0)
        message(FATAL_ERROR "CMake build failed for preset '${_use_preset}' (exit=${_build_rc}).")
    endif()
    return()
endif()

# Native Momentics configuration matrix: Debug, Release, Profile, Coverage, ASan, UBSan, TSan
string(TOLOWER "${CONFIG}" _cfg_slug)
set(_build_dir "${FIREVISION_ROOT}/build/momentics-${_cfg_slug}")
set(_cache_file "${_build_dir}/CMakeCache.txt")

if(ACTION STREQUAL "clean")
    if(EXISTS "${_cache_file}")
        message(STATUS "FireVision Momentics: Cleaning configuration '${CONFIG}' in ${_build_dir}")
        execute_process(
            COMMAND "${CMAKE_COMMAND}" --build "${_build_dir}" --target clean
            WORKING_DIRECTORY "${FIREVISION_ROOT}"
            RESULT_VARIABLE _clean_rc
        )
        if(NOT _clean_rc EQUAL 0)
            message(FATAL_ERROR "CMake clean failed for '${CONFIG}' (exit=${_clean_rc}).")
        endif()
    else()
        message(STATUS "FireVision Momentics: Clean skipped (${_cache_file} not yet configured).")
    endif()
    return()
endif()

set(_cmake_args
    -S "${FIREVISION_ROOT}"
    -B "${_build_dir}"
    -DCMAKE_EXPORT_COMPILE_COMMANDS=ON
    -DFIREVISION_BUILD_TESTS=ON
)

if(DEFINED ENV{QNX_HOST} AND NOT "$ENV{QNX_HOST}" STREQUAL ""
   AND DEFINED ENV{QNX_TARGET} AND NOT "$ENV{QNX_TARGET}" STREQUAL "")
    if(DEFINED ENV{FIREVISION_QNX_ARCH} AND NOT "$ENV{FIREVISION_QNX_ARCH}" STREQUAL "")
        set(_matrix_qnx_arch "$ENV{FIREVISION_QNX_ARCH}")
    else()
        set(_matrix_qnx_arch "aarch64le")
    endif()
    list(APPEND _cmake_args
        "-DCMAKE_TOOLCHAIN_FILE=${FIREVISION_ROOT}/qnx/cmake/qnx-sdp8-toolchain.cmake"
        "-DFIREVISION_QNX_ARCH=${_matrix_qnx_arch}"
    )
    set(_target_mode "QNX-${_matrix_qnx_arch}")
else()
    list(APPEND _cmake_args "-DFIREVISION_ALLOW_HOST_TOOLS_ONLY=ON")
    set(_target_mode "HOST")
endif()

if(CONFIG STREQUAL "Debug")
    list(APPEND _cmake_args "-DCMAKE_BUILD_TYPE=Debug")
elseif(CONFIG STREQUAL "Release")
    list(APPEND _cmake_args "-DCMAKE_BUILD_TYPE=Release")
elseif(CONFIG STREQUAL "Profile")
    list(APPEND _cmake_args
        "-DCMAKE_BUILD_TYPE=RelWithDebInfo"
        "-DCMAKE_CXX_FLAGS=-fno-omit-frame-pointer"
    )
elseif(CONFIG STREQUAL "Coverage")
    list(APPEND _cmake_args
        "-DCMAKE_BUILD_TYPE=Debug"
        "-DCMAKE_CXX_FLAGS=--coverage"
        "-DCMAKE_EXE_LINKER_FLAGS=--coverage"
    )
elseif(CONFIG STREQUAL "ASan")
    list(APPEND _cmake_args
        "-DCMAKE_BUILD_TYPE=Debug"
        "-DCMAKE_CXX_FLAGS=-fsanitize=address -fno-omit-frame-pointer"
        "-DCMAKE_EXE_LINKER_FLAGS=-fsanitize=address"
    )
elseif(CONFIG STREQUAL "UBSan")
    list(APPEND _cmake_args
        "-DCMAKE_BUILD_TYPE=Debug"
        "-DCMAKE_CXX_FLAGS=-fsanitize=undefined -fno-omit-frame-pointer"
        "-DCMAKE_EXE_LINKER_FLAGS=-fsanitize=undefined"
    )
elseif(CONFIG STREQUAL "TSan")
    list(APPEND _cmake_args
        "-DCMAKE_BUILD_TYPE=Debug"
        "-DCMAKE_CXX_FLAGS=-fsanitize=thread -fno-omit-frame-pointer"
        "-DCMAKE_EXE_LINKER_FLAGS=-fsanitize=thread"
    )
else()
    message(FATAL_ERROR "Unsupported FireVision Momentics CONFIG='${CONFIG}'.")
endif()

set(_mode_file "${_build_dir}/.momentics_mode")
set(_needs_configure TRUE)
if(EXISTS "${_cache_file}" AND EXISTS "${_mode_file}"
   AND (EXISTS "${_build_dir}/Makefile" OR EXISTS "${_build_dir}/build.ninja"))
    file(READ "${_mode_file}" _prev_mode)
    string(STRIP "${_prev_mode}" _prev_mode)
    if(_prev_mode STREQUAL "${_target_mode}")
        set(_needs_configure FALSE)
    endif()
endif()

if(_needs_configure)
    message(STATUS "FireVision Momentics: Configuring '${CONFIG}' (${_target_mode}) in ${_build_dir}...")
    execute_process(
        COMMAND "${CMAKE_COMMAND}" ${_cmake_args}
        WORKING_DIRECTORY "${FIREVISION_ROOT}"
        RESULT_VARIABLE _cfg_rc
    )
    if(NOT _cfg_rc EQUAL 0)
        if(NOT EXISTS "${_build_dir}/Makefile" AND NOT EXISTS "${_build_dir}/build.ninja")
            file(REMOVE "${_cache_file}")
            file(REMOVE_RECURSE "${_build_dir}/CMakeFiles")
        endif()
        message(FATAL_ERROR "CMake configure failed for '${CONFIG}' (exit=${_cfg_rc}).")
    endif()
    file(WRITE "${_mode_file}" "${_target_mode}\n")
endif()

message(STATUS "FireVision Momentics: Building '${CONFIG}' (${_target_mode})...")
execute_process(
    COMMAND "${CMAKE_COMMAND}" --build "${_build_dir}" --parallel
    WORKING_DIRECTORY "${FIREVISION_ROOT}"
    RESULT_VARIABLE _build_rc
)
if(NOT _build_rc EQUAL 0)
    message(FATAL_ERROR "CMake build failed for '${CONFIG}' (exit=${_build_rc}).")
endif()
