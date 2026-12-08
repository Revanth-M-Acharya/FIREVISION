add_library(firevision_graph INTERFACE)

target_include_directories(firevision_graph
    INTERFACE
        "${CMAKE_CURRENT_SOURCE_DIR}/include"
)

target_link_libraries(firevision_graph
    INTERFACE
        firevision_compiler_options
)
