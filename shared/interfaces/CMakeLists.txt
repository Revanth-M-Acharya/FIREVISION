add_library(firevision_interfaces INTERFACE)

target_include_directories(firevision_interfaces
    INTERFACE
        "${CMAKE_CURRENT_SOURCE_DIR}/include"
)

target_link_libraries(firevision_interfaces
    INTERFACE
        firevision_compiler_options
        firevision_domain
        firevision_diagnostics
        firevision_time
)
