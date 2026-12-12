add_library(firevision_simulation STATIC
    src/scenario/scenario_types.cpp
    src/scenario/scenario_engine.cpp
    src/events/event_injection_types.cpp
    src/events/event_injection_engine.cpp
    src/virtual_sensors/virtual_sensor_types.cpp
    src/virtual_sensors/virtual_sensor_simulator.cpp
    src/humans/human_behavior_types.cpp
    src/humans/human_behavior_simulator.cpp
    src/physics/fire_dynamics_types.cpp
    src/physics/fire_dynamics_simulator.cpp
    src/timeline/emergency_timeline_types.cpp
    src/timeline/emergency_timeline_engine.cpp
)

target_include_directories(firevision_simulation
    PUBLIC
        "${CMAKE_CURRENT_SOURCE_DIR}/include"
)

target_link_libraries(firevision_simulation
    PUBLIC
        firevision_compiler_options
        firevision_core
        firevision_logger
        firevision_domain
        firevision_geometry
        firevision_units
        firevision_spatial
        firevision_graph
        firevision_time
        firevision_events
        firevision_interfaces
        firevision_serialization
        firevision_validation
        firevision_diagnostics
        firevision_sensors
)
