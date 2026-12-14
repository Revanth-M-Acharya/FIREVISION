cmake_minimum_required(VERSION 3.23)

if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    get_filename_component(_fv_repo_root "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)

    if(NOT DEFINED CMAKE_TOOLCHAIN_FILE)
        set(CMAKE_TOOLCHAIN_FILE
            "${_fv_repo_root}/qnx/cmake/qnx-sdp8-toolchain.cmake"
            CACHE FILEPATH "QNX SDP 8.0 CMake Toolchain File" FORCE)
    endif()

    project(
        HealthMonitorService
        VERSION 0.1.0
        DESCRIPTION "FireVision Health Monitor / Watchdog Service (QNX SDP 8.0)"
        LANGUAGES C CXX
    )

    set(CMAKE_CXX_STANDARD 17)
    set(CMAKE_CXX_STANDARD_REQUIRED ON)
    set(CMAKE_CXX_EXTENSIONS OFF)

    include(GNUInstallDirs)

    set(_fv_src_conf "${_fv_repo_root}/config/development.conf")
    set(_fv_out_conf "${CMAKE_BINARY_DIR}/generated/include/firevision/config/generated_default_config.hpp")
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${_fv_src_conf}")
    file(READ "${_fv_src_conf}" _hex_bytes HEX)
    string(LENGTH "${_hex_bytes}" _hex_len)
    math(EXPR _byte_count "${_hex_len} / 2")
    string(REGEX REPLACE "([0-9a-f][0-9a-f])" "0x\\1U," _c_array "${_hex_bytes}")
    string(REGEX REPLACE ",$" "" _c_array "${_c_array}")
    get_filename_component(_out_dir "${_fv_out_conf}" DIRECTORY)
    file(MAKE_DIRECTORY "${_out_dir}")
    file(WRITE "${_fv_out_conf}"
"#ifndef FIREVISION_GENERATED_DEFAULT_CONFIG_HPP
#define FIREVISION_GENERATED_DEFAULT_CONFIG_HPP

#include <cstddef>

namespace firevision::config::detail {

inline constexpr std::size_t kGeneratedDefaultConfigSize = ${_byte_count}U;
inline constexpr unsigned char kGeneratedDefaultConfigBytes[${_byte_count}U] = {
    ${_c_array}
};

} // namespace firevision::config::detail

#endif // FIREVISION_GENERATED_DEFAULT_CONFIG_HPP
")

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
            -Werror
    )

    add_subdirectory("${_fv_repo_root}/shared/core" "${CMAKE_CURRENT_BINARY_DIR}/shared_core")
    add_subdirectory("${_fv_repo_root}/shared/logger" "${CMAKE_CURRENT_BINARY_DIR}/shared_logger")
    add_subdirectory("${_fv_repo_root}/shared/config" "${CMAKE_CURRENT_BINARY_DIR}/shared_config")
    add_subdirectory("${_fv_repo_root}/shared/ipc" "${CMAKE_CURRENT_BINARY_DIR}/shared_ipc")
endif()

add_library(firevision_health_monitor_lib STATIC
    src/health_monitor_service.cpp
)

target_include_directories(firevision_health_monitor_lib
    PUBLIC
        "${CMAKE_CURRENT_SOURCE_DIR}/include"
)

target_link_libraries(firevision_health_monitor_lib
    PUBLIC
        firevision_ipc
)

add_executable(HealthMonitorService
    src/main.cpp
)

target_link_libraries(HealthMonitorService
    PRIVATE
        firevision_health_monitor_lib
)

if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    install(
        TARGETS HealthMonitorService
        RUNTIME DESTINATION "${CMAKE_INSTALL_BINDIR}"
    )
endif()
