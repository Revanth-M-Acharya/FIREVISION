#include "test_harness.hpp"

#include <limits>
#include <vector>

#include "firevision/building_state/environment_model.hpp"

namespace {

firevision::building_state::StaticBuildingDigitalModel make_static_dm() {
    using namespace firevision;
    using namespace firevision::building_state;

    const domain::ids::BuildingId b_id(101U);
    const domain::ids::FloorId f1(1U);
    const geometry::Rectangle fp{
        geometry::Point2D{0.0, 0.0},
        geometry::Size2D{units::Distance(40.0), units::Distance(25.0)}};

    StaticBuildingModel m;
    m.identity.id = b_id;
    m.identity.name = "Env Test Building";
    m.identity.classification = BuildingClassification::Commercial;
    m.identity.site = SiteMetadata{"site-01", "10 Main", "Lab", "00000"};
    m.identity.declared_floor_count = 1U;
    m.identity.provenance = ValueProvenance{
        "map-01", ProvenanceKind::VerifiedFacilityMap,
        time::Timestamp(1000ULL, time::ClockDomain::System), 1U};

    m.floors.building_id = b_id;
    m.floors.floors.push_back(FloorModel{f1, b_id, 0, "G", FloorKind::Ground,
                                         units::Distance(0.0), units::Distance(3.5), fp});

    const geometry::Polygon box{{{0.0, 0.0}, {10.0, 0.0}, {10.0, 10.0}, {0.0, 10.0}}};
    m.zones.building_id = b_id;
    m.zones.zones.push_back(ZoneModel{
        domain::ids::ZoneId(1U), b_id, f1, "Zone-G", ZoneClassification::FireCompartment,
        box, {domain::ids::RoomId(10U)}, {}});
    m.rooms.building_id = b_id;
    m.rooms.rooms.push_back(RoomModel{domain::ids::RoomId(10U), f1, domain::ids::ZoneId(1U),
                                      "Lobby", RoomType::Lobby, box, units::Distance(3.5)});
    m.infrastructure.building_id = b_id;
    m.infrastructure.exits.push_back(ExitModel{
        domain::ids::ExitId(501U), f1, "Exit", geometry::Point2D{0.0, 0.0},
        units::Distance(2.0), SpaceRef{SpaceKind::Room, 10U}, true});

    const auto res = StaticBuildingDigitalModelFactory::create(
        m, validation::ValidationContext{"Test", "Static"});
    FV_ASSERT(res.ok());
    return res.value();
}

firevision::building_state::DynamicObservationMeta make_meta(
    const std::string& src,
    std::uint64_t ev_sec,
    std::uint64_t rx_sec,
    firevision::building_state::ProvenanceKind prov =
        firevision::building_state::ProvenanceKind::VerifiedFacilityMap) {
    using namespace firevision;
    return building_state::DynamicObservationMeta{
        src,
        prov,
        building_state::EpistemicLabel::Known,
        0.92,
        time::Timestamp(ev_sec * 1000000000ULL, time::ClockDomain::Steady),
        time::Timestamp(rx_sec * 1000000000ULL, time::ClockDomain::Steady),
        10U};
}

} // namespace

int main() {
    using namespace firevision;
    using namespace firevision::building_state;

    const StaticBuildingDigitalModel static_dm = make_static_dm();
    EnvironmentModelTracker tracker(static_dm, time::Duration::from_seconds(10));
    const time::Timestamp t_now(100ULL * 1000000000ULL, time::ClockDomain::Steady);

    // 1. Initial zone state must be Unknown.
    const auto init_snap = tracker.snapshot(t_now);
    FV_ASSERT(init_snap.zone_conditions.size() == 1U &&
              init_snap.zone_conditions[0].meta.epistemic == EpistemicLabel::Unknown);

    // 2. Measured zone condition update + conflict detection from second disagreeing source.
    EnvironmentalZoneCondition cond;
    cond.zone_id = domain::ids::ZoneId(1U);
    cond.floor_id = domain::ids::FloorId(1U);
    cond.source_kind = EnvironmentSourceKind::Measured;
    cond.temperature = units::Temperature(340.0);
    cond.smoke_density = units::SmokeDensity(0.15);
    cond.gas_concentration = units::GasConcentration(35.0);
    cond.visibility = units::Visibility(18.0);
    cond.humidity = units::Humidity(45.0);
    cond.pressure = units::Pressure(101325.0);
    cond.gas_species = "CO";
    cond.meta = make_meta("thermal-1", 95U, 96U);
    FV_ASSERT(tracker.update_zone_condition(cond).ok());

    EnvironmentalZoneCondition conflict_cond = cond;
    conflict_cond.temperature = units::Temperature(420.0); // > 10K delta from distinct source
    conflict_cond.meta = make_meta("thermal-2", 97U, 98U);
    FV_ASSERT(tracker.update_zone_condition(conflict_cond).ok());

    const auto snap1 = tracker.snapshot(t_now);
    FV_ASSERT(snap1.zone_conditions[0].meta.epistemic == EpistemicLabel::Conflicting);

    // 3. HazardRegion update (Simulated preserves Simulated label) + out-of-floor polygon rejected.
    HazardRegion hr;
    hr.id = domain::ids::HazardId(801U);
    hr.floor_id = domain::ids::FloorId(1U);
    hr.zone_id = domain::ids::ZoneId(1U);
    hr.category = HazardCategory::Smoke;
    hr.source_kind = EnvironmentSourceKind::Simulated;
    hr.footprint = geometry::Polygon{{{1.0, 1.0}, {6.0, 1.0}, {6.0, 6.0}, {1.0, 6.0}}};
    hr.intensity = 0.65;
    hr.meta = make_meta("dis-sim", 96U, 97U, ProvenanceKind::SyntheticDemo);
    FV_ASSERT(tracker.update_hazard_region(hr).ok());

    const auto snap2 = tracker.snapshot(t_now);
    FV_ASSERT(snap2.hazard_regions.size() == 1U);
    FV_ASSERT(snap2.hazard_regions[0].meta.epistemic == EpistemicLabel::Simulated);
    FV_ASSERT(snap2.hazard_regions[0].to_domain_hazard().category == "smoke");

    // 4. Out-of-order older event_time, negative humidity/out-of-range intensity, and outside floor rejected.
    {
        auto ooo = cond;
        ooo.meta = make_meta("thermal-1", 90U, 99U);
        FV_ASSERT(!tracker.update_zone_condition(ooo).ok());
    }
    {
        auto bad_hum = cond;
        bad_hum.humidity = units::Humidity(150.0);
        FV_ASSERT(!tracker.update_zone_condition(bad_hum).ok());
    }
    {
        HazardRegion bad_hr = hr;
        bad_hr.id = domain::ids::HazardId(802U);
        bad_hr.footprint.vertices[1].x = 55.0; // Exceeds floor width 40.0
        FV_ASSERT(!tracker.update_hazard_region(bad_hr).ok());
    }

    // 5. Freshness expiry marks observations Stale.
    const time::Timestamp t_expired(120ULL * 1000000000ULL, time::ClockDomain::Steady);
    const auto stale_snap = tracker.snapshot(t_expired);
    FV_ASSERT(stale_snap.zone_conditions[0].meta.epistemic == EpistemicLabel::Stale);
    FV_ASSERT(stale_snap.hazard_regions[0].meta.epistemic == EpistemicLabel::Stale);

    // 6. Validator & serialization round-trip + malformed input rejection.
    EnvironmentValidator val(&static_dm);
    FV_ASSERT(val.validate(snap2, validation::ValidationContext{"Test", "Env"}).is_valid());

    EnvironmentSerializer ser;
    const std::vector<std::uint8_t> bytes = ser.serialize_bytes(snap2);
    FV_ASSERT(!bytes.empty());

    EnvironmentSnapshot restored;
    FV_ASSERT(ser.deserialize_bytes(bytes, restored));
    FV_ASSERT(restored == snap2);

    std::vector<std::uint8_t> truncated(bytes.begin(), bytes.begin() + 14);
    FV_ASSERT(!ser.deserialize_bytes(truncated, restored));

    return 0;
}
