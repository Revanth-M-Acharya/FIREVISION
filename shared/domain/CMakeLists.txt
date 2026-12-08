add_library(firevision_domain INTERFACE)

target_include_directories(firevision_domain
    INTERFACE
        "${CMAKE_CURRENT_SOURCE_DIR}/include"
)

target_link_libraries(firevision_domain
    INTERFACE
        firevision_compiler_options
)
