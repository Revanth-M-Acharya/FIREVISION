add_library(firevision_events INTERFACE)

target_include_directories(firevision_events
    INTERFACE
        "${CMAKE_CURRENT_SOURCE_DIR}/include"
)

target_link_libraries(firevision_events
    INTERFACE
        firevision_compiler_options
        firevision_time
)
