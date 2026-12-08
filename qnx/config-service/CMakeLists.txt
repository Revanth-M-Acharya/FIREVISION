add_library(firevision_config_service_lib STATIC
    src/configuration_service.cpp
)

target_include_directories(firevision_config_service_lib
    PUBLIC
        "${CMAKE_CURRENT_SOURCE_DIR}/include"
)

target_link_libraries(firevision_config_service_lib
    PUBLIC
        firevision_ipc
)

add_executable(ConfigurationService
    src/main.cpp
)

target_link_libraries(ConfigurationService
    PRIVATE
        firevision_config_service_lib
)
