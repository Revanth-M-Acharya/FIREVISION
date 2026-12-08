add_executable(phase0_foundation_test phase0_foundation_test.cpp)
target_include_directories(phase0_foundation_test PRIVATE "${CMAKE_SOURCE_DIR}")
target_link_libraries(phase0_foundation_test PRIVATE firevision_phase0_metadata)
add_test(NAME phase0_foundation_test COMMAND phase0_foundation_test)

add_executable(phase1_logger_test phase1_logger_test.cpp)
target_link_libraries(phase1_logger_test PRIVATE firevision_logger)
add_test(NAME phase1_logger_test COMMAND phase1_logger_test)

add_executable(phase1_config_test phase1_config_test.cpp)
target_compile_definitions(phase1_config_test PRIVATE FIREVISION_SOURCE_DIR="${CMAKE_SOURCE_DIR}")
target_link_libraries(phase1_config_test PRIVATE firevision_config)
add_test(NAME phase1_config_test COMMAND phase1_config_test)

add_executable(phase1_ipc_and_services_test phase1_ipc_and_services_test.cpp)
target_compile_definitions(phase1_ipc_and_services_test PRIVATE FIREVISION_SOURCE_DIR="${CMAKE_SOURCE_DIR}")
target_link_libraries(phase1_ipc_and_services_test
    PRIVATE
        firevision_building_state_lib
        firevision_logger_service_lib
        firevision_health_monitor_lib
        firevision_config_service_lib
        firevision_ipc_service_lib
)
add_test(NAME phase1_ipc_and_services_test COMMAND phase1_ipc_and_services_test)

add_executable(phase1_5_architecture_test phase1_5_architecture_test.cpp)
target_include_directories(phase1_5_architecture_test PRIVATE "${CMAKE_SOURCE_DIR}")
target_link_libraries(phase1_5_architecture_test
    PRIVATE
        firevision_domain
        firevision_time
        firevision_errors
        firevision_diagnostics
        firevision_events
        firevision_interfaces
)
add_test(NAME phase1_5_architecture_test COMMAND phase1_5_architecture_test)

add_executable(phase1_6_foundation_test phase1_6_foundation_test.cpp)
target_include_directories(phase1_6_foundation_test PRIVATE "${CMAKE_SOURCE_DIR}")
target_link_libraries(phase1_6_foundation_test
    PRIVATE
        firevision_units
        firevision_geometry
        firevision_state_machine
        firevision_graph
        firevision_spatial
        firevision_serialization
        firevision_validation
        firevision_algorithms
)
add_test(NAME phase1_6_foundation_test COMMAND phase1_6_foundation_test)

add_executable(phase2_1_1_building_identity_test phase2_1_1_building_identity_test.cpp)
target_link_libraries(phase2_1_1_building_identity_test PRIVATE firevision_building_state_lib)
add_test(NAME phase2_1_1_building_identity_test COMMAND phase2_1_1_building_identity_test)

add_executable(phase2_1_2_floors_test phase2_1_2_floors_test.cpp)
target_link_libraries(phase2_1_2_floors_test PRIVATE firevision_building_state_lib)
add_test(NAME phase2_1_2_floors_test COMMAND phase2_1_2_floors_test)

add_executable(phase2_1_3_rooms_test phase2_1_3_rooms_test.cpp)
target_link_libraries(phase2_1_3_rooms_test PRIVATE firevision_building_state_lib)
add_test(NAME phase2_1_3_rooms_test COMMAND phase2_1_3_rooms_test)

add_executable(phase2_1_4_infrastructure_test phase2_1_4_infrastructure_test.cpp)
target_link_libraries(phase2_1_4_infrastructure_test PRIVATE firevision_building_state_lib)
add_test(NAME phase2_1_4_infrastructure_test COMMAND phase2_1_4_infrastructure_test)

add_executable(phase2_1_5_zones_test phase2_1_5_zones_test.cpp)
target_link_libraries(phase2_1_5_zones_test PRIVATE firevision_building_state_lib)
add_test(NAME phase2_1_5_zones_test COMMAND phase2_1_5_zones_test)

add_executable(phase2_1_6_building_graph_test phase2_1_6_building_graph_test.cpp)
target_link_libraries(phase2_1_6_building_graph_test PRIVATE firevision_building_state_lib)
add_test(NAME phase2_1_6_building_graph_test COMMAND phase2_1_6_building_graph_test)

add_executable(phase2_1_7_validation_test phase2_1_7_validation_test.cpp)
target_link_libraries(phase2_1_7_validation_test PRIVATE firevision_building_state_lib)
add_test(NAME phase2_1_7_validation_test COMMAND phase2_1_7_validation_test)

add_executable(phase2_1_8_integration_test phase2_1_8_integration_test.cpp)
target_compile_definitions(phase2_1_8_integration_test PRIVATE FIREVISION_SOURCE_DIR="${CMAKE_SOURCE_DIR}")
target_link_libraries(phase2_1_8_integration_test PRIVATE firevision_building_state_lib)
add_test(NAME phase2_1_8_integration_test COMMAND phase2_1_8_integration_test)

add_executable(phase2_2_dynamic_state_test phase2_2_dynamic_state_test.cpp)
target_link_libraries(phase2_2_dynamic_state_test PRIVATE firevision_building_state_lib)
add_test(NAME phase2_2_dynamic_state_test COMMAND phase2_2_dynamic_state_test)

add_executable(phase2_3_sensor_layer_test phase2_3_sensor_layer_test.cpp)
target_link_libraries(phase2_3_sensor_layer_test PRIVATE firevision_building_state_lib)
add_test(NAME phase2_3_sensor_layer_test COMMAND phase2_3_sensor_layer_test)

add_executable(phase2_4_environment_model_test phase2_4_environment_model_test.cpp)
target_link_libraries(phase2_4_environment_model_test PRIVATE firevision_building_state_lib)
add_test(NAME phase2_4_environment_model_test COMMAND phase2_4_environment_model_test)

add_executable(phase2_5_world_state_manager_test phase2_5_world_state_manager_test.cpp)
target_link_libraries(phase2_5_world_state_manager_test PRIVATE firevision_building_state_lib)
add_test(NAME phase2_5_world_state_manager_test COMMAND phase2_5_world_state_manager_test)

add_executable(phase2_6_building_queries_test phase2_6_building_queries_test.cpp)
target_link_libraries(phase2_6_building_queries_test PRIVATE firevision_building_state_lib)
add_test(NAME phase2_6_building_queries_test COMMAND phase2_6_building_queries_test)

add_executable(phase2_7_persistence_test phase2_7_persistence_test.cpp)
target_link_libraries(phase2_7_persistence_test PRIVATE firevision_building_state_lib)
add_test(NAME phase2_7_persistence_test COMMAND phase2_7_persistence_test)
