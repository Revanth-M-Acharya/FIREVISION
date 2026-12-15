# Cross-platform QNX Momentics Preflight Check (Windows / macOS / Linux)
# Usage: cmake -DPRESET=qnx-sdp8-x86_64 -P qnx/momentics/launches/preflight-check.cmake

cmake_minimum_required(VERSION 3.23)

if(NOT DEFINED PRESET OR "${PRESET}" STREQUAL "")
    set(PRESET "qnx-sdp8-x86_64")
endif()

get_filename_component(_launches_dir "${CMAKE_CURRENT_LIST_DIR}" REALPATH)
get_filename_component(_momentics_dir "${_launches_dir}" DIRECTORY)
get_filename_component(_qnx_dir "${_momentics_dir}" DIRECTORY)
get_filename_component(_repo_root "${_qnx_dir}" DIRECTORY)

set(_bdir "${_repo_root}/build/${PRESET}")

set(_services
    "qnx/logger/LoggerService"
    "qnx/config-service/ConfigurationService"
    "qnx/ipc-service/IPCService"
    "qnx/building-state/BuildingStateService"
    "qnx/watchdog/HealthMonitorService"
)

set(_missing 0)
foreach(_rel IN LISTS _services)
    set(_bin "${_bdir}/${_rel}")
    if(NOT EXISTS "${_bin}")
        message(WARNING "FAILURE_DETECTED: Missing built binary ${_bin} (build preset '${PRESET}' first)")
        math(EXPR _missing "${_missing} + 1")
    endif()
endforeach()

if(NOT EXISTS "${_repo_root}/config/development.conf")
    message(FATAL_ERROR "FAILURE_DETECTED: Missing required runtime config ${_repo_root}/config/development.conf")
endif()

if(_missing GREATER 0)
    message(FATAL_ERROR "FAILURE_DETECTED: ${_missing} service binary(ies) missing in ${_bdir}. Run: cmake --build --preset ${PRESET} --parallel")
endif()

message(STATUS "PREFLIGHT_OK: All 5 QNX services and config verified in ${_bdir}")
