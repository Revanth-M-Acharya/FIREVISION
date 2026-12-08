set(IPC_SOURCES
    src/ipc_codec.cpp
    src/service_endpoint.cpp
    src/service_runner.cpp
)

if(CMAKE_SYSTEM_NAME STREQUAL "QNX")
    list(APPEND IPC_SOURCES src/qnx_ipc_channel.cpp)
else()
    list(APPEND IPC_SOURCES src/qnx_ipc_stub_unsupported.cpp)
endif()

add_library(firevision_ipc STATIC ${IPC_SOURCES})

target_include_directories(firevision_ipc
    PUBLIC
        "${CMAKE_CURRENT_SOURCE_DIR}/include"
)

target_link_libraries(firevision_ipc
    PUBLIC
        firevision_core
        firevision_config
        firevision_logger
)
