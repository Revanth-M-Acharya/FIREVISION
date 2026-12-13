add_library(firevision_mission STATIC
    src/domain/mission_domain_types.cpp
    src/domain/mission_codec.cpp
    src/victim/victim_strategy.cpp
    src/victim/victim_prioritization_engine.cpp
    src/assignment/assignment_strategy.cpp
    src/assignment/firefighter_assignment_engine.cpp
    src/routing/route_strategy.cpp
    src/routing/safe_route_planner.cpp
    src/planner/mission_planner.cpp
    src/lifecycle/mission_lifecycle_manager.cpp
)

target_include_directories(firevision_mission
    PUBLIC
        "${CMAKE_CURRENT_SOURCE_DIR}/include"
)

target_link_libraries(firevision_mission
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
        firevision_digital_twin
        firevision_simulation
)
