add_library(firevision_ipc_service_lib STATIC
    src/ipc_service.cpp
)

target_include_directories(firevision_ipc_service_lib
    PUBLIC
        "${CMAKE_CURRENT_SOURCE_DIR}/include"
)

target_link_libraries(firevision_ipc_service_lib
    PUBLIC
        firevision_ipc
)

add_executable(IPCService
    src/main.cpp
)

target_link_libraries(IPCService
    PRIVATE
        firevision_ipc_service_lib
)
