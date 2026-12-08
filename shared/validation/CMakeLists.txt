add_library(firevision_validation INTERFACE)

target_include_directories(firevision_validation
    INTERFACE
        "${CMAKE_CURRENT_SOURCE_DIR}/include"
)

target_link_libraries(firevision_validation
    INTERFACE
        firevision_compiler_options
        firevision_errors
)
