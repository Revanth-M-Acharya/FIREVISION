add_library(firevision_core STATIC
    src/service_base.cpp
    src/ownership.cpp
)

target_include_directories(firevision_core
    PUBLIC
        "${CMAKE_CURRENT_SOURCE_DIR}/include"
        "${CMAKE_SOURCE_DIR}"
)

target_link_libraries(firevision_core
    PUBLIC
        firevision_compiler_options
)
