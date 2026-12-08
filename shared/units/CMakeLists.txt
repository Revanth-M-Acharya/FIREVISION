add_library(firevision_units INTERFACE)

target_include_directories(firevision_units
    INTERFACE
        "${CMAKE_CURRENT_SOURCE_DIR}/include"
)

target_link_libraries(firevision_units
    INTERFACE
        firevision_compiler_options
)
