add_library(firevision_logger STATIC
    src/logger.cpp
)

target_include_directories(firevision_logger
    PUBLIC
        "${CMAKE_CURRENT_SOURCE_DIR}/include"
)

target_link_libraries(firevision_logger
    PUBLIC
        firevision_core
)
