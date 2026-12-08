add_library(firevision_health_monitor_lib STATIC
    src/health_monitor_service.cpp
)

target_include_directories(firevision_health_monitor_lib
    PUBLIC
        "${CMAKE_CURRENT_SOURCE_DIR}/include"
)

target_link_libraries(firevision_health_monitor_lib
    PUBLIC
        firevision_ipc
)

add_executable(HealthMonitorService
    src/main.cpp
)

target_link_libraries(HealthMonitorService
    PRIVATE
        firevision_health_monitor_lib
)
