#include "firevision/services/ipc_service.hpp"

int main(int argc, char* argv[]) {
    firevision::services::IPCService service;
    return firevision::ipc::run_native_service_main(service, argc, argv);
}
