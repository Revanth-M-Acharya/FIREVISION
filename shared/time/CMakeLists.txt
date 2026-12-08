add_library(firevision_time STATIC
    src/time.cpp
    src/time_sync.cpp
)

target_include_directories(firevision_time
    PUBLIC
        "${CMAKE_CURRENT_SOURCE_DIR}/include"
)

target_link_libraries(firevision_time
    PUBLIC
        firevision_compiler_options
)
