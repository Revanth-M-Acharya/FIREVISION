add_library(firevision_digital_twin STATIC
    src/digital_twin_types.cpp
    src/scene/layer_manager.cpp
    src/scene/scene_graph.cpp
    src/rendering/mesh_builder.cpp
    src/camera/camera_controller.cpp
    src/rendering/render_snapshot.cpp
    src/rendering/building_renderer.cpp
    src/rendering/floor_renderer.cpp
    src/serialization/digital_twin_codec.cpp
    src/visualizers/fire_renderer.cpp
    src/visualizers/occupancy_renderer.cpp
    src/visualizers/sensor_visualizer.cpp
)

target_include_directories(firevision_digital_twin
    PUBLIC
        "${CMAKE_CURRENT_SOURCE_DIR}/include"
)

target_link_libraries(firevision_digital_twin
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
