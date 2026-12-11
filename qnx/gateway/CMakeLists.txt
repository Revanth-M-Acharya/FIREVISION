add_library(firevision_qnx_gateway STATIC
    src/twin_gateway_service.cpp
)

target_include_directories(firevision_qnx_gateway
    PUBLIC
        "${CMAKE_CURRENT_SOURCE_DIR}/include"
)

target_link_libraries(firevision_qnx_gateway
    PUBLIC
        firevision_compiler_options
        firevision_core
        firevision_ipc
        firevision_sensors
        firevision_digital_twin
)
