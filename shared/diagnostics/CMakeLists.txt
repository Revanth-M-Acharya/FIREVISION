add_library(firevision_diagnostics STATIC
    src/profiler.cpp
)

target_include_directories(firevision_diagnostics
    PUBLIC
        "${CMAKE_CURRENT_SOURCE_DIR}/include"
)

target_link_libraries(firevision_diagnostics
    PUBLIC
        firevision_compiler_options
        firevision_time
)
