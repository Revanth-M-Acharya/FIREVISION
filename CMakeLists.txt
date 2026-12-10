cmake_minimum_required(VERSION 3.23)

if(CMAKE_GENERATOR MATCHES "Visual Studio")
    message(FATAL_ERROR
        "Visual Studio generator ('${CMAKE_GENERATOR}') is prohibited. "
        "Configure FireVision using a native QNX preset ('cmake --preset qnx-sdp8-x86_64' "
        "or 'cmake --preset qnx-sdp8-aarch64') with Unix Makefiles.")
endif()

if(NOT DEFINED CMAKE_TOOLCHAIN_FILE)
    set(CMAKE_TOOLCHAIN_FILE
        "${CMAKE_CURRENT_SOURCE_DIR}/qnx/cmake/qnx-sdp8-toolchain.cmake"
        CACHE FILEPATH "QNX SDP 8.0 CMake Toolchain File" FORCE)
endif()

project(
    FireVision
    VERSION 0.1.0
    DESCRIPTION "FireVision Emergency Mission Orchestration Platform (QNX SDP 8.0)"
    LANGUAGES C CXX
)

option(FIREVISION_BUILD_TESTS "Build QNX verification test executables" ON)
option(FIREVISION_WARNINGS_AS_ERRORS "Treat compiler warnings as errors on owned targets" ON)

if(WIN32 OR MSVC)
    message(FATAL_ERROR
        "MSVC and Windows host builds are unsupported. Configure with QNX SDP 8.0 "
        "('cmake --preset qnx-sdp8-x86_64' or 'cmake --preset qnx-sdp8-aarch64').")
endif()

if(NOT CMAKE_SYSTEM_NAME STREQUAL "QNX")
    message(FATAL_ERROR
        "Target platform is '${CMAKE_SYSTEM_NAME}', not 'QNX'. "
        "Native QNX SDP 8.0 cross-compilation via qnx/cmake/qnx-sdp8-toolchain.cmake is mandatory.")
endif()

if(NOT CMAKE_CXX_COMPILER_ID STREQUAL "QCC")
    message(FATAL_ERROR
        "Unsupported C++ compiler '${CMAKE_CXX_COMPILER_ID}' (${CMAKE_CXX_COMPILER}). "
        "FireVision requires the QNX SDP 8.0 q++ compiler (QCC).")
endif()

if(CMAKE_SOURCE_DIR STREQUAL CMAKE_BINARY_DIR)
    message(FATAL_ERROR
        "In-source builds are prohibited. Use an out-of-source build directory (e.g. build/qnx-sdp8-x86_64).")
endif()

# Enforce C++17 across all QNX targets without compiler-specific extensions.
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

include(GNUInstallDirs)

add_library(firevision_compiler_options INTERFACE)
target_compile_features(firevision_compiler_options INTERFACE cxx_std_17)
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

# Build metadata interface target anchored to QNX SDP 8.0
add_library(firevision_phase0_metadata INTERFACE)
target_link_libraries(firevision_phase0_metadata INTERFACE firevision_compiler_options)
target_compile_definitions(firevision_phase0_metadata INTERFACE FIREVISION_TARGET_QNX=1)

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

# Native QNX Neutrino OS services
add_subdirectory(qnx/building-state)
add_subdirectory(qnx/logger)
add_subdirectory(qnx/watchdog)
add_subdirectory(qnx/config-service)
add_subdirectory(qnx/ipc-service)

configure_file(
    "${CMAKE_CURRENT_SOURCE_DIR}/config/development.conf"
    "${CMAKE_BINARY_DIR}/config/development.conf"
    COPYONLY
)
configure_file(
    "${CMAKE_CURRENT_SOURCE_DIR}/config/production.conf.example"
    "${CMAKE_BINARY_DIR}/config/production.conf.example"
    COPYONLY
)

install(
    TARGETS
        BuildingStateService
        LoggerService
        HealthMonitorService
        ConfigurationService
        IPCService
    RUNTIME DESTINATION "${CMAKE_INSTALL_BINDIR}"
)
install(
    FILES
        "${CMAKE_CURRENT_SOURCE_DIR}/config/development.conf"
        "${CMAKE_CURRENT_SOURCE_DIR}/config/production.conf.example"
    DESTINATION "${CMAKE_INSTALL_SYSCONFDIR}/firevision"
)

if(FIREVISION_BUILD_TESTS)
    configure_file(
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/synthetic_building_v1.json"
        "${CMAKE_BINARY_DIR}/tests/fixtures/synthetic_building_v1.json"
        COPYONLY
    )
    install(
        FILES "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/synthetic_building_v1.json"
        DESTINATION "${CMAKE_INSTALL_DATADIR}/firevision/tests/fixtures"
    )
    include(CTest)
    enable_testing()
    add_subdirectory(tests)
endif()
