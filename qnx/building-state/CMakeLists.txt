add_library(firevision_building_state_lib STATIC
    src/building_state_service.cpp
)

target_include_directories(firevision_building_state_lib
    PUBLIC
        "${CMAKE_CURRENT_SOURCE_DIR}/include"
)

target_link_libraries(firevision_building_state_lib
    PUBLIC
        firevision_ipc
)

add_executable(BuildingStateService
    src/main.cpp
)

target_link_libraries(BuildingStateService
    PRIVATE
        firevision_building_state_lib
)
