add_library(firevision_algorithms INTERFACE)

target_include_directories(firevision_algorithms
    INTERFACE
        "${CMAKE_CURRENT_SOURCE_DIR}/include"
)

target_link_libraries(firevision_algorithms
    INTERFACE
        firevision_compiler_options
        firevision_domain
        firevision_geometry
        firevision_graph
        firevision_units
)
