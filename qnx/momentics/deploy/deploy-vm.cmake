# Cross-platform FireVision QNX VM Deploy Script (Windows / macOS / Linux)
# Usage:
#   cmake -DPRESET=qnx-sdp8-x86_64 -DTARGET=root@<VM_IP> -P qnx/momentics/deploy/deploy-vm.cmake

cmake_minimum_required(VERSION 3.23)

if(NOT DEFINED PRESET OR "${PRESET}" STREQUAL "")
    set(PRESET "qnx-sdp8-x86_64")
endif()

get_filename_component(_deploy_dir "${CMAKE_CURRENT_LIST_DIR}" REALPATH)
get_filename_component(_momentics_dir "${_deploy_dir}" DIRECTORY)
get_filename_component(_qnx_dir "${_momentics_dir}" DIRECTORY)
get_filename_component(_repo_root "${_qnx_dir}" DIRECTORY)

include("${_deploy_dir}/stage-vm-bundle.cmake")

if(NOT DEFINED TARGET OR "${TARGET}" STREQUAL "")
    if(DEFINED ENV{QNX_SSH_TARGET} AND NOT "$ENV{QNX_SSH_TARGET}" STREQUAL "")
        set(TARGET "$ENV{QNX_SSH_TARGET}")
    endif()
endif()

if(NOT DEFINED REMOTE_DIR OR "${REMOTE_DIR}" STREQUAL "")
    set(REMOTE_DIR "/tmp/firevision")
endif()

if(NOT DEFINED TARGET OR "${TARGET}" STREQUAL "")
    message(STATUS "DEPLOY_STAGED_ONLY: Set QNX_SSH_TARGET=<user@vm_ip> or pass -DTARGET=<user@vm_ip> to upload to ${REMOTE_DIR} on the QNX VM.")
    return()
endif()

message(STATUS "Deploying bundle to ${TARGET}:${REMOTE_DIR} ...")
execute_process(
    COMMAND ssh -o StrictHostKeyChecking=accept-new "${TARGET}" "mkdir -p ${REMOTE_DIR}/fixtures"
    RESULT_VARIABLE _rc
)
if(NOT _rc EQUAL 0)
    message(FATAL_ERROR "ssh mkdir failed for ${TARGET}:${REMOTE_DIR} (exit=${_rc})")
endif()

execute_process(
    COMMAND scp -o StrictHostKeyChecking=accept-new
        "${_stage_dir}/LoggerService"
        "${_stage_dir}/ConfigurationService"
        "${_stage_dir}/IPCService"
        "${_stage_dir}/BuildingStateService"
        "${_stage_dir}/HealthMonitorService"
        "${_stage_dir}/development.conf"
        "${TARGET}:${REMOTE_DIR}/"
    RESULT_VARIABLE _rc
)
if(NOT _rc EQUAL 0)
    message(FATAL_ERROR "scp service binaries failed for ${TARGET}:${REMOTE_DIR} (exit=${_rc})")
endif()

execute_process(
    COMMAND scp -o StrictHostKeyChecking=accept-new
        "${_stage_dir}/fixtures/synthetic_building_v1.json"
        "${TARGET}:${REMOTE_DIR}/fixtures/"
    RESULT_VARIABLE _rc
)
if(NOT _rc EQUAL 0)
    message(FATAL_ERROR "scp fixtures failed for ${TARGET}:${REMOTE_DIR}/fixtures (exit=${_rc})")
endif()

execute_process(
    COMMAND ssh -o StrictHostKeyChecking=accept-new "${TARGET}"
        "chmod +x ${REMOTE_DIR}/LoggerService ${REMOTE_DIR}/ConfigurationService ${REMOTE_DIR}/IPCService ${REMOTE_DIR}/BuildingStateService ${REMOTE_DIR}/HealthMonitorService && ls -la ${REMOTE_DIR}"
    RESULT_VARIABLE _rc
)
if(NOT _rc EQUAL 0)
    message(FATAL_ERROR "ssh chmod failed on ${TARGET}:${REMOTE_DIR} (exit=${_rc})")
endif()

message(STATUS "DEPLOY_OK: All 5 QNX services deployed and marked executable in ${TARGET}:${REMOTE_DIR}")
