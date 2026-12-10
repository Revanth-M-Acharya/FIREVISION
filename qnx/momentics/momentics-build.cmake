# FireVision QNX Momentics -> Canonical QNX SDP 8.0 CMake Bridge
#
# Invoked by Eclipse CDT / QNX Momentics (.cproject) using `cmake -P` so
# every native Momentics build configuration delegates cleanly to the
# canonical CMakeLists.txt + CMakePresets.json QNX SDP 8.0 cross-compilation
# system without Visual Studio, MSVC, or host compiler fallback.
#
# Supported entry arguments:
#   -DPRESET=<qnx-sdp8-aarch64|qnx-sdp8-x86_64>
#   -DCONFIG=<Debug|Release|Profile|Coverage|ASan|UBSan|TSan|QNX x86_64|QNX aarch64>
#   -DACTION=<build|clean|install> (or trailing CLI argument `clean`)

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
        message(FATAL_ERROR
            "Host compiler builds are removed. Select a native QNX SDP 8.0 configuration "
            "('QNX x86_64', 'QNX aarch64', 'Debug', 'Release', etc.).")
    endif()
else()
    message(FATAL_ERROR "FireVision Momentics bridge requires -DCONFIG=<name> or -DPRESET=<preset>.")
endif()

include("${FIREVISION_ROOT}/qnx/cmake/qnx-sdp8-detect.cmake")
firevision_detect_qnx_sdp8(_fv_detected_host _fv_detected_target)

if("${_fv_detected_host}" STREQUAL "" OR "${_fv_detected_target}" STREQUAL "")
    message(FATAL_ERROR
        "Unable to locate QNX SDP 8.0 (QNX_HOST / QNX_TARGET). "
        "Ensure QNX SDP 8.0 is installed (e.g. %USERPROFILE%\\qnx800, C:\\qnx800, ~/qnx800, /opt/qnx800) "
        "or launch Momentics from a QNX SDP 8.0 environment.")
endif()

function(_wipe_non_qnx_cache _bdir _cfile _expected_arch)
    set(_wipe FALSE)
    if(EXISTS "${_cfile}")
        file(READ "${_cfile}" _cache_text)
        if(NOT _cache_text MATCHES "CMAKE_SYSTEM_NAME:STATIC=QNX"
           OR _cache_text MATCHES "Visual Studio"
           OR _cache_text MATCHES "MSVC")
            set(_wipe TRUE)
        elseif(NOT "${_expected_arch}" STREQUAL ""
               AND NOT _cache_text MATCHES "FIREVISION_QNX_ARCH:[A-Z]+=${_expected_arch}")
            set(_wipe TRUE)
        elseif(CMAKE_HOST_WIN32 AND NOT _cache_text MATCHES "CMAKE_CXX_COMPILER:FILEPATH=.*q\\+\\+\\.exe")
            set(_wipe TRUE)
        elseif(NOT EXISTS "${_bdir}/Makefile" AND NOT EXISTS "${_bdir}/build.ninja")
            set(_wipe TRUE)
        endif()
    elseif(EXISTS "${_bdir}/CMakeFiles")
        set(_wipe TRUE)
    endif()
    if(_wipe)
        message(STATUS "FireVision Momentics: Purging stale CMake build state in ${_bdir}...")
        file(REMOVE "${_cfile}")
        file(REMOVE_RECURSE "${_bdir}/CMakeFiles")
    endif()
endfunction()

# Direct delegation to canonical CMakePresets.json presets
if(NOT "${_use_preset}" STREQUAL "")
    set(_build_dir "${FIREVISION_ROOT}/build/${_use_preset}")
    set(_cache_file "${_build_dir}/CMakeCache.txt")

    if(ACTION STREQUAL "clean")
        if(EXISTS "${_cache_file}" AND EXISTS "${_build_dir}/Makefile")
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

    if("${_use_preset}" STREQUAL "qnx-sdp8-x86_64")
        set(_preset_arch "x86_64")
    else()
        set(_preset_arch "aarch64le")
    endif()
    _wipe_non_qnx_cache("${_build_dir}" "${_cache_file}" "${_preset_arch}")

    if(NOT EXISTS "${_cache_file}" OR (NOT EXISTS "${_build_dir}/Makefile" AND NOT EXISTS "${_build_dir}/build.ninja"))
        message(STATUS "FireVision Momentics: Configuring canonical QNX CMake preset '${_use_preset}'...")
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
                "Verify QNX_HOST and QNX_TARGET reference a complete QNX SDP 8.0 installation.")
        endif()
    endif()

    if(ACTION STREQUAL "install")
        message(STATUS "FireVision Momentics: Installing canonical QNX CMake preset '${_use_preset}'...")
        execute_process(
            COMMAND "${CMAKE_COMMAND}" --build --preset "${_use_preset}-install" --parallel
            WORKING_DIRECTORY "${FIREVISION_ROOT}"
            RESULT_VARIABLE _build_rc
        )
    else()
        message(STATUS "FireVision Momentics: Building canonical QNX CMake preset '${_use_preset}'...")
        execute_process(
            COMMAND "${CMAKE_COMMAND}" --build --preset "${_use_preset}" --parallel
            WORKING_DIRECTORY "${FIREVISION_ROOT}"
            RESULT_VARIABLE _build_rc
        )
    endif()
    if(NOT _build_rc EQUAL 0)
        message(FATAL_ERROR "CMake ${ACTION} failed for preset '${_use_preset}' (exit=${_build_rc}).")
    endif()
    return()
endif()

# Native QNX Momentics configuration matrix: Debug, Release, Profile, Coverage, ASan, UBSan, TSan
string(TOLOWER "${CONFIG}" _cfg_slug)
set(_build_dir "${FIREVISION_ROOT}/build/momentics-${_cfg_slug}")
set(_cache_file "${_build_dir}/CMakeCache.txt")

if(ACTION STREQUAL "clean")
    if(EXISTS "${_cache_file}" AND EXISTS "${_build_dir}/Makefile")
        message(STATUS "FireVision Momentics: Cleaning QNX configuration '${CONFIG}' in ${_build_dir}")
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

if(DEFINED ENV{FIREVISION_QNX_ARCH} AND NOT "$ENV{FIREVISION_QNX_ARCH}" STREQUAL "")
    set(_matrix_qnx_arch "$ENV{FIREVISION_QNX_ARCH}")
else()
    set(_matrix_qnx_arch "x86_64")
endif()
set(_target_mode "QNX-${_matrix_qnx_arch}")

set(_cmake_args
    -G "Unix Makefiles"
    -S "${FIREVISION_ROOT}"
    -B "${_build_dir}"
    "-DCMAKE_TOOLCHAIN_FILE=${FIREVISION_ROOT}/qnx/cmake/qnx-sdp8-toolchain.cmake"
    "-DFIREVISION_QNX_ARCH=${_matrix_qnx_arch}"
    -DCMAKE_EXPORT_COMPILE_COMMANDS=ON
    -DFIREVISION_BUILD_TESTS=ON
)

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

_wipe_non_qnx_cache("${_build_dir}" "${_cache_file}" "${_matrix_qnx_arch}")

set(_mode_file "${_build_dir}/.momentics_mode")
set(_needs_configure TRUE)
if(EXISTS "${_cache_file}" AND EXISTS "${_mode_file}" AND EXISTS "${_build_dir}/Makefile")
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
        if(NOT EXISTS "${_build_dir}/Makefile")
            file(REMOVE "${_cache_file}")
            file(REMOVE_RECURSE "${_build_dir}/CMakeFiles")
        endif()
        message(FATAL_ERROR "CMake configure failed for '${CONFIG}' (exit=${_cfg_rc}).")
    endif()
    file(WRITE "${_mode_file}" "${_target_mode}\n")
endif()

if(ACTION STREQUAL "install")
    message(STATUS "FireVision Momentics: Installing '${CONFIG}' (${_target_mode})...")
    execute_process(
        COMMAND "${CMAKE_COMMAND}" --build "${_build_dir}" --target install --parallel
        WORKING_DIRECTORY "${FIREVISION_ROOT}"
        RESULT_VARIABLE _build_rc
    )
else()
    message(STATUS "FireVision Momentics: Building '${CONFIG}' (${_target_mode})...")
    execute_process(
        COMMAND "${CMAKE_COMMAND}" --build "${_build_dir}" --parallel
        WORKING_DIRECTORY "${FIREVISION_ROOT}"
        RESULT_VARIABLE _build_rc
    )
endif()
if(NOT _build_rc EQUAL 0)
    message(FATAL_ERROR "CMake ${ACTION} failed for '${CONFIG}' (exit=${_build_rc}).")
endif()
