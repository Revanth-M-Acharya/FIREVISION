#include "firevision/simulation/scenario/scenario_engine.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <fstream>
#include <sstream>
#include <utility>

namespace firevision::simulation {

namespace {

template <typename T>
void copy_vec(std::vector<T>& dst, const std::vector<T>& src) {
    dst.clear();
    dst.reserve(src.size());
    for (const auto& x : src) {
        dst.push_back(x);
    }
}

std::uint64_t fnv1a_bytes(const std::uint8_t* data, std::size_t len) noexcept {
    std::uint64_t h = 14695981039346656037ULL;
    for (std::size_t i = 0U; i < len; ++i) {
        h ^= static_cast<std::uint64_t>(data[i]);
        h *= 1099511628211ULL;
    }
    return h;
}

void w_u8(std::vector<std::uint8_t>& o, std::uint8_t v) { o.push_back(v); }

void w_u16(std::vector<std::uint8_t>& o, std::uint16_t v) {
    o.push_back(static_cast<std::uint8_t>((v >> 8U) & 0xFFU));
    o.push_back(static_cast<std::uint8_t>(v & 0xFFU));
}

void w_bool(std::vector<std::uint8_t>& o, bool v) { o.push_back(v ? 1U : 0U); }

void w_u32(std::vector<std::uint8_t>& o, std::uint32_t v) {
    for (int s = 24; s >= 0; s -= 8) {
        o.push_back(static_cast<std::uint8_t>((v >> static_cast<unsigned>(s)) & 0xFFU));
    }
}

void w_u64(std::vector<std::uint8_t>& o, std::uint64_t v) {
    for (int s = 56; s >= 0; s -= 8) {
        o.push_back(static_cast<std::uint8_t>((v >> static_cast<unsigned>(s)) & 0xFFU));
    }
}

void w_f64(std::vector<std::uint8_t>& o, double v) {
    std::uint64_t bits = 0U;
    std::memcpy(&bits, &v, sizeof(bits));
    w_u64(o, bits);
}

void w_str(std::vector<std::uint8_t>& o, const std::string& s) {
    w_u32(o, static_cast<std::uint32_t>(s.size()));
    for (const char c : s) {
        o.push_back(static_cast<std::uint8_t>(c));
    }
}

void w_pt3(std::vector<std::uint8_t>& o, const geometry::Point3D& p) {
    w_f64(o, p.x);
    w_f64(o, p.y);
    w_f64(o, p.z);
}

class Reader {
public:
    explicit Reader(const std::vector<std::uint8_t>& buf) : buf_(buf) {}

    [[nodiscard]] bool u8(std::uint8_t& v) noexcept {
        if (pos_ + 1U > buf_.size()) return false;
        v = buf_[pos_++];
        return true;
    }

    [[nodiscard]] bool u16(std::uint16_t& v) noexcept {
        if (pos_ + 2U > buf_.size()) return false;
        v = static_cast<std::uint16_t>((static_cast<unsigned>(buf_[pos_]) << 8U) |
                                       static_cast<unsigned>(buf_[pos_ + 1U]));
        pos_ += 2U;
        return true;
    }

    [[nodiscard]] bool bl(bool& v) noexcept {
        std::uint8_t b = 0U;
        if (!u8(b)) return false;
        v = (b != 0U);
        return true;
    }

    [[nodiscard]] bool u32(std::uint32_t& v) noexcept {
        if (pos_ + 4U > buf_.size()) return false;
        v = 0U;
        for (int i = 0; i < 4; ++i) {
            v = (v << 8U) | static_cast<std::uint32_t>(buf_[pos_++]);
        }
        return true;
    }

    [[nodiscard]] bool u64(std::uint64_t& v) noexcept {
        if (pos_ + 8U > buf_.size()) return false;
        v = 0U;
        for (int i = 0; i < 8; ++i) {
            v = (v << 8U) | static_cast<std::uint64_t>(buf_[pos_++]);
        }
        return true;
    }

    [[nodiscard]] bool f64(double& v) noexcept {
        std::uint64_t bits = 0U;
        if (!u64(bits)) return false;
        std::memcpy(&v, &bits, sizeof(v));
        return true;
    }

    [[nodiscard]] bool str(std::string& s) {
        std::uint32_t len = 0U;
        if (!u32(len) || len > 1048576U || pos_ + len > buf_.size()) return false;
        s.assign(reinterpret_cast<const char*>(buf_.data() + pos_), len);
        pos_ += len;
        return true;
    }

    [[nodiscard]] bool pt3(geometry::Point3D& p) noexcept {
        return f64(p.x) && f64(p.y) && f64(p.z);
    }

    [[nodiscard]] std::size_t pos() const noexcept { return pos_; }

private:
    const std::vector<std::uint8_t>& buf_;
    std::size_t pos_{0U};
};

std::string json_escape(const std::string& in) {
    std::string out;
    out.reserve(in.size() + 8U);
    for (const char c : in) {
        switch (c) {
            case '"': out += "\\\""; break;
            case '\\': out += "\\\\"; break;
            case '\n': out += "\\n"; break;
            case '\r': out += "\\r"; break;
            case '\t': out += "\\t"; break;
            default: out.push_back(c); break;
        }
    }
    return out;
}

double metric_value_from(ScenarioRuleMetricKind metric, const ScenarioOutcomeInputs& in) noexcept {
    switch (metric) {
        case ScenarioRuleMetricKind::AllOccupantsEvacuated:
            return (in.remaining_occupants == 0U && in.evacuated_occupants > 0U) ? 1.0 : 0.0;
        case ScenarioRuleMetricKind::TrappedOccupantsCount:
            return static_cast<double>(in.trapped_occupants);
        case ScenarioRuleMetricKind::ActiveFireRoomsCount:
            return static_cast<double>(in.active_fire_rooms);
        case ScenarioRuleMetricKind::MaxRoomTemperatureK:
            return in.max_room_temperature_k;
        case ScenarioRuleMetricKind::UnresolvedMaydayCount:
            return static_cast<double>(in.unresolved_maydays);
        case ScenarioRuleMetricKind::MinFirefighterScbaBar:
            return in.min_scba_bar;
        case ScenarioRuleMetricKind::CollapsedRoomsCount:
            return static_cast<double>(in.collapsed_rooms);
        case ScenarioRuleMetricKind::ElapsedSeconds:
            return in.elapsed_s;
        case ScenarioRuleMetricKind::CompletedCriteriaCount:
            return static_cast<double>(in.completed_criteria);
        case ScenarioRuleMetricKind::CasualtiesCount:
            return static_cast<double>(in.casualties_count);
        case ScenarioRuleMetricKind::FireGrowthRoomsCount:
            return static_cast<double>(in.fire_growth_rooms);
    }
    return 0.0;
}

bool rule_satisfied(const ScenarioConditionRule& rule, const ScenarioOutcomeInputs& in) noexcept {
    const double actual = metric_value_from(rule.metric, in);
    switch (rule.comparison) {
        case RuleComparisonKind::LessOrEqual:
            return actual <= rule.threshold_value;
        case RuleComparisonKind::GreaterOrEqual:
            return actual >= rule.threshold_value;
        case RuleComparisonKind::Equal:
            return std::fabs(actual - rule.threshold_value) <= 1e-6;
    }
    return false;
}

struct PresetTemplate {
    ScenarioPresetKind kind;
    const char* name;
    const char* building_name;
    std::uint32_t floors;
    std::uint32_t rooms_per_floor;
    std::uint32_t origin_floor;
    sensors::FireMaterialClass fuel;
    double hrr_kw;
    double overpressure_kpa;
    bool hvac_active;
    std::uint32_t occupant_count;
    sensors::TrackedPersonRole primary_vuln_role;
    std::uint32_t ff_count;
    const char* weather_cond;
    double wind_mps;
};

constexpr PresetTemplate kPresetTemplates[] = {
    {ScenarioPresetKind::KitchenFire, "Commercial Kitchen Grease Fire", "Harbor Culinary Plaza",
     3U, 4U, 1U, sensors::FireMaterialClass::HighFuelLoad, 450.0, 0.0, true, 24U,
     sensors::TrackedPersonRole::Visitor, 4U, "Clear", 2.0},
    {ScenarioPresetKind::OfficeFire, "High-Rise Office Workstation Fire", "Meridian Tower",
     8U, 6U, 3U, sensors::FireMaterialClass::StandardCommercial, 600.0, 0.0, true, 48U,
     sensors::TrackedPersonRole::Disabled, 6U, "Windy", 6.5},
    {ScenarioPresetKind::ElectricalFire, "Substation Switchgear Arc Fire", "Grid Hub East",
     4U, 4U, 2U, sensors::FireMaterialClass::HighFuelLoad, 720.0, 4.0, false, 16U,
     sensors::TrackedPersonRole::Maintenance, 4U, "Dry", 3.5},
    {ScenarioPresetKind::BasementFire, "Sub-Level Parking & Storage Fire", "Central Concourse",
     5U, 4U, 1U, sensors::FireMaterialClass::HighFuelLoad, 900.0, 0.0, false, 30U,
     sensors::TrackedPersonRole::Security, 6U, "Rain", 4.0},
    {ScenarioPresetKind::TransformerExplosion, "Vault Transformer Blast & Fire", "Utility Annex B",
     3U, 4U, 1U, sensors::FireMaterialClass::HazardousFuel, 1400.0, 38.0, false, 14U,
     sensors::TrackedPersonRole::Maintenance, 6U, "Clear", 5.0},
    {ScenarioPresetKind::GasLeak, "High-Pressure Natural Gas Plume", "Midtown Lab",
     4U, 5U, 2U, sensors::FireMaterialClass::HazardousFuel, 120.0, 12.0, false, 32U,
     sensors::TrackedPersonRole::People, 4U, "Calm", 1.2},
    {ScenarioPresetKind::ChemicalLeak, "Corrosive Reagent & Fume Spill", "BioScience Wing C",
     4U, 6U, 2U, sensors::FireMaterialClass::HazardousFuel, 200.0, 2.0, true, 28U,
     sensors::TrackedPersonRole::Patient, 6U, "Overcast", 2.8},
    {ScenarioPresetKind::MultiFloorFire, "Shaft-Propagated Multi-Floor Fire", "Apex Metro Tower",
     12U, 6U, 4U, sensors::FireMaterialClass::HighFuelLoad, 1100.0, 0.0, true, 80U,
     sensors::TrackedPersonRole::Disabled, 10U, "Gusty", 9.0},
    {ScenarioPresetKind::Flashover, "Rapid Compartment Flashover Test", "Training Burn Annex",
     2U, 4U, 1U, sensors::FireMaterialClass::HazardousFuel, 1800.0, 5.0, true, 10U,
     sensors::TrackedPersonRole::Visitor, 4U, "Clear", 3.0},
    {ScenarioPresetKind::Backdraft, "Oxygen-Starved Enclosure Backdraft", "Warehouse Sector 4",
     2U, 4U, 1U, sensors::FireMaterialClass::HighFuelLoad, 1300.0, 28.0, false, 8U,
     sensors::TrackedPersonRole::Maintenance, 4U, "Calm", 1.5},
    {ScenarioPresetKind::NightShift, "Night Shift Low-Staffing Warehouse Fire", "Logistics Depot 9",
     3U, 6U, 2U, sensors::FireMaterialClass::StandardCommercial, 520.0, 0.0, false, 12U,
     sensors::TrackedPersonRole::Security, 4U, "Fog", 1.8},
    {ScenarioPresetKind::SchoolEvacuation, "Campus Wing Fire & Mass Child Evacuation", "Oakridge Academy",
     3U, 8U, 1U, sensors::FireMaterialClass::StandardCommercial, 480.0, 0.0, true, 120U,
     sensors::TrackedPersonRole::Child, 8U, "Clear", 3.0},
    {ScenarioPresetKind::HospitalEvacuation, "ICU & Mobility-Impaired Evacuation", "St. Jude Medical Center",
     6U, 6U, 3U, sensors::FireMaterialClass::FireRetardant, 390.0, 0.0, true, 72U,
     sensors::TrackedPersonRole::Patient, 10U, "Clear", 2.2},
    {ScenarioPresetKind::IndustrialAccident, "Refinery Compressor Fire & Valve Failure", "Plant Sector 7",
     4U, 5U, 1U, sensors::FireMaterialClass::HazardousFuel, 1650.0, 22.0, false, 36U,
     sensors::TrackedPersonRole::Maintenance, 8U, "Windy", 7.5},
    {ScenarioPresetKind::EarthquakePlusFire, "Seismic Structural Damage + Ignitions", "Civic Center Complex",
     10U, 6U, 2U, sensors::FireMaterialClass::HighFuelLoad, 950.0, 14.0, false, 90U,
     sensors::TrackedPersonRole::Disabled, 12U, "Aftershock", 5.5},
    {ScenarioPresetKind::Custom, "Custom Editable Synthetic Scenario", "Custom Sandbox Building",
     4U, 4U, 1U, sensors::FireMaterialClass::StandardCommercial, 400.0, 0.0, true, 20U,
     sensors::TrackedPersonRole::People, 4U, "Clear", 2.5},
};

} // namespace

ScenarioValidationReport ScenarioValidator::validate(const ScenarioDefinition& def) {
    ScenarioValidationReport rep;
    rep.valid = true;

    auto fail = [&](const std::string& msg) {
        rep.valid = false;
        rep.errors.push_back(msg);
    };

    if (def.scenario_id == 0U) {
        fail("scenario_id must be non-zero");
    }
    if (def.name.empty()) {
        fail("scenario name must not be empty");
    }
    if (def.environment_tag != kSimulatedEnvironmentTag) {
        fail("environment_tag must remain 'SIMULATED' for strict production isolation");
    }
    if (def.tick_interval_ms == 0U || def.tick_interval_ms > 1000U) {
        fail("tick_interval_ms must be within [1, 1000]");
    }
    if (def.duration_limit_s <= 0.0) {
        fail("duration_limit_s must be positive");
    }
    if (def.building.floor_count == 0U || def.building.rooms_per_floor == 0U ||
        def.building.exits_per_floor == 0U) {
        fail("building must contain at least 1 floor, 1 room/floor, and 1 exit/floor");
    }
    if (def.weather.relative_humidity_pct < 0.0 || def.weather.relative_humidity_pct > 100.0) {
        fail("weather relative_humidity_pct must be within [0, 100]");
    }

    for (const auto& fo : def.fire_origins) {
        if (fo.floor_id == 0U || fo.floor_id > def.building.floor_count) {
            fail("fire origin references invalid floor_id");
        }
        if (fo.initial_temperature_k < 250.0 || fo.ignition_delay_s < 0.0) {
            fail("fire origin contains invalid temperature or negative ignition delay");
        }
    }

    for (const auto& ff : def.firefighters) {
        if (ff.initial_scba_bar < 0.0 || ff.initial_scba_bar > 350.0) {
            fail("firefighter initial_scba_bar must be within [0, 350]");
        }
    }

    double prev_t = -1.0;
    for (const auto& ms : def.timeline) {
        if (ms.offset_s < 0.0 || ms.offset_s < prev_t) {
            fail("timeline milestones must be non-negative and monotonically non-decreasing");
            break;
        }
        prev_t = ms.offset_s;
    }

    if (def.evaluation_criteria.empty()) {
        rep.warnings.push_back("No scenario evaluation criteria specified");
    }
    if (def.success_conditions.empty()) {
        rep.warnings.push_back("No success_conditions configured");
    }
    if (def.failure_conditions.empty()) {
        rep.warnings.push_back("No failure_conditions configured");
    }
    return rep;
}

std::vector<ScenarioPresetKind> ScenarioCatalog::all_presets() {
    std::vector<ScenarioPresetKind> out;
    out.reserve(kScenarioPresetCount);
    for (std::size_t i = 0U; i < kScenarioPresetCount; ++i) {
        out.push_back(static_cast<ScenarioPresetKind>(i));
    }
    return out;
}

ScenarioDefinition ScenarioCatalog::create_preset(ScenarioPresetKind preset, std::uint64_t seed) {
    const std::size_t idx = std::min<std::size_t>(
        static_cast<std::size_t>(preset),
        (sizeof(kPresetTemplates) / sizeof(kPresetTemplates[0])) - 1U);
    const PresetTemplate& tpl = kPresetTemplates[idx];

    ScenarioDefinition d;
    d.scenario_id = 1000U + static_cast<std::uint64_t>(preset) + 1U;
    d.preset = preset;
    d.name = tpl.name;
    d.description = std::string("Synthetic validation preset: ") + to_string(preset);
    d.environment_tag = kSimulatedEnvironmentTag;
    d.deterministic_seed = seed;
    d.tick_interval_ms = 20U;
    d.duration_limit_s = 900.0;
    d.start_time_ns = 1700000000000000000ULL;

    d.building.building_id = 1U;
    d.building.building_name = tpl.building_name;
    d.building.map_revision = 1U;
    d.building.floor_count = tpl.floors;
    d.building.rooms_per_floor = tpl.rooms_per_floor;
    d.building.exits_per_floor = 2U;

    const std::uint64_t origin_room = static_cast<std::uint64_t>(tpl.origin_floor) * 100U + 1U;
    FireOriginSpec fo;
    fo.origin_id = 1U;
    fo.floor_id = tpl.origin_floor;
    fo.room_id = origin_room;
    fo.position = {4.0, 4.0, static_cast<double>(tpl.origin_floor - 1U) * 3.2 + 0.3};
    fo.fuel_class = tpl.fuel;
    fo.initial_hrr_kw = tpl.hrr_kw;
    fo.initial_temperature_k = 460.0 + tpl.hrr_kw * 0.25;
    fo.initial_smoke_density = (preset == ScenarioPresetKind::GasLeak) ? 0.15 : 0.65;
    fo.explosion_overpressure_kpa = tpl.overpressure_kpa;
    d.fire_origins.push_back(fo);

    if (preset == ScenarioPresetKind::MultiFloorFire ||
        preset == ScenarioPresetKind::EarthquakePlusFire) {
        FireOriginSpec fo2 = fo;
        fo2.origin_id = 2U;
        fo2.floor_id = std::min<std::uint64_t>(tpl.floors, tpl.origin_floor + 2U);
        fo2.room_id = fo2.floor_id * 100U + 2U;
        fo2.ignition_delay_s = 15.0;
        d.fire_origins.push_back(fo2);
    }

    d.weather.ambient_temperature_c = 21.0;
    d.weather.wind_speed_mps = tpl.wind_mps;
    d.weather.relative_humidity_pct = 44.0;
    d.weather.condition = tpl.weather_cond;

    d.hvac.active = tpl.hvac_active;
    d.hvac.supply_airflow_m3_per_s = tpl.hvac_active ? 4.5 : 0.0;
    d.hvac.exhaust_airflow_m3_per_s = tpl.hvac_active ? 5.0 : 0.0;
    d.hvac.smoke_damper_auto_close = true;
    d.hvac.pressurized_stairwells = (preset != ScenarioPresetKind::EarthquakePlusFire);

    ScenarioOccupantSpawn occ_gen;
    occ_gen.spawn_id = 1U;
    occ_gen.role = sensors::TrackedPersonRole::People;
    occ_gen.count = std::max(1U, (tpl.occupant_count * 3U) / 4U);
    occ_gen.floor_id = tpl.origin_floor;
    occ_gen.room_id = origin_room + 1U;
    occ_gen.label = "GeneralOccupants";
    d.occupants.push_back(occ_gen);

    ScenarioOccupantSpawn occ_vuln;
    occ_vuln.spawn_id = 2U;
    occ_vuln.role = tpl.primary_vuln_role;
    occ_vuln.count = std::max(1U, tpl.occupant_count - occ_gen.count);
    occ_vuln.floor_id = tpl.origin_floor;
    occ_vuln.room_id = origin_room + 2U;
    occ_vuln.mobility_factor =
        sensors::is_vulnerable_role(tpl.primary_vuln_role) ? 0.45 : 1.0;
    occ_vuln.label = std::string(sensors::to_string(tpl.primary_vuln_role)) + "Group";
    d.occupants.push_back(occ_vuln);

    for (std::uint32_t f = 1U; f <= tpl.ff_count; ++f) {
        ScenarioFirefighterSpawn ff;
        ff.firefighter_id = f;
        ff.callsign = "FF-" + std::to_string(f);
        ff.squad_id = (f % 2U == 1U) ? "Alpha" : "Bravo";
        ff.entry_floor_id = 1U;
        ff.entry_room_id = 101U;
        ff.entry_position = {1.0 + static_cast<double>(f), 1.0, 0.0};
        ff.initial_scba_bar = 290.0;
        ff.initial_behavior = (f == 1U)
                                  ? SimulatedResponderBehavior::Staging
                                  : SimulatedResponderBehavior::Patrol;
        d.firefighters.push_back(std::move(ff));
    }

    std::uint64_t next_sid = 1U;
    const std::vector<sensors::UniversalSensorType> suite = {
        sensors::UniversalSensorType::Smoke,
        sensors::UniversalSensorType::Temperature,
        sensors::UniversalSensorType::CO,
        sensors::UniversalSensorType::ThermalCamera,
        sensors::UniversalSensorType::Gas,
    };
    for (std::uint32_t fl = 1U; fl <= tpl.floors; ++fl) {
        for (const auto stype : suite) {
            ScenarioSensorSpec s;
            s.sensor_id = next_sid++;
            s.type = stype;
            s.floor_id = fl;
            s.room_id = static_cast<std::uint64_t>(fl) * 100U + 1U;
            s.position = {4.0, 4.0, static_cast<double>(fl - 1U) * 3.2 + 2.8};
            d.sensors.push_back(s);
        }
    }

    d.evaluation_criteria.push_back(
        {1U, "Simulation occupant egress threshold met", tpl.origin_floor, origin_room, 300.0, true});
    d.evaluation_criteria.push_back(
        {2U, "Thermal growth bounded below structural limit", tpl.origin_floor, origin_room, 480.0, true});

    d.timeline.push_back({0.0, "ScenarioStart", "Initial synthetic facility active",
                          tpl.origin_floor, origin_room, 0.2, "Baseline initialized"});
    d.timeline.push_back({10.0, "IgnitionOrRelease", std::string(to_string(preset)) + " initiated",
                          tpl.origin_floor, origin_room, 0.8, "Primary incident trigger"});
    d.timeline.push_back({45.0, "ResponderSpawn", "Simulated firefighter actors enter facility",
                          1U, 101U, 0.5, "Simulated responders active"});

    d.success_conditions.push_back({1U, ScenarioRuleMetricKind::AllOccupantsEvacuated,
                                    RuleComparisonKind::Equal, 1.0,
                                    "All simulated occupants evacuated"});
    d.success_conditions.push_back({2U, ScenarioRuleMetricKind::CasualtiesCount,
                                    RuleComparisonKind::Equal, 0.0,
                                    "Zero simulated casualties"});

    d.failure_conditions.push_back({10U, ScenarioRuleMetricKind::CollapsedRoomsCount,
                                    RuleComparisonKind::GreaterOrEqual, 2.0,
                                    "Multi-compartment structural collapse"});
    d.failure_conditions.push_back({11U, ScenarioRuleMetricKind::MinFirefighterScbaBar,
                                    RuleComparisonKind::LessOrEqual, 5.0,
                                    "Simulated SCBA air exhaustion"});
    d.failure_conditions.push_back({12U, ScenarioRuleMetricKind::ElapsedSeconds,
                                    RuleComparisonKind::GreaterOrEqual, d.duration_limit_s,
                                    "Scenario duration time limit exceeded"});

    return d;
}

std::vector<std::uint8_t> ScenarioCodec::serialize_binary(const ScenarioDefinition& def) {
    std::vector<std::uint8_t> o;
    w_u32(o, kSimulationScenarioMagic);
    w_u16(o, def.version.major);
    w_u16(o, def.version.minor);
    w_u16(o, def.version.patch);
    w_u64(o, def.scenario_id);
    w_u8(o, static_cast<std::uint8_t>(def.preset));
    w_str(o, def.name);
    w_str(o, def.description);
    w_str(o, def.environment_tag);
    w_u64(o, def.deterministic_seed);
    w_u32(o, def.tick_interval_ms);
    w_f64(o, def.duration_limit_s);
    w_u64(o, def.start_time_ns);

    w_u64(o, def.building.building_id);
    w_str(o, def.building.building_name);
    w_u64(o, def.building.map_revision);
    w_u32(o, def.building.floor_count);
    w_u32(o, def.building.rooms_per_floor);
    w_u32(o, def.building.exits_per_floor);
    w_f64(o, def.building.floor_height_m);
    w_f64(o, def.building.room_width_m);
    w_f64(o, def.building.room_depth_m);
    w_str(o, def.building.optional_building_json_path);

    w_u32(o, static_cast<std::uint32_t>(def.fire_origins.size()));
    for (const auto& fo : def.fire_origins) {
        w_u64(o, fo.origin_id);
        w_u64(o, fo.floor_id);
        w_u64(o, fo.room_id);
        w_pt3(o, fo.position);
        w_u8(o, static_cast<std::uint8_t>(fo.fuel_class));
        w_f64(o, fo.initial_hrr_kw);
        w_f64(o, fo.initial_temperature_k);
        w_f64(o, fo.initial_smoke_density);
        w_f64(o, fo.ignition_delay_s);
        w_f64(o, fo.explosion_overpressure_kpa);
    }

    w_f64(o, def.weather.ambient_temperature_c);
    w_f64(o, def.weather.wind_speed_mps);
    w_f64(o, def.weather.wind_heading_deg);
    w_f64(o, def.weather.relative_humidity_pct);
    w_f64(o, def.weather.barometric_pressure_hpa);
    w_str(o, def.weather.condition);

    w_bool(o, def.hvac.active);
    w_f64(o, def.hvac.supply_airflow_m3_per_s);
    w_f64(o, def.hvac.exhaust_airflow_m3_per_s);
    w_bool(o, def.hvac.smoke_damper_auto_close);
    w_bool(o, def.hvac.pressurized_stairwells);
    w_u32(o, static_cast<std::uint32_t>(def.hvac.disabled_floor_ids.size()));
    for (const auto fl : def.hvac.disabled_floor_ids) {
        w_u64(o, fl);
    }

    w_u32(o, static_cast<std::uint32_t>(def.occupants.size()));
    for (const auto& occ : def.occupants) {
        w_u64(o, occ.spawn_id);
        w_u8(o, static_cast<std::uint8_t>(occ.role));
        w_u32(o, occ.count);
        w_u64(o, occ.floor_id);
        w_u64(o, occ.room_id);
        w_pt3(o, occ.position);
        w_f64(o, occ.mobility_factor);
        w_str(o, occ.label);
    }

    w_u32(o, static_cast<std::uint32_t>(def.firefighters.size()));
    for (const auto& ff : def.firefighters) {
        w_u64(o, ff.firefighter_id);
        w_str(o, ff.callsign);
        w_str(o, ff.squad_id);
        w_u64(o, ff.entry_floor_id);
        w_u64(o, ff.entry_room_id);
        w_pt3(o, ff.entry_position);
        w_f64(o, ff.initial_scba_bar);
        w_u8(o, static_cast<std::uint8_t>(ff.initial_behavior));
    }

    w_u32(o, static_cast<std::uint32_t>(def.sensors.size()));
    for (const auto& s : def.sensors) {
        w_u64(o, s.sensor_id);
        w_u8(o, static_cast<std::uint8_t>(s.type));
        w_u64(o, s.floor_id);
        w_u64(o, s.room_id);
        w_pt3(o, s.position);
        w_bool(o, s.online);
        w_bool(o, s.faulted);
        w_f64(o, s.battery_percent);
        w_f64(o, s.signal_strength_dbm);
        w_f64(o, s.drift_offset);
        w_f64(o, s.sampling_hz);
    }

    w_u32(o, static_cast<std::uint32_t>(def.evaluation_criteria.size()));
    for (const auto& cr : def.evaluation_criteria) {
        w_u64(o, cr.criterion_id);
        w_str(o, cr.title);
        w_u64(o, cr.target_floor_id);
        w_u64(o, cr.target_room_id);
        w_f64(o, cr.deadline_s);
        w_bool(o, cr.mandatory);
    }

    w_u32(o, static_cast<std::uint32_t>(def.timeline.size()));
    for (const auto& ms : def.timeline) {
        w_f64(o, ms.offset_s);
        w_str(o, ms.event_kind);
        w_str(o, ms.title);
        w_u64(o, ms.target_floor_id);
        w_u64(o, ms.target_room_id);
        w_f64(o, ms.severity);
        w_str(o, ms.payload_summary);
    }

    auto write_rules = [&](const std::vector<ScenarioConditionRule>& rules) {
        w_u32(o, static_cast<std::uint32_t>(rules.size()));
        for (const auto& r : rules) {
            w_u64(o, r.rule_id);
            w_u8(o, static_cast<std::uint8_t>(r.metric));
            w_u8(o, static_cast<std::uint8_t>(r.comparison));
            w_f64(o, r.threshold_value);
            w_str(o, r.description);
        }
    };
    write_rules(def.success_conditions);
    write_rules(def.failure_conditions);

    const std::uint64_t csum = fnv1a_bytes(o.data(), o.size());
    w_u64(o, csum);
    return o;
}

core::Result<ScenarioDefinition> ScenarioCodec::deserialize_binary(
    const std::vector<std::uint8_t>& bytes) {
    if (bytes.size() < 24U) {
        return core::Status::failure(core::ErrorCode::InvalidArgument, "FVSM buffer truncated");
    }
    const std::size_t body_len = bytes.size() - 8U;
    const std::uint64_t expected_csum = fnv1a_bytes(bytes.data(), body_len);

    Reader rd(bytes);
    std::uint32_t magic = 0U;
    if (!rd.u32(magic) || magic != kSimulationScenarioMagic) {
        return core::Status::failure(core::ErrorCode::InvalidArgument, "Invalid FVSM magic");
    }

    ScenarioDefinition d;
    std::uint8_t preset_b = 0U;
    if (!rd.u16(d.version.major) || !rd.u16(d.version.minor) || !rd.u16(d.version.patch) ||
        d.version.major != kSimulationScenarioVersion.major ||
        !rd.u64(d.scenario_id) || !rd.u8(preset_b) || !rd.str(d.name) ||
        !rd.str(d.description) || !rd.str(d.environment_tag) || !rd.u64(d.deterministic_seed) ||
        !rd.u32(d.tick_interval_ms) || !rd.f64(d.duration_limit_s) || !rd.u64(d.start_time_ns)) {
        return core::Status::failure(core::ErrorCode::InvalidArgument, "Truncated FVSM header");
    }
    d.preset = static_cast<ScenarioPresetKind>(preset_b);

    if (!rd.u64(d.building.building_id) || !rd.str(d.building.building_name) ||
        !rd.u64(d.building.map_revision) || !rd.u32(d.building.floor_count) ||
        !rd.u32(d.building.rooms_per_floor) || !rd.u32(d.building.exits_per_floor) ||
        !rd.f64(d.building.floor_height_m) || !rd.f64(d.building.room_width_m) ||
        !rd.f64(d.building.room_depth_m) || !rd.str(d.building.optional_building_json_path)) {
        return core::Status::failure(core::ErrorCode::InvalidArgument, "Truncated FVSM building");
    }

    std::uint32_t cnt = 0U;
    if (!rd.u32(cnt) || cnt > 10000U) {
        return core::Status::failure(core::ErrorCode::InvalidArgument, "Invalid fire origin count");
    }
    d.fire_origins.resize(cnt);
    for (auto& fo : d.fire_origins) {
        std::uint8_t fc = 0U;
        if (!rd.u64(fo.origin_id) || !rd.u64(fo.floor_id) || !rd.u64(fo.room_id) ||
            !rd.pt3(fo.position) || !rd.u8(fc) || !rd.f64(fo.initial_hrr_kw) ||
            !rd.f64(fo.initial_temperature_k) || !rd.f64(fo.initial_smoke_density) ||
            !rd.f64(fo.ignition_delay_s) || !rd.f64(fo.explosion_overpressure_kpa)) {
            return core::Status::failure(core::ErrorCode::InvalidArgument, "Truncated fire origin");
        }
        fo.fuel_class = static_cast<sensors::FireMaterialClass>(fc);
    }

    if (!rd.f64(d.weather.ambient_temperature_c) || !rd.f64(d.weather.wind_speed_mps) ||
        !rd.f64(d.weather.wind_heading_deg) || !rd.f64(d.weather.relative_humidity_pct) ||
        !rd.f64(d.weather.barometric_pressure_hpa) || !rd.str(d.weather.condition) ||
        !rd.bl(d.hvac.active) || !rd.f64(d.hvac.supply_airflow_m3_per_s) ||
        !rd.f64(d.hvac.exhaust_airflow_m3_per_s) || !rd.bl(d.hvac.smoke_damper_auto_close) ||
        !rd.bl(d.hvac.pressurized_stairwells) || !rd.u32(cnt) || cnt > 1000U) {
        return core::Status::failure(core::ErrorCode::InvalidArgument, "Truncated weather/HVAC");
    }
    d.hvac.disabled_floor_ids.resize(cnt);
    for (auto& fl : d.hvac.disabled_floor_ids) {
        if (!rd.u64(fl)) {
            return core::Status::failure(core::ErrorCode::InvalidArgument, "Truncated HVAC floor");
        }
    }

    if (!rd.u32(cnt) || cnt > 100000U) {
        return core::Status::failure(core::ErrorCode::InvalidArgument, "Invalid occupant count");
    }
    d.occupants.resize(cnt);
    for (auto& occ : d.occupants) {
        std::uint8_t rb = 0U;
        if (!rd.u64(occ.spawn_id) || !rd.u8(rb) || !rd.u32(occ.count) ||
            !rd.u64(occ.floor_id) || !rd.u64(occ.room_id) || !rd.pt3(occ.position) ||
            !rd.f64(occ.mobility_factor) || !rd.str(occ.label)) {
            return core::Status::failure(core::ErrorCode::InvalidArgument, "Truncated occupant");
        }
        occ.role = static_cast<sensors::TrackedPersonRole>(rb);
    }

    if (!rd.u32(cnt) || cnt > 10000U) {
        return core::Status::failure(core::ErrorCode::InvalidArgument, "Invalid firefighter count");
    }
    d.firefighters.resize(cnt);
    for (auto& ff : d.firefighters) {
        std::uint8_t bh = 0U;
        if (!rd.u64(ff.firefighter_id) || !rd.str(ff.callsign) || !rd.str(ff.squad_id) ||
            !rd.u64(ff.entry_floor_id) || !rd.u64(ff.entry_room_id) ||
            !rd.pt3(ff.entry_position) || !rd.f64(ff.initial_scba_bar) || !rd.u8(bh)) {
            return core::Status::failure(core::ErrorCode::InvalidArgument, "Truncated firefighter");
        }
        ff.initial_behavior = static_cast<SimulatedResponderBehavior>(bh);
    }

    if (!rd.u32(cnt) || cnt > 100000U) {
        return core::Status::failure(core::ErrorCode::InvalidArgument, "Invalid sensor count");
    }
    d.sensors.resize(cnt);
    for (auto& s : d.sensors) {
        std::uint8_t tb = 0U;
        if (!rd.u64(s.sensor_id) || !rd.u8(tb) || !rd.u64(s.floor_id) || !rd.u64(s.room_id) ||
            !rd.pt3(s.position) || !rd.bl(s.online) || !rd.bl(s.faulted) ||
            !rd.f64(s.battery_percent) || !rd.f64(s.signal_strength_dbm) ||
            !rd.f64(s.drift_offset) || !rd.f64(s.sampling_hz)) {
            return core::Status::failure(core::ErrorCode::InvalidArgument, "Truncated sensor");
        }
        s.type = static_cast<sensors::UniversalSensorType>(tb);
    }

    if (!rd.u32(cnt) || cnt > 10000U) {
        return core::Status::failure(core::ErrorCode::InvalidArgument, "Invalid evaluation criteria count");
    }
    d.evaluation_criteria.resize(cnt);
    for (auto& cr : d.evaluation_criteria) {
        if (!rd.u64(cr.criterion_id) || !rd.str(cr.title) || !rd.u64(cr.target_floor_id) ||
            !rd.u64(cr.target_room_id) || !rd.f64(cr.deadline_s) || !rd.bl(cr.mandatory)) {
            return core::Status::failure(core::ErrorCode::InvalidArgument, "Truncated criterion");
        }
    }

    if (!rd.u32(cnt) || cnt > 100000U) {
        return core::Status::failure(core::ErrorCode::InvalidArgument, "Invalid timeline count");
    }
    d.timeline.resize(cnt);
    for (auto& ms : d.timeline) {
        if (!rd.f64(ms.offset_s) || !rd.str(ms.event_kind) || !rd.str(ms.title) ||
            !rd.u64(ms.target_floor_id) || !rd.u64(ms.target_room_id) ||
            !rd.f64(ms.severity) || !rd.str(ms.payload_summary)) {
            return core::Status::failure(core::ErrorCode::InvalidArgument, "Truncated milestone");
        }
    }

    auto read_rules = [&](std::vector<ScenarioConditionRule>& rules) -> bool {
        std::uint32_t rc = 0U;
        if (!rd.u32(rc) || rc > 10000U) return false;
        rules.resize(rc);
        for (auto& r : rules) {
            std::uint8_t mb = 0U, cb = 0U;
            if (!rd.u64(r.rule_id) || !rd.u8(mb) || !rd.u8(cb) ||
                !rd.f64(r.threshold_value) || !rd.str(r.description)) {
                return false;
            }
            r.metric = static_cast<ScenarioRuleMetricKind>(mb);
            r.comparison = static_cast<RuleComparisonKind>(cb);
        }
        return true;
    };
    if (!read_rules(d.success_conditions) || !read_rules(d.failure_conditions)) {
        return core::Status::failure(core::ErrorCode::InvalidArgument, "Truncated condition rules");
    }

    std::uint64_t stored_csum = 0U;
    if (rd.pos() != body_len || !rd.u64(stored_csum) || stored_csum != expected_csum) {
        return core::Status::failure(core::ErrorCode::InvalidArgument, "FVSM checksum mismatch");
    }
    return d;
}

std::string ScenarioCodec::to_json(const ScenarioDefinition& def) {
    std::ostringstream os;
    os << "{"
       << "\"scenario_id\":" << def.scenario_id << ","
       << "\"preset\":\"" << to_string(def.preset) << "\","
       << "\"name\":\"" << json_escape(def.name) << "\","
       << "\"environment_tag\":\"" << json_escape(def.environment_tag) << "\","
       << "\"seed\":" << def.deterministic_seed << ","
       << "\"floors\":" << def.building.floor_count << ","
       << "\"fire_origins\":" << def.fire_origins.size() << ","
       << "\"occupants\":" << def.total_occupant_count() << ","
       << "\"firefighters\":" << def.firefighters.size() << ","
       << "\"sensors\":" << def.sensors.size() << ","
       << "\"evaluation_criteria\":" << def.evaluation_criteria.size() << ","
       << "\"timeline_milestones\":" << def.timeline.size() << ","
       << "\"success_rules\":" << def.success_conditions.size() << ","
       << "\"failure_rules\":" << def.failure_conditions.size()
       << "}";
    return os.str();
}

core::Status ScenarioCodec::save_binary_file(const ScenarioDefinition& def,
                                             const std::string& file_path) {
    const auto bytes = serialize_binary(def);
    std::ofstream ofs(file_path, std::ios::binary | std::ios::trunc);
    if (!ofs.is_open()) {
        return core::Status::failure(core::ErrorCode::InternalError,
                                     "Unable to open scenario binary file for writing");
    }
    ofs.write(reinterpret_cast<const char*>(bytes.data()),
              static_cast<std::streamsize>(bytes.size()));
    return ofs.good()
               ? core::Status::success()
               : core::Status::failure(core::ErrorCode::InternalError, "Write failed");
}

core::Result<ScenarioDefinition> ScenarioCodec::load_binary_file(const std::string& file_path) {
    std::ifstream ifs(file_path, std::ios::binary | std::ios::ate);
    if (!ifs.is_open()) {
        return core::Status::failure(core::ErrorCode::NotFound, "Scenario file not found");
    }
    const auto sz = ifs.tellg();
    if (sz <= 0) {
        return core::Status::failure(core::ErrorCode::InvalidArgument, "Empty scenario file");
    }
    ifs.seekg(0, std::ios::beg);
    std::vector<std::uint8_t> buf(static_cast<std::size_t>(sz));
    if (!ifs.read(reinterpret_cast<char*>(buf.data()), sz)) {
        return core::Status::failure(core::ErrorCode::InternalError, "Read failed");
    }
    return deserialize_binary(buf);
}

ScenarioEngine::ScenarioEngine(std::string engine_id)
    : id_(engine_id.empty() ? "sim-scenario-engine" : std::move(engine_id)) {}

void ScenarioEngine::load_builtin_catalog(std::uint64_t seed) {
    std::lock_guard<std::mutex> lock(mutex_);
    for (const auto p : ScenarioCatalog::all_presets()) {
        ScenarioDefinition def = ScenarioCatalog::create_preset(p, seed);
        catalog_[def.scenario_id] = std::move(def);
    }
}

core::Result<ScenarioValidationReport> ScenarioEngine::register_scenario(ScenarioDefinition def) {
    const ScenarioValidationReport rep = ScenarioValidator::validate(def);
    if (!rep.valid) {
        return core::Status::failure(
            core::ErrorCode::InvalidArgument,
            rep.errors.empty() ? "Invalid scenario" : rep.errors.front());
    }
    std::lock_guard<std::mutex> lock(mutex_);
    catalog_[def.scenario_id] = std::move(def);
    return rep;
}

core::Status ScenarioEngine::activate_scenario(std::uint64_t scenario_id) {
    std::lock_guard<std::mutex> lock(mutex_);
    const auto it = catalog_.find(scenario_id);
    if (it == catalog_.end()) {
        return core::Status::failure(core::ErrorCode::NotFound, "Scenario ID not found in catalog");
    }
    active_id_ = scenario_id;
    start_time_ns_ = it->second.start_time_ns;
    sim_clock_.set_time(time::Timestamp{start_time_ns_, time::ClockDomain::Steady});
    status_ = ScenarioExecutionStatus::Running;
    return core::Status::success();
}

core::Status ScenarioEngine::activate_preset(ScenarioPresetKind preset, std::uint64_t seed) {
    ScenarioDefinition def = ScenarioCatalog::create_preset(preset, seed);
    const auto rep = ScenarioValidator::validate(def);
    if (!rep.valid) {
        return core::Status::failure(core::ErrorCode::InvalidArgument, "Preset failed validation");
    }
    std::lock_guard<std::mutex> lock(mutex_);
    const std::uint64_t sid = def.scenario_id;
    catalog_[sid] = std::move(def);
    active_id_ = sid;
    start_time_ns_ = catalog_[sid].start_time_ns;
    sim_clock_.set_time(time::Timestamp{start_time_ns_, time::ClockDomain::Steady});
    status_ = ScenarioExecutionStatus::Running;
    return core::Status::success();
}

void ScenarioEngine::reset_active_scenario() {
    std::lock_guard<std::mutex> lock(mutex_);
    if (!active_id_.has_value()) {
        return;
    }
    sim_clock_.set_time(time::Timestamp{start_time_ns_, time::ClockDomain::Steady});
    status_ = ScenarioExecutionStatus::Running;
}

void ScenarioEngine::step_clock(double dt_seconds) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (status_ != ScenarioExecutionStatus::Running || dt_seconds <= 0.0) {
        return;
    }
    const std::int64_t dt_ns = static_cast<std::int64_t>(std::llround(dt_seconds * 1.0e9));
    sim_clock_.advance_by(time::Duration::from_nanoseconds(dt_ns));
}

ScenarioOutcomeEvaluation ScenarioEngine::evaluate_outcomes(const ScenarioOutcomeInputs& inputs) {
    std::lock_guard<std::mutex> lock(mutex_);
    ScenarioOutcomeEvaluation out;
    if (!active_id_.has_value()) {
        out.status = ScenarioExecutionStatus::Idle;
        return out;
    }
    const auto it = catalog_.find(*active_id_);
    if (it == catalog_.end()) {
        out.status = ScenarioExecutionStatus::Idle;
        return out;
    }
    const auto& def = it->second;

    for (const auto& rule : def.failure_conditions) {
        if (rule_satisfied(rule, inputs)) {
            out.triggered_failure_rules.push_back(rule.description);
        }
    }
    for (const auto& rule : def.success_conditions) {
        if (rule_satisfied(rule, inputs)) {
            out.satisfied_success_rules.push_back(rule.description);
        }
    }

    const std::size_t total_crit =
        std::max<std::size_t>(1U, def.success_conditions.size());
    out.completion_ratio = static_cast<double>(out.satisfied_success_rules.size()) /
                           static_cast<double>(total_crit);

    const double base_score = 100.0 * out.completion_ratio;
    const double penalty =
        static_cast<double>(inputs.casualties_count) * 40.0 +
        static_cast<double>(inputs.collapsed_rooms) * 25.0 +
        static_cast<double>(inputs.fire_growth_rooms) * 3.0;
    out.scenario_score = std::clamp(base_score - penalty, 0.0, 100.0);

    if (!out.triggered_failure_rules.empty()) {
        status_ = ScenarioExecutionStatus::Failed;
        out.status = status_;
        return out;
    }
    if (!def.success_conditions.empty() &&
        out.satisfied_success_rules.size() == def.success_conditions.size()) {
        status_ = ScenarioExecutionStatus::Succeeded;
        out.status = status_;
        return out;
    }

    out.status = status_;
    return out;
}

core::Result<ScenarioFacilitySnapshot> ScenarioEngine::build_facility_snapshot() const {
    std::lock_guard<std::mutex> lock(mutex_);
    if (!active_id_.has_value()) {
        return core::Status::failure(core::ErrorCode::NotFound, "No active scenario selected");
    }
    const auto it = catalog_.find(*active_id_);
    if (it == catalog_.end()) {
        return core::Status::failure(core::ErrorCode::NotFound, "Active scenario missing");
    }
    const auto& def = it->second;
    const auto& b = def.building;

    ScenarioFacilitySnapshot snap;
    snap.scenario_id = def.scenario_id;
    snap.building_id = b.building_id;
    snap.building_name = b.building_name;
    snap.environment_tag = def.environment_tag;
    snap.map_revision = b.map_revision;

    const double total_w = static_cast<double>(b.rooms_per_floor) * b.room_width_m;
    const double total_d = b.room_depth_m;

    for (std::uint32_t f = 1U; f <= b.floor_count; ++f) {
        const double elev = static_cast<double>(f - 1U) * b.floor_height_m;
        snap.floors.push_back({f, f - 1U, elev, b.floor_height_m, total_w, total_d,
                               "Floor " + std::to_string(f)});
        for (std::uint32_t r = 1U; r <= b.rooms_per_floor; ++r) {
            const std::uint64_t rid = static_cast<std::uint64_t>(f) * 100U + r;
            const double x0 = static_cast<double>(r - 1U) * b.room_width_m;
            const double x1 = x0 + b.room_width_m;
            snap.rooms.push_back({rid, f, "R-" + std::to_string(rid), x0, 0.0, x1, total_d,
                                  b.floor_height_m - 0.2});
        }
        for (std::uint32_t e = 1U; e <= b.exits_per_floor; ++e) {
            const std::uint64_t eid = static_cast<std::uint64_t>(f) * 1000U + e;
            const double ex_x = (e % 2U == 1U) ? 0.5 : (total_w - 0.5);
            snap.exits.push_back(
                {eid, f, {ex_x, total_d * 0.5, elev}, "Exit-" + std::to_string(eid)});
        }
    }

    if (b.floor_count > 1U) {
        snap.staircases.push_back({1U, 1U, b.floor_count, {total_w - 1.0, total_d - 1.0}, "Stair-A"});
        snap.elevators.push_back({1U, 1U, b.floor_count, {1.0, total_d - 1.0}, "Elev-1"});
    }

    copy_vec(snap.sensors, def.sensors);
    copy_vec(snap.initial_occupants, def.occupants);
    copy_vec(snap.initial_firefighters, def.firefighters);
    return snap;
}

std::optional<ScenarioDefinition> ScenarioEngine::active_scenario() const {
    std::lock_guard<std::mutex> lock(mutex_);
    if (!active_id_.has_value()) {
        return std::nullopt;
    }
    const auto it = catalog_.find(*active_id_);
    return (it != catalog_.end()) ? std::optional<ScenarioDefinition>(it->second) : std::nullopt;
}

std::optional<ScenarioDefinition> ScenarioEngine::find_scenario(std::uint64_t scenario_id) const {
    std::lock_guard<std::mutex> lock(mutex_);
    const auto it = catalog_.find(scenario_id);
    return (it != catalog_.end()) ? std::optional<ScenarioDefinition>(it->second) : std::nullopt;
}

std::vector<std::uint64_t> ScenarioEngine::registered_ids() const {
    std::lock_guard<std::mutex> lock(mutex_);
    std::vector<std::uint64_t> ids;
    ids.reserve(catalog_.size());
    for (const auto& [k, v] : catalog_) {
        (void)v;
        ids.push_back(k);
    }
    return ids;
}

ScenarioExecutionStatus ScenarioEngine::execution_status() const noexcept {
    std::lock_guard<std::mutex> lock(mutex_);
    return status_;
}

time::Timestamp ScenarioEngine::simulation_time() const noexcept {
    return sim_clock_.now();
}

double ScenarioEngine::elapsed_seconds() const noexcept {
    std::lock_guard<std::mutex> lock(mutex_);
    const std::uint64_t now_ns = sim_clock_.now().nanoseconds();
    if (now_ns <= start_time_ns_) {
        return 0.0;
    }
    return static_cast<double>(now_ns - start_time_ns_) / 1.0e9;
}

} // namespace firevision::simulation
