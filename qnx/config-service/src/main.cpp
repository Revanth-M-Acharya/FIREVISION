#include "firevision/services/configuration_service.hpp"

int main(int argc, char* argv[]) {
    firevision::services::ConfigurationService service;
    return firevision::ipc::run_native_service_main(service, argc, argv);
}
