#include "test_harness.hpp"

#include <sstream>
#include <type_traits>
#include <unordered_set>

#include "shared/contracts/service_contracts.hpp"
#include "firevision/diagnostics/diagnostics.hpp"
#include "firevision/domain/building_state.hpp"
#include "firevision/domain/ids/ids.hpp"
#include "firevision/errors/errors.hpp"
#include "firevision/events/events.hpp"
#include "firevision/interfaces/interfaces.hpp"
#include "firevision/time/time.hpp"

int main() {
    using namespace firevision;

    // 1. Strongly typed IDs: distinct types, comparable, hashable, printable.
    static_assert(!std::is_same_v<domain::ids::BuildingId, domain::ids::FloorId>,
                  "Distinct entity IDs must not be interchangeable");
    static_assert(!std::is_same_v<domain::ids::MissionId, domain::ids::HazardId>,
                  "Distinct entity IDs must not be interchangeable");

    const domain::ids::BuildingId b1(10U);
    const domain::ids::BuildingId b2(20U);
    FV_ASSERT(b1.is_valid());
    FV_ASSERT(b1 < b2);
    FV_ASSERT(b1 != b2);

    std::unordered_set<domain::ids::BuildingId> id_set;
    id_set.insert(b1);
    id_set.insert(b2);
    FV_ASSERT(id_set.size() == 2U);

    std::ostringstream oss;
    oss << b1;
    FV_ASSERT(oss.str() == "BLD:10");

    // Verify all 14 ID types instantiate cleanly.
    const domain::ids::FloorId flr(1U);
    const domain::ids::RoomId rom(2U);
    const domain::ids::ZoneId zon(3U);
    const domain::ids::SensorId sns(4U);
    const domain::ids::OccupantId occ(5U);
    const domain::ids::FirefighterId ffr(6U);
    const domain::ids::MissionId msn(7U);
    const domain::ids::CommanderId cmd(8U);
    const domain::ids::IncidentId inc(9U);
    const domain::ids::HazardId hzd(10U);
    const domain::ids::ExitId ext(11U);
    const domain::ids::StairId str(12U);
    const domain::ids::ElevatorId elv(13U);
    FV_ASSERT(flr.is_valid() && rom.is_valid() && zon.is_valid() && sns.is_valid());
    FV_ASSERT(occ.is_valid() && ffr.is_valid() && msn.is_valid() && cmd.is_valid());
    FV_ASSERT(inc.is_valid() && hzd.is_valid() && ext.is_valid() && str.is_valid() && elv.is_valid());

    // 2. Canonical Domain Layer models.
    domain::BuildingState bs;
    bs.incident_id = inc;
    bs.version = 1U;
    bs.building = domain::Building{b1, "HQ", 5U};
    bs.floors.push_back(domain::Floor{flr, b1, 1, 0.0});
    bs.rooms.push_back(domain::Room{rom, flr, zon, "Lobby", 120.0});
    bs.zones.push_back(domain::Zone{zon, flr, "Zone-A"});
    bs.sensors.push_back(domain::Sensor{sns, zon, {1.0, 2.0, 0.0}, "thermal", true});
    bs.fire_sources.push_back(domain::FireSource{hzd, zon, {1.0, 2.0, 0.0}, 0.8, {0.9}});
    bs.smoke_regions.push_back(domain::SmokeRegion{hzd, zon, 0.4, 12.0, {0.85}});
    bs.hazards.push_back(domain::Hazard{hzd, zon, "fire", 0.8, {0.9}});
    bs.exits.push_back(domain::Exit{ext, flr, {0.0, 0.0, 0.0}, true});
    bs.staircases.push_back(domain::Staircase{str, b1, {flr}, true});
    bs.elevators.push_back(domain::Elevator{elv, b1, {flr}, false});
    bs.occupants.push_back(domain::Occupant{occ, zon, {2.0, 3.0, 0.0}, 2U, {0.75}});
    bs.firefighters.push_back(domain::Firefighter{ffr, zon, {0.5, 0.5, 0.0}, "E-1", true});
    bs.commanders.push_back(domain::Commander{cmd, "IC-1", "IncidentCommander"});
    bs.missions.push_back(domain::MissionPlaceholder{msn, inc, cmd, 1U});
    FV_ASSERT(bs.floors.size() == 1U && bs.missions.size() == 1U);

    // 3. Time framework.
    time::DefaultTimeProvider tp;
    const auto t1 = tp.steady_clock().now();
    const auto t2 = tp.steady_clock().now();
    FV_ASSERT(t2.elapsed_since(t1).nanoseconds() >= 0);
    FV_ASSERT(tp.system_clock().domain() == time::ClockDomain::System);

    // 4. Error framework.
    errors::ErrorContext ctx;
    ctx.category = errors::ErrorCategory::Configuration;
    ctx.severity = errors::ErrorSeverity::Critical;
    ctx.recovery = errors::RecoveryStrategy::FailClosed;
    ctx.component = "ConfigLoader";
    ctx.operation = "validate";
    ctx.detail = "Missing required key";
    ctx.occurred_at = tp.system_clock().now();

    const errors::FireVisionException ex(ctx);
    FV_ASSERT(std::string(ex.what()).find("ConfigLoader::validate") != std::string::npos);
    FV_ASSERT(ex.context().recovery == errors::RecoveryStrategy::FailClosed);

    // 5. Diagnostics & Contracts.
    diagnostics::DiagnosticRecord diag;
    diag.health.service_name = "BuildingStateService";
    diag.health.status = diagnostics::ServiceStatus::Healthy;
    diag.version = diagnostics::VersionInfo{1U, 5U, 0U, "phase-1.5"};
    FV_ASSERT(diag.health.status == diagnostics::ServiceStatus::Healthy);

    const contracts::ContractVersion v1_2{1U, 2U, 0U};
    FV_ASSERT(v1_2.is_forward_compatible_with(contracts::kBuildingStateContractVersion));

    return 0;
}
