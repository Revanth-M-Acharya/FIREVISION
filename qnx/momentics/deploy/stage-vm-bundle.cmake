# Cross-platform FireVision QNX VM Bundle Staging Script (Windows / macOS / Linux)
# Stages all 5 QNX service binaries, development.conf, and fixtures/ into build/deploy-stage/<preset>/
# matching the target VM /tmp/firevision/ layout.
#
# Usage:
#   cmake -DPRESET=qnx-sdp8-x86_64 -P qnx/momentics/deploy/stage-vm-bundle.cmake

cmake_minimum_required(VERSION 3.23)

if(NOT DEFINED PRESET OR "${PRESET}" STREQUAL "")
    set(PRESET "qnx-sdp8-x86_64")
endif()

get_filename_component(_deploy_dir "${CMAKE_CURRENT_LIST_DIR}" REALPATH)
get_filename_component(_momentics_dir "${_deploy_dir}" DIRECTORY)
get_filename_component(_qnx_dir "${_momentics_dir}" DIRECTORY)
get_filename_component(_repo_root "${_qnx_dir}" DIRECTORY)

set(_bdir "${_repo_root}/build/${PRESET}")
set(_stage_dir "${_repo_root}/build/deploy-stage/${PRESET}")

file(MAKE_DIRECTORY "${_stage_dir}")
file(MAKE_DIRECTORY "${_stage_dir}/fixtures")

set(_services
    "qnx/logger/LoggerService"
    "qnx/config-service/ConfigurationService"
    "qnx/ipc-service/IPCService"
    "qnx/building-state/BuildingStateService"
    "qnx/watchdog/HealthMonitorService"
)

foreach(_rel IN LISTS _services)
    set(_src "${_bdir}/${_rel}")
    if(NOT EXISTS "${_src}")
        message(FATAL_ERROR "Missing built binary: ${_src}. Run: cmake --build --preset ${PRESET} --parallel")
    endif()
    file(COPY "${_src}" DESTINATION "${_stage_dir}"
         FILE_PERMISSIONS OWNER_READ OWNER_WRITE OWNER_EXECUTE GROUP_READ GROUP_EXECUTE WORLD_READ WORLD_EXECUTE)
endforeach()

file(COPY "${_repo_root}/config/development.conf" DESTINATION "${_stage_dir}")
file(COPY "${_repo_root}/tests/fixtures/synthetic_building_v1.json" DESTINATION "${_stage_dir}/fixtures")

message(STATUS "STAGED_OK: VM bundle ready in ${_stage_dir}")
