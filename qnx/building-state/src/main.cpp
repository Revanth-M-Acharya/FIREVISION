#include "firevision/services/building_state_service.hpp"

int main(int argc, char* argv[]) {
    firevision::services::BuildingStateService service;
    return firevision::ipc::run_native_service_main(service, argc, argv);
}
