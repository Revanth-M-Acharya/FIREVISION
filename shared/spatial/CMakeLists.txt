add_library(firevision_spatial STATIC
    src/spatial.cpp
)

target_include_directories(firevision_spatial
    PUBLIC
        "${CMAKE_CURRENT_SOURCE_DIR}/include"
)

target_link_libraries(firevision_spatial
    PUBLIC
        firevision_compiler_options
        firevision_geometry
)
