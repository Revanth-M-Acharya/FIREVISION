add_library(firevision_config STATIC
    src/config.cpp
    src/config_locator.cpp
)

target_include_directories(firevision_config
    PUBLIC
        "${CMAKE_CURRENT_SOURCE_DIR}/include"
    PRIVATE
        "${CMAKE_BINARY_DIR}/generated/include"
)

set(_fv_install_prefix "/opt/firevision")
if(DEFINED CMAKE_INSTALL_PREFIX AND NOT CMAKE_INSTALL_PREFIX STREQUAL "")
    string(REGEX MATCH "^[A-Za-z]:" _fv_win_drive "${CMAKE_INSTALL_PREFIX}")
    if(NOT _fv_win_drive
       AND NOT CMAKE_INSTALL_PREFIX MATCHES "^/(Users|home)/"
       AND NOT CMAKE_INSTALL_PREFIX MATCHES "OneDrive|Desktop|\\\\")
        set(_fv_install_prefix "${CMAKE_INSTALL_PREFIX}")
    endif()
endif()

set(_fv_sysconfdir "etc")
if(DEFINED CMAKE_INSTALL_SYSCONFDIR AND NOT CMAKE_INSTALL_SYSCONFDIR STREQUAL "")
    set(_fv_sysconfdir "${CMAKE_INSTALL_SYSCONFDIR}")
endif()

target_compile_definitions(firevision_config
    PRIVATE
        FIREVISION_INSTALL_PREFIX="${_fv_install_prefix}"
        FIREVISION_INSTALL_SYSCONFDIR="${_fv_sysconfdir}"
        FIREVISION_BUILD_HOST_OS="${CMAKE_HOST_SYSTEM_NAME}"
)

target_link_libraries(firevision_config
    PUBLIC
        firevision_core
)
