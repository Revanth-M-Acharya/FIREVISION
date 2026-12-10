# FireVision QNX Momentics -> Canonical CMake Preset Bridge
#
# Invoked by Eclipse CDT / QNX Momentics (.cproject) using `cmake -P` so
# Momentics builds delegate 100% to CMakeLists.txt + CMakePresets.json
# without duplicating any compiler flags, targets, or toolchain rules.
#
# Arguments supported:
#   -DPRESET=<qnx-sdp8-aarch64|qnx-sdp8-x86_64|host-only-debug>
#   -DACTION=<build|clean> (or trailing CLI argument `clean`)

cmake_minimum_required(VERSION 3.23)

if(NOT DEFINED PRESET OR "${PRESET}" STREQUAL "")
    message(FATAL_ERROR "FireVision Momentics bridge requires -DPRESET=<preset-name>.")
endif()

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

set(_build_dir "${FIREVISION_ROOT}/build/${PRESET}")
set(_cache_file "${_build_dir}/CMakeCache.txt")

if(ACTION STREQUAL "clean")
    if(EXISTS "${_cache_file}")
        message(STATUS "FireVision Momentics: Cleaning CMake preset '${PRESET}' in ${_build_dir}")
        execute_process(
            COMMAND "${CMAKE_COMMAND}" --build --preset "${PRESET}" --target clean
            WORKING_DIRECTORY "${FIREVISION_ROOT}"
            RESULT_VARIABLE _clean_rc
        )
        if(NOT _clean_rc EQUAL 0)
            message(FATAL_ERROR "CMake clean failed for preset '${PRESET}' (exit=${_clean_rc}).")
        endif()
    else()
        message(STATUS "FireVision Momentics: Clean skipped (${_cache_file} not yet configured).")
    endif()
    return()
endif()

if(NOT EXISTS "${_cache_file}")
    message(STATUS "FireVision Momentics: Configuring canonical CMake preset '${PRESET}'...")
    execute_process(
        COMMAND "${CMAKE_COMMAND}" --preset "${PRESET}"
        WORKING_DIRECTORY "${FIREVISION_ROOT}"
        RESULT_VARIABLE _cfg_rc
    )
    if(NOT _cfg_rc EQUAL 0)
        message(FATAL_ERROR
            "CMake preset configure '${PRESET}' failed (exit=${_cfg_rc}). "
            "For QNX presets, verify qnxsdp-env.sh is sourced (QNX_HOST and QNX_TARGET set).")
    endif()
endif()

message(STATUS "FireVision Momentics: Building canonical CMake preset '${PRESET}'...")
execute_process(
    COMMAND "${CMAKE_COMMAND}" --build --preset "${PRESET}"
    WORKING_DIRECTORY "${FIREVISION_ROOT}"
    RESULT_VARIABLE _build_rc
)
if(NOT _build_rc EQUAL 0)
    message(FATAL_ERROR "CMake build failed for preset '${PRESET}' (exit=${_build_rc}).")
endif()
