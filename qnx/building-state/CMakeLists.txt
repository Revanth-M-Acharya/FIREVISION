add_library(firevision_building_state_lib STATIC
    src/building_state_service.cpp
    src/building_identity.cpp
    src/floor_model.cpp
    src/room_model.cpp
    src/infrastructure_model.cpp
    src/zone_model.cpp
    src/building_graph.cpp
    src/static_building_validator.cpp
    src/static_building_digital_model.cpp
    src/dynamic_building_state.cpp
    src/sensor_layer.cpp
    src/environment_model.cpp
    src/world_state_manager.cpp
    src/building_queries.cpp
    src/bsm_persistence.cpp
    src/delta_engine.cpp
    src/json_reader.cpp
    src/building_importer.cpp
    src/bsm_sensor_sink.cpp
    src/bsm_fusion_sink.cpp
    src/bsm_fire_predictor_bridge.cpp
    src/bsm_occupancy_bridge.cpp
    src/bsm_hazard_bridge.cpp
    src/bsm_firefighter_twin_bridge.cpp
)

target_include_directories(firevision_building_state_lib
    PUBLIC
        "${CMAKE_CURRENT_SOURCE_DIR}/include"
)

target_link_libraries(firevision_building_state_lib
    PUBLIC
        firevision_ipc
        firevision_domain
        firevision_geometry
        firevision_spatial
        firevision_graph
        firevision_units
        firevision_validation
        firevision_errors
        firevision_diagnostics
        firevision_events
        firevision_state_machine
        firevision_serialization
        firevision_time
        firevision_sensors
)

add_executable(BuildingStateService
    src/main.cpp
)

target_link_libraries(BuildingStateService
    PRIVATE
        firevision_building_state_lib
)
