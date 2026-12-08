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
