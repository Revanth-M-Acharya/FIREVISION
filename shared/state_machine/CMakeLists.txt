add_library(firevision_state_machine INTERFACE)

target_include_directories(firevision_state_machine
    INTERFACE
        "${CMAKE_CURRENT_SOURCE_DIR}/include"
)

target_link_libraries(firevision_state_machine
    INTERFACE
        firevision_compiler_options
        firevision_time
)
