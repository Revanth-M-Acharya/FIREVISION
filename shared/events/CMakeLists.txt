add_library(firevision_events STATIC
    src/event_bus.cpp
)

target_include_directories(firevision_events
    PUBLIC
        "${CMAKE_CURRENT_SOURCE_DIR}/include"
)

target_link_libraries(firevision_events
    PUBLIC
        firevision_compiler_options
        firevision_time
)
