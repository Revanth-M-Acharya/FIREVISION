#include "firevision/services/health_monitor_service.hpp"

int main(int argc, char* argv[]) {
    firevision::services::HealthMonitorService service;
    return firevision::ipc::run_native_service_main(service, argc, argv);
}
