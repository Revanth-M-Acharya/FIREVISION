add_library(firevision_serialization INTERFACE)

target_include_directories(firevision_serialization
    INTERFACE
        "${CMAKE_CURRENT_SOURCE_DIR}/include"
        "${CMAKE_SOURCE_DIR}"
)

target_link_libraries(firevision_serialization
    INTERFACE
        firevision_compiler_options
)
