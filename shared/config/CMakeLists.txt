add_library(firevision_config STATIC
    src/config.cpp
)

target_include_directories(firevision_config
    PUBLIC
        "${CMAKE_CURRENT_SOURCE_DIR}/include"
)

target_link_libraries(firevision_config
    PUBLIC
        firevision_core
)
