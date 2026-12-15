# Cross-platform FireVision QNX VM Bundle Staging Script (Windows / macOS / Linux)
# Stages all 5 QNX service binaries (from build/install/<preset>/bin or build/<preset>/qnx/...),
# development.conf, and fixtures/ into build/deploy-stage/<preset>/ matching /tmp/firevision/.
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
set(_install_bin "${_repo_root}/build/install/${PRESET}/bin")
set(_stage_dir "${_repo_root}/build/deploy-stage/${PRESET}")

file(MAKE_DIRECTORY "${_stage_dir}")
file(MAKE_DIRECTORY "${_stage_dir}/fixtures")

set(_service_names
    "LoggerService"
    "ConfigurationService"
    "IPCService"
    "BuildingStateService"
    "HealthMonitorService"
)
set(_service_rels
    "qnx/logger/LoggerService"
    "qnx/config-service/ConfigurationService"
    "qnx/ipc-service/IPCService"
    "qnx/building-state/BuildingStateService"
    "qnx/watchdog/HealthMonitorService"
)

list(LENGTH _service_names _count)
math(EXPR _last_idx "${_count} - 1")
foreach(_idx RANGE 0 ${_last_idx})
    list(GET _service_names ${_idx} _name)
    list(GET _service_rels ${_idx} _rel)

    set(_inst_src "${_install_bin}/${_name}")
    set(_build_src "${_bdir}/${_rel}")

    if(EXISTS "${_inst_src}")
        set(_src "${_inst_src}")
    elseif(EXISTS "${_build_src}")
        set(_src "${_build_src}")
    else()
        message(FATAL_ERROR
            "Missing built binary '${_name}'. Checked:\n"
            "  1) ${_inst_src}\n"
            "  2) ${_build_src}\n"
            "Run: cmake --build --preset ${PRESET} --parallel")
    endif()

    file(COPY "${_src}" DESTINATION "${_stage_dir}"
         FILE_PERMISSIONS OWNER_READ OWNER_WRITE OWNER_EXECUTE GROUP_READ GROUP_EXECUTE WORLD_READ WORLD_EXECUTE)
    message(STATUS "Staged ${_name} <- ${_src}")
endforeach()

file(COPY "${_repo_root}/config/development.conf" DESTINATION "${_stage_dir}")
file(COPY "${_repo_root}/tests/fixtures/synthetic_building_v1.json" DESTINATION "${_stage_dir}/fixtures")

message(STATUS "STAGED_OK: All 5 QNX services + development.conf + fixtures/ ready in ${_stage_dir}")
