add_library(firevision_logger_service_lib STATIC
    src/logger_service.cpp
)

target_include_directories(firevision_logger_service_lib
    PUBLIC
        "${CMAKE_CURRENT_SOURCE_DIR}/include"
)

target_link_libraries(firevision_logger_service_lib
    PUBLIC
        firevision_ipc
)

add_executable(LoggerService
    src/main.cpp
)

target_link_libraries(LoggerService
    PRIVATE
        firevision_logger_service_lib
)
