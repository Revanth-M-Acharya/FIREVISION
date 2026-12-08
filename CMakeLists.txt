cmake_minimum_required(VERSION 3.23)

project(
    FireVision
    VERSION 0.1.0
    DESCRIPTION "FireVision Emergency Mission Orchestration Platform (Phase 0 Foundation)"
    LANGUAGES CXX
)

# Enforce explicit QNX vs. host-only build selection (never silently treat host as QNX).
option(
    FIREVISION_ALLOW_HOST_TOOLS_ONLY
    "Explicitly allow host-only non-QNX build for Phase 0 checks (does NOT prove QNX compatibility)"
    OFF
)
option(FIREVISION_BUILD_TESTS "Build Phase 0 foundation tests" ON)
option(FIREVISION_WARNINGS_AS_ERRORS "Treat compiler warnings as errors on owned targets" ON)

if(NOT CMAKE_SYSTEM_NAME STREQUAL "QNX" AND NOT FIREVISION_ALLOW_HOST_TOOLS_ONLY)
    message(FATAL_ERROR
        "Target platform is '${CMAKE_SYSTEM_NAME}', not QNX. "
        "Configure with a QNX SDP 8.0 toolchain (-DCMAKE_TOOLCHAIN_FILE=qnx/cmake/qnx-sdp8-toolchain.cmake) "
        "or explicitly opt into a non-target host-only check via -DFIREVISION_ALLOW_HOST_TOOLS_ONLY=ON "
        "(or 'cmake --preset host-only-debug').")
endif()

if(CMAKE_SOURCE_DIR STREQUAL CMAKE_BINARY_DIR)
    message(FATAL_ERROR
        "In-source builds are prohibited. Use an out-of-source build directory (e.g. build/host-debug).")
endif()

# C++17 baseline (must be confirmed against the pinned QNX SDP 8.0 toolchain profile).
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_library(firevision_compiler_options INTERFACE)
target_compile_features(firevision_compiler_options INTERFACE cxx_std_17)

if(CMAKE_CXX_COMPILER_ID MATCHES "Clang|GNU|QCC")
    target_compile_options(
        firevision_compiler_options
        INTERFACE
            -Wall
            -Wextra
            -Wpedantic
            -Wconversion
            -Wsign-conversion
            -Wshadow
    )
    if(FIREVISION_WARNINGS_AS_ERRORS)
        target_compile_options(firevision_compiler_options INTERFACE -Werror)
    endif()
endif()

# Phase 0 build metadata target (non-operational; no service logic in Phase 0).
add_library(firevision_phase0_metadata INTERFACE)
target_link_libraries(firevision_phase0_metadata INTERFACE firevision_compiler_options)

if(CMAKE_SYSTEM_NAME STREQUAL "QNX")
    target_compile_definitions(firevision_phase0_metadata INTERFACE FIREVISION_TARGET_QNX=1)
else()
    target_compile_definitions(firevision_phase0_metadata INTERFACE FIREVISION_TARGET_QNX=0)
endif()

# Phase 1.6 mathematical & algorithmic foundation libraries (bottom-up dependency order)
add_subdirectory(shared/units)
add_subdirectory(shared/geometry)

# Phase 1.5 architecture hardening libraries
add_subdirectory(shared/domain)
add_subdirectory(shared/time)
add_subdirectory(shared/errors)
add_subdirectory(shared/diagnostics)
add_subdirectory(shared/events)
add_subdirectory(shared/interfaces)
add_subdirectory(shared/state_machine)
add_subdirectory(shared/graph)
add_subdirectory(shared/spatial)
add_subdirectory(shared/serialization)
add_subdirectory(shared/validation)
add_subdirectory(shared/algorithms)

# Phase 1 shared infrastructure libraries
add_subdirectory(shared/core)
add_subdirectory(shared/logger)
add_subdirectory(shared/config)
add_subdirectory(shared/ipc)

# Phase 1 independent native QNX services
add_subdirectory(qnx/building-state)
add_subdirectory(qnx/logger)
add_subdirectory(qnx/watchdog)
add_subdirectory(qnx/config-service)
add_subdirectory(qnx/ipc-service)

if(FIREVISION_BUILD_TESTS)
    include(CTest)
    enable_testing()
    add_subdirectory(tests)
endif()
