add_library(firevision_sensors STATIC
    src/sensor_types.cpp
    src/sensor_device.cpp
    src/sensor_validation.cpp
    src/sensor_factory.cpp
    src/sensor_registry.cpp
    src/sensor_event_types.cpp
    src/sensor_event_bus.cpp
    src/sensor_event_publisher.cpp
    src/sensor_fusion_types.cpp
    src/sensor_fusion_engine.cpp
    src/sensor_configuration.cpp
    src/sensor_serialization.cpp
    src/sensor_persistence.cpp
    src/sensor_manager.cpp
)

target_include_directories(firevision_sensors
    PUBLIC
        "${CMAKE_CURRENT_SOURCE_DIR}/include"
)

target_link_libraries(firevision_sensors
    PUBLIC
        firevision_compiler_options
        firevision_core
        firevision_config
        firevision_logger
        firevision_domain
        firevision_geometry
        firevision_units
        firevision_time
        firevision_events
        firevision_interfaces
        firevision_serialization
        firevision_validation
        firevision_diagnostics
)
