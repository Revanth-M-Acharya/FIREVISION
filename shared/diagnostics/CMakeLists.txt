add_library(firevision_diagnostics INTERFACE)

target_include_directories(firevision_diagnostics
    INTERFACE
        "${CMAKE_CURRENT_SOURCE_DIR}/include"
)

target_link_libraries(firevision_diagnostics
    INTERFACE
        firevision_compiler_options
        firevision_time
)
