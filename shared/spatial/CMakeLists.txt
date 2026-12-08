add_library(firevision_spatial INTERFACE)

target_include_directories(firevision_spatial
    INTERFACE
        "${CMAKE_CURRENT_SOURCE_DIR}/include"
)

target_link_libraries(firevision_spatial
    INTERFACE
        firevision_compiler_options
        firevision_geometry
)
