#include "firevision/services/logger_service.hpp"

int main(int argc, char* argv[]) {
    firevision::services::LoggerService service;
    return firevision::ipc::run_native_service_main(service, argc, argv);
}
