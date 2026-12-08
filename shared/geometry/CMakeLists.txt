add_library(firevision_geometry INTERFACE)

target_include_directories(firevision_geometry
    INTERFACE
        "${CMAKE_CURRENT_SOURCE_DIR}/include"
)

target_link_libraries(firevision_geometry
    INTERFACE
        firevision_compiler_options
        firevision_units
)
