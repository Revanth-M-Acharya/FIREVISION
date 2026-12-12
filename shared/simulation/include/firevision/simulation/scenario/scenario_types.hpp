#ifndef FIREVISION_SIMULATION_SCENARIO_SCENARIO_TYPES_HPP
#define FIREVISION_SIMULATION_SCENARIO_SCENARIO_TYPES_HPP

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "firevision/geometry/geometry.hpp"
#include "firevision/sensors/fire_prediction_types.hpp"
#include "firevision/sensors/occupancy_types.hpp"
#include "firevision/sensors/sensor_types.hpp"
#include "firevision/serialization/serialization.hpp"
#include "firevision/simulation/simulation_types.hpp"

namespace firevision::simulation {

enum class ScenarioPresetKind : std::uint8_t {
    KitchenFire = 0U,
    OfficeFire = 1U,
    ElectricalFire = 2U,
    BasementFire = 3U,
    TransformerExplosion = 4U,
    GasLeak = 5U,
    ChemicalLeak = 6U,
    MultiFloorFire = 7U,
    Flashover = 8U,
    Backdraft = 9U,
    NightShift = 10U,
    SchoolEvacuation = 11U,
    HospitalEvacuation = 12U,
    IndustrialAccident = 13U,
    EarthquakePlusFire = 14U,
    Custom = 15U
};

inline constexpr std::size_t kScenarioPresetCount = 16U;

[[nodiscard]] constexpr const char* to_string(ScenarioPresetKind p) noexcept {
    switch (p) {
        case ScenarioPresetKind::KitchenFire: return "KitchenFire";
        case ScenarioPresetKind::OfficeFire: return "OfficeFire";
        case ScenarioPresetKind::ElectricalFire: return "ElectricalFire";
        case ScenarioPresetKind::BasementFire: return "BasementFire";
        case ScenarioPresetKind::TransformerExplosion: return "TransformerExplosion";
        case ScenarioPresetKind::GasLeak: return "GasLeak";
        case ScenarioPresetKind::ChemicalLeak: return "ChemicalLeak";
        case ScenarioPresetKind::MultiFloorFire: return "MultiFloorFire";
        case ScenarioPresetKind::Flashover: return "Flashover";
        case ScenarioPresetKind::Backdraft: return "Backdraft";
        case ScenarioPresetKind::NightShift: return "NightShift";
        case ScenarioPresetKind::SchoolEvacuation: return "SchoolEvacuation";
        case ScenarioPresetKind::HospitalEvacuation: return "HospitalEvacuation";
        case ScenarioPresetKind::IndustrialAccident: return "IndustrialAccident";
        case ScenarioPresetKind::EarthquakePlusFire: return "EarthquakePlusFire";
        case ScenarioPresetKind::Custom: return "Custom";
    }
    return "Custom";
}

// Pure synthetic responder behavior tag (Phase 5 simulation only — not Phase 6 mission state).
enum class SimulatedResponderBehavior : std::uint8_t {
    Idle = 0U,
    Staging = 1U,
    Patrol = 2U,
    Advancing = 3U,
    Searching = 4U,
    Retreating = 5U,
    Exiting = 6U
};

[[nodiscard]] constexpr const char* to_string(SimulatedResponderBehavior b) noexcept {
    switch (b) {
        case SimulatedResponderBehavior::Idle: return "Idle";
        case SimulatedResponderBehavior::Staging: return "Staging";
        case SimulatedResponderBehavior::Patrol: return "Patrol";
        case SimulatedResponderBehavior::Advancing: return "Advancing";
        case SimulatedResponderBehavior::Searching: return "Searching";
        case SimulatedResponderBehavior::Retreating: return "Retreating";
        case SimulatedResponderBehavior::Exiting: return "Exiting";
    }
    return "Idle";
}

enum class ScenarioRuleMetricKind : std::uint8_t {
    AllOccupantsEvacuated = 0U,
    TrappedOccupantsCount = 1U,
    ActiveFireRoomsCount = 2U,
    MaxRoomTemperatureK = 3U,
    UnresolvedMaydayCount = 4U,
    MinFirefighterScbaBar = 5U,
    CollapsedRoomsCount = 6U,
    ElapsedSeconds = 7U,
    CompletedCriteriaCount = 8U,
    CasualtiesCount = 9U,
    FireGrowthRoomsCount = 10U
};

enum class RuleComparisonKind : std::uint8_t {
    LessOrEqual = 0U,
    GreaterOrEqual = 1U,
    Equal = 2U
};

enum class ScenarioExecutionStatus : std::uint8_t {
    Idle = 0U,
    Running = 1U,
    Paused = 2U,
    Succeeded = 3U,
    Failed = 4U
};

struct ScenarioBuildingConfig {
    std::uint64_t building_id{1U};
    std::string building_name{"FireVision Synthetic Facility"};
    std::uint64_t map_revision{1U};
    std::uint32_t floor_count{4U};
    std::uint32_t rooms_per_floor{4U};
    std::uint32_t exits_per_floor{2U};
    double floor_height_m{3.2};
    double room_width_m{8.0};
    double room_depth_m{8.0};
    std::string optional_building_json_path{};

    [[nodiscard]] bool operator==(const ScenarioBuildingConfig& other) const noexcept;
};

struct FireOriginSpec {
    std::uint64_t origin_id{1U};
    std::uint64_t floor_id{1U};
    std::uint64_t room_id{101U};
    geometry::Point3D position{4.0, 4.0, 0.2};
    sensors::FireMaterialClass fuel_class{sensors::FireMaterialClass::StandardCommercial};
    double initial_hrr_kw{150.0};
    double initial_temperature_k{480.0};
    double initial_smoke_density{0.4};
    double ignition_delay_s{0.0};
    double explosion_overpressure_kpa{0.0};

    [[nodiscard]] bool operator==(const FireOriginSpec& other) const noexcept;
};

struct ScenarioWeatherSpec {
    double ambient_temperature_c{22.0};
    double wind_speed_mps{3.0};
    double wind_heading_deg{90.0};
    double relative_humidity_pct{45.0};
    double barometric_pressure_hpa{1013.25};
    std::string condition{"Clear"};

    [[nodiscard]] bool operator==(const ScenarioWeatherSpec& other) const noexcept;
};

struct ScenarioHvacSpec {
    bool active{true};
    double supply_airflow_m3_per_s{4.0};
    double exhaust_airflow_m3_per_s{4.5};
    bool smoke_damper_auto_close{true};
    bool pressurized_stairwells{true};
    std::vector<std::uint64_t> disabled_floor_ids{};

    ScenarioHvacSpec() = default;
    ScenarioHvacSpec(const ScenarioHvacSpec& other);
    ScenarioHvacSpec(ScenarioHvacSpec&& other) noexcept = default;
    ScenarioHvacSpec& operator=(const ScenarioHvacSpec& other);
    ScenarioHvacSpec& operator=(ScenarioHvacSpec&& other) noexcept = default;
    ~ScenarioHvacSpec() = default;

    [[nodiscard]] bool operator==(const ScenarioHvacSpec& other) const noexcept;
};

struct ScenarioOccupantSpawn {
    std::uint64_t spawn_id{1U};
    sensors::TrackedPersonRole role{sensors::TrackedPersonRole::People};
    std::uint32_t count{1U};
    std::uint64_t floor_id{1U};
    std::uint64_t room_id{101U};
    geometry::Point3D position{2.0, 2.0, 0.0};
    double mobility_factor{1.0};
    std::string label{};

    [[nodiscard]] bool operator==(const ScenarioOccupantSpawn& other) const noexcept;
};

struct ScenarioFirefighterSpawn {
    std::uint64_t firefighter_id{1U};
    std::string callsign{"ENGINE-1"};
    std::string squad_id{"Alpha"};
    std::uint64_t entry_floor_id{1U};
    std::uint64_t entry_room_id{101U};
    geometry::Point3D entry_position{0.5, 4.0, 0.0};
    double initial_scba_bar{290.0};
    SimulatedResponderBehavior initial_behavior{SimulatedResponderBehavior::Staging};

    [[nodiscard]] bool operator==(const ScenarioFirefighterSpawn& other) const noexcept;
};

struct ScenarioSensorSpec {
    std::uint64_t sensor_id{1U};
    sensors::UniversalSensorType type{sensors::UniversalSensorType::Smoke};
    std::uint64_t floor_id{1U};
    std::uint64_t room_id{101U};
    geometry::Point3D position{4.0, 4.0, 2.8};
    bool online{true};
    bool faulted{false};
    double battery_percent{100.0};
    double signal_strength_dbm{-58.0};
    double drift_offset{0.0};
    double sampling_hz{1.0};

    [[nodiscard]] bool operator==(const ScenarioSensorSpec& other) const noexcept;
};

// Simulation-internal evaluation benchmark (NOT Phase 6 operational Mission Objective).
struct ScenarioEvaluationCriterion {
    std::uint64_t criterion_id{1U};
    std::string title{};
    std::uint64_t target_floor_id{1U};
    std::uint64_t target_room_id{101U};
    double deadline_s{300.0};
    bool mandatory{true};

    [[nodiscard]] bool operator==(const ScenarioEvaluationCriterion& other) const noexcept;
};

struct ScenarioTimelineMilestone {
    double offset_s{0.0};
    std::string event_kind{};
    std::string title{};
    std::uint64_t target_floor_id{1U};
    std::uint64_t target_room_id{101U};
    double severity{0.5};
    std::string payload_summary{};

    [[nodiscard]] bool operator==(const ScenarioTimelineMilestone& other) const noexcept;
};

struct ScenarioConditionRule {
    std::uint64_t rule_id{1U};
    ScenarioRuleMetricKind metric{ScenarioRuleMetricKind::AllOccupantsEvacuated};
    RuleComparisonKind comparison{RuleComparisonKind::Equal};
    double threshold_value{1.0};
    std::string description{};

    [[nodiscard]] bool operator==(const ScenarioConditionRule& other) const noexcept;
};

// Renderer-agnostic canonical facility geometry & actor initial state produced by Phase 5
// for downstream Phase 2 (Building State Engine) ingestion.
struct ScenarioFloorDesc {
    std::uint64_t floor_id{0U};
    std::uint32_t floor_index{0U};
    double elevation_m{0.0};
    double height_m{3.2};
    double width_m{32.0};
    double depth_m{8.0};
    std::string name{};
};

struct ScenarioRoomDesc {
    std::uint64_t room_id{0U};
    std::uint64_t floor_id{0U};
    std::string name{};
    double min_x_m{0.0};
    double min_y_m{0.0};
    double max_x_m{8.0};
    double max_y_m{8.0};
    double ceiling_height_m{3.0};
};

struct ScenarioExitDesc {
    std::uint64_t exit_id{0U};
    std::uint64_t floor_id{0U};
    geometry::Point3D position{};
    std::string name{};
};

struct ScenarioStairDesc {
    std::uint64_t stair_id{0U};
    std::uint64_t min_floor_id{1U};
    std::uint64_t max_floor_id{1U};
    geometry::Point2D position{};
    std::string name{};
};

struct ScenarioElevatorDesc {
    std::uint64_t elevator_id{0U};
    std::uint64_t min_floor_id{1U};
    std::uint64_t max_floor_id{1U};
    geometry::Point2D position{};
    std::string name{};
};

struct ScenarioFacilitySnapshot {
    std::uint64_t scenario_id{0U};
    std::uint64_t building_id{1U};
    std::string building_name{};
    std::string environment_tag{kSimulatedEnvironmentTag};
    std::uint64_t map_revision{1U};

    std::vector<ScenarioFloorDesc> floors{};
    std::vector<ScenarioRoomDesc> rooms{};
    std::vector<ScenarioExitDesc> exits{};
    std::vector<ScenarioStairDesc> staircases{};
    std::vector<ScenarioElevatorDesc> elevators{};
    std::vector<ScenarioSensorSpec> sensors{};
    std::vector<ScenarioOccupantSpawn> initial_occupants{};
    std::vector<ScenarioFirefighterSpawn> initial_firefighters{};

    ScenarioFacilitySnapshot() = default;
    ScenarioFacilitySnapshot(const ScenarioFacilitySnapshot& other);
    ScenarioFacilitySnapshot(ScenarioFacilitySnapshot&& other) noexcept = default;
    ScenarioFacilitySnapshot& operator=(const ScenarioFacilitySnapshot& other);
    ScenarioFacilitySnapshot& operator=(ScenarioFacilitySnapshot&& other) noexcept = default;
    ~ScenarioFacilitySnapshot() = default;
};

struct ScenarioDefinition final : public serialization::Serializable {
    std::uint64_t scenario_id{1U};
    ScenarioPresetKind preset{ScenarioPresetKind::OfficeFire};
    std::string name{};
    std::string description{};
    std::string environment_tag{kSimulatedEnvironmentTag};
    serialization::ContractVersion version{kSimulationScenarioVersion};
    std::uint64_t deterministic_seed{42ULL};
    std::uint32_t tick_interval_ms{20U};
    double duration_limit_s{900.0};
    std::uint64_t start_time_ns{1000000000000ULL};

    ScenarioBuildingConfig building{};
    std::vector<FireOriginSpec> fire_origins{};
    ScenarioWeatherSpec weather{};
    ScenarioHvacSpec hvac{};
    std::vector<ScenarioOccupantSpawn> occupants{};
    std::vector<ScenarioFirefighterSpawn> firefighters{};
    std::vector<ScenarioSensorSpec> sensors{};
    std::vector<ScenarioEvaluationCriterion> evaluation_criteria{};
    std::vector<ScenarioTimelineMilestone> timeline{};
    std::vector<ScenarioConditionRule> success_conditions{};
    std::vector<ScenarioConditionRule> failure_conditions{};

    ScenarioDefinition() = default;
    ScenarioDefinition(const ScenarioDefinition& other);
    ScenarioDefinition(ScenarioDefinition&& other) noexcept = default;
    ScenarioDefinition& operator=(const ScenarioDefinition& other);
    ScenarioDefinition& operator=(ScenarioDefinition&& other) noexcept = default;
    ~ScenarioDefinition() override = default;

    [[nodiscard]] serialization::ContractVersion schema_version() const noexcept override {
        return version;
    }

    [[nodiscard]] std::uint32_t total_occupant_count() const noexcept;
    [[nodiscard]] bool operator==(const ScenarioDefinition& other) const noexcept;
};

struct ScenarioValidationReport {
    bool valid{false};
    std::vector<std::string> errors{};
    std::vector<std::string> warnings{};

    ScenarioValidationReport() = default;
    ScenarioValidationReport(const ScenarioValidationReport& other);
    ScenarioValidationReport(ScenarioValidationReport&& other) noexcept = default;
    ScenarioValidationReport& operator=(const ScenarioValidationReport& other);
    ScenarioValidationReport& operator=(ScenarioValidationReport&& other) noexcept = default;
    ~ScenarioValidationReport() = default;
};

struct ScenarioOutcomeInputs {
    double elapsed_s{0.0};
    std::size_t evacuated_occupants{0U};
    std::size_t remaining_occupants{0U};
    std::size_t trapped_occupants{0U};
    std::size_t casualties_count{0U};
    std::size_t active_fire_rooms{0U};
    std::size_t fire_growth_rooms{0U};
    double max_room_temperature_k{293.15};
    std::size_t unresolved_maydays{0U};
    double min_scba_bar{290.0};
    std::size_t collapsed_rooms{0U};
    std::size_t completed_criteria{0U};
};

struct ScenarioOutcomeEvaluation {
    ScenarioExecutionStatus status{ScenarioExecutionStatus::Running};
    double completion_ratio{0.0};
    double scenario_score{0.0};
    std::vector<std::string> satisfied_success_rules{};
    std::vector<std::string> triggered_failure_rules{};

    ScenarioOutcomeEvaluation() = default;
    ScenarioOutcomeEvaluation(const ScenarioOutcomeEvaluation& other);
    ScenarioOutcomeEvaluation(ScenarioOutcomeEvaluation&& other) noexcept = default;
    ScenarioOutcomeEvaluation& operator=(const ScenarioOutcomeEvaluation& other);
    ScenarioOutcomeEvaluation& operator=(ScenarioOutcomeEvaluation&& other) noexcept = default;
    ~ScenarioOutcomeEvaluation() = default;
};

} // namespace firevision::simulation

#endif // FIREVISION_SIMULATION_SCENARIO_SCENARIO_TYPES_HPP
