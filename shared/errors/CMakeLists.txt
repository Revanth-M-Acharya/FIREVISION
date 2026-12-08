add_library(firevision_errors INTERFACE)

target_include_directories(firevision_errors
    INTERFACE
        "${CMAKE_CURRENT_SOURCE_DIR}/include"
)

target_link_libraries(firevision_errors
    INTERFACE
        firevision_compiler_options
        firevision_time
)
