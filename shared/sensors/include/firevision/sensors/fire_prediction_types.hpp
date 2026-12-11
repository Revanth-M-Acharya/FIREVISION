#ifndef FIREVISION_SENSORS_FIRE_PREDICTION_TYPES_HPP
#define FIREVISION_SENSORS_FIRE_PREDICTION_TYPES_HPP

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "firevision/core/status.hpp"
#include "firevision/domain/ids/ids.hpp"
#include "firevision/serialization/serialization.hpp"
#include "firevision/time/time.hpp"

namespace firevision::sensors {

inline constexpr std::uint32_t kFirePredictionMagic = 0x46564650U; // "FVFP"
inline constexpr serialization::ContractVersion kFirePredictionContractVersion{1U, 0U, 0U};

enum class PredictionHorizon : std::uint8_t {
    TenSeconds = 0U,
    ThirtySeconds = 1U,
    OneMinute = 2U,
    FiveMinutes = 3U
};

inline constexpr std::size_t kPredictionHorizonCount = 4U;

[[nodiscard]] constexpr double horizon_seconds(PredictionHorizon h) noexcept {
    switch (h) {
        case PredictionHorizon::TenSeconds: return 10.0;
        case PredictionHorizon::ThirtySeconds: return 30.0;
        case PredictionHorizon::OneMinute: return 60.0;
        case PredictionHorizon::FiveMinutes: return 300.0;
    }
    return 10.0;
}

[[nodiscard]] constexpr const char* to_string(PredictionHorizon h) noexcept {
    switch (h) {
        case PredictionHorizon::TenSeconds: return "10s";
        case PredictionHorizon::ThirtySeconds: return "30s";
        case PredictionHorizon::OneMinute: return "1m";
        case PredictionHorizon::FiveMinutes: return "5m";
    }
    return "10s";
}

enum class FireMaterialClass : std::uint8_t {
    Unknown = 0U,
    NonCombustible = 1U,
    FireRetardant = 2U,
    StandardCommercial = 3U,
    HighFuelLoad = 4U,
    HazardousFuel = 5U
};

[[nodiscard]] constexpr const char* to_string(FireMaterialClass m) noexcept {
    switch (m) {
        case FireMaterialClass::Unknown: return "Unknown";
        case FireMaterialClass::NonCombustible: return "NonCombustible";
        case FireMaterialClass::FireRetardant: return "FireRetardant";
        case FireMaterialClass::StandardCommercial: return "StandardCommercial";
        case FireMaterialClass::HighFuelLoad: return "HighFuelLoad";
        case FireMaterialClass::HazardousFuel: return "HazardousFuel";
    }
    return "Unknown";
}

struct MaterialCombustionProfile {
    FireMaterialClass material_class{FireMaterialClass::StandardCommercial};
    double fuel_load_mj_per_m2{400.0};
    double peak_hrr_kw_per_m2{350.0};
    double growth_alpha_kw_per_s2{0.012};
    double soot_yield{0.08};
    double co_yield_factor{0.06};
    double flame_spread_multiplier{1.0};
    double ignition_temp_k{430.0};
    double flashover_temp_k{773.15};
};

[[nodiscard]] MaterialCombustionProfile default_material_profile(
    FireMaterialClass material_class) noexcept;

enum class RoomPredictionZoneKind : std::uint8_t {
    SafeZone = 0U,
    RefugeProtected = 1U,
    PreHazardWatch = 2U,
    SmokeHazardZone = 3U,
    ThermalHazardZone = 4U,
    ActiveFireCore = 5U
};

[[nodiscard]] constexpr const char* to_string(RoomPredictionZoneKind k) noexcept {
    switch (k) {
        case RoomPredictionZoneKind::SafeZone: return "SafeZone";
        case RoomPredictionZoneKind::RefugeProtected: return "RefugeProtected";
        case RoomPredictionZoneKind::PreHazardWatch: return "PreHazardWatch";
        case RoomPredictionZoneKind::SmokeHazardZone: return "SmokeHazardZone";
        case RoomPredictionZoneKind::ThermalHazardZone: return "ThermalHazardZone";
        case RoomPredictionZoneKind::ActiveFireCore: return "ActiveFireCore";
    }
    return "SafeZone";
}

struct CompartmentFireInput {
    domain::ids::RoomId room_id{};
    domain::ids::FloorId floor_id{};
    domain::ids::ZoneId zone_id{};
    std::string label{};
    double floor_area_sqm{25.0};
    double ceiling_height_m{3.0};
    FireMaterialClass material_class{FireMaterialClass::StandardCommercial};
    bool refuge_or_stair{false};
    double ambient_temperature_k{293.15};
    double initial_temperature_k{293.15};
    double initial_smoke_density{0.0};
    double initial_heat_flux_kw_m2{0.0};
    double initial_co_ppm{0.0};
    double initial_fire_probability{0.0};
    bool sprinkler_active{false};
    bool pressurized{false};

    [[nodiscard]] bool operator==(const CompartmentFireInput& other) const noexcept;
};

struct OpeningVentilationInput {
    std::uint64_t link_id{0U};
    domain::ids::RoomId from_room_id{};
    domain::ids::RoomId to_room_id{};
    bool is_door{false};
    bool is_window{false};
    bool is_stair_vertical{false};
    bool is_corridor_link{false};
    bool is_exterior{false};
    bool fire_rated{false};
    double width_m{1.0};
    double height_m{2.1};
    bool is_open{true};
    bool breached{false};
    double distance_m{3.0};

    [[nodiscard]] bool operator==(const OpeningVentilationInput& other) const noexcept;
};

struct HvacFlowInput {
    std::uint64_t hvac_id{0U};
    domain::ids::FloorId floor_id{};
    domain::ids::ZoneId zone_id{};
    domain::ids::RoomId room_id{};
    double airflow_m3_per_h{0.0};
    bool smoke_damper_closed{false};
    bool pressurized_stairwell{false};

    [[nodiscard]] bool operator==(const HvacFlowInput& other) const noexcept;
};

struct FirePredictionInput {
    domain::ids::BuildingId building_id{};
    time::Timestamp predicted_at{};
    std::vector<CompartmentFireInput> compartments{};
    std::vector<OpeningVentilationInput> openings{};
    std::vector<HvacFlowInput> hvac_units{};

    FirePredictionInput() = default;
    FirePredictionInput(const FirePredictionInput& other);
    FirePredictionInput(FirePredictionInput&& other) noexcept = default;
    FirePredictionInput& operator=(const FirePredictionInput& other);
    FirePredictionInput& operator=(FirePredictionInput&& other) noexcept = default;
    ~FirePredictionInput() = default;

    [[nodiscard]] bool operator==(const FirePredictionInput& other) const noexcept;
};

struct RoomFirePrediction {
    domain::ids::RoomId room_id{};
    domain::ids::FloorId floor_id{};
    domain::ids::ZoneId zone_id{};
    std::string label{};
    double predicted_temperature_k{293.15};
    double temperature_growth_k{0.0};
    double predicted_smoke_density{0.0};
    double smoke_growth{0.0};
    double predicted_heat_flux_kw_m2{0.0};
    double predicted_co_ppm{0.0};
    double predicted_visibility_m{30.0};
    double ignition_probability{0.0};
    double flashover_risk{0.0};
    std::optional<double> arrival_time_s{};
    bool affected{false};
    bool safe_for_occupancy{true};
    RoomPredictionZoneKind zone_kind{RoomPredictionZoneKind::SafeZone};

    [[nodiscard]] bool operator==(const RoomFirePrediction& other) const noexcept;
};

struct RiskZoneForecast {
    domain::ids::ZoneId zone_id{};
    domain::ids::FloorId floor_id{};
    domain::ids::RoomId room_id{};
    double peak_temperature_k{293.15};
    double peak_smoke_density{0.0};
    double risk_score{0.0};
    std::optional<double> earliest_arrival_s{};
    std::string reason{};

    [[nodiscard]] bool operator==(const RiskZoneForecast& other) const noexcept;
};

struct SafeZoneForecast {
    domain::ids::ZoneId zone_id{};
    domain::ids::FloorId floor_id{};
    domain::ids::RoomId room_id{};
    double max_temperature_k{293.15};
    double max_smoke_density{0.0};
    double min_visibility_m{30.0};
    double safety_margin{1.0};
    std::string reason{};

    [[nodiscard]] bool operator==(const SafeZoneForecast& other) const noexcept;
};

struct HorizonSpreadPrediction {
    PredictionHorizon horizon{PredictionHorizon::TenSeconds};
    double horizon_s{10.0};
    std::size_t affected_rooms{0U};
    std::vector<domain::ids::RoomId> affected_room_ids{};
    std::vector<RoomFirePrediction> room_predictions{};
    double max_temperature_k{293.15};
    double max_smoke_density{0.0};
    double max_heat_flux_kw_m2{0.0};
    double total_affected_area_sqm{0.0};
    double estimated_spread_velocity_m_per_s{0.0};
    std::vector<RiskZoneForecast> risk_zones{};
    std::vector<SafeZoneForecast> safe_zones{};
    std::string summary{};

    HorizonSpreadPrediction() = default;
    HorizonSpreadPrediction(const HorizonSpreadPrediction& other);
    HorizonSpreadPrediction(HorizonSpreadPrediction&& other) noexcept = default;
    HorizonSpreadPrediction& operator=(const HorizonSpreadPrediction& other);
    HorizonSpreadPrediction& operator=(HorizonSpreadPrediction&& other) noexcept = default;
    ~HorizonSpreadPrediction() = default;

    [[nodiscard]] const RoomFirePrediction* find_room(domain::ids::RoomId room_id) const noexcept;
    [[nodiscard]] bool operator==(const HorizonSpreadPrediction& other) const noexcept;
};

struct FirePredictionResult final : public serialization::Serializable {
    domain::ids::BuildingId building_id{};
    std::uint64_t prediction_sequence{0U};
    time::Timestamp predicted_at{};
    double ambient_temperature_k{293.15};
    std::vector<HorizonSpreadPrediction> horizons{};
    std::string summary{};

    FirePredictionResult() = default;
    FirePredictionResult(const FirePredictionResult& other);
    FirePredictionResult(FirePredictionResult&& other) noexcept = default;
    FirePredictionResult& operator=(const FirePredictionResult& other);
    FirePredictionResult& operator=(FirePredictionResult&& other) noexcept = default;
    ~FirePredictionResult() override = default;

    [[nodiscard]] serialization::ContractVersion schema_version() const noexcept override {
        return kFirePredictionContractVersion;
    }

    [[nodiscard]] const HorizonSpreadPrediction* horizon_prediction(
        PredictionHorizon horizon) const noexcept;
    [[nodiscard]] bool operator==(const FirePredictionResult& other) const noexcept;
};

struct FirePredictionConfig {
    double dt_seconds{1.0};
    double affected_temp_threshold_k{333.15};
    double affected_smoke_threshold{0.15};
    double affected_ignition_threshold{0.40};
    double safe_max_temp_k{313.15};
    double safe_max_smoke_density{0.05};
    double sprinkler_hrr_damping{0.35};
    double fire_door_resistance_s{1800.0};
    double hvac_coupling_gain{0.30};
    double stack_effect_buoyancy_gain{1.45};
    std::size_t max_compartments{4096U};
    std::size_t max_openings{16384U};
};

struct FirePredictionMetrics {
    std::uint64_t predictions_computed{0U};
    std::uint64_t total_rooms_simulated{0U};
    std::uint64_t sinks_notified{0U};
    std::uint64_t min_prediction_latency_ns{0U};
    std::uint64_t max_prediction_latency_ns{0U};
    std::uint64_t total_prediction_latency_ns{0U};

    [[nodiscard]] double average_prediction_latency_ns() const noexcept {
        if (predictions_computed == 0U) {
            return 0.0;
        }
        return static_cast<double>(total_prediction_latency_ns) /
               static_cast<double>(predictions_computed);
    }
};

class IFirePredictionSink {
public:
    virtual ~IFirePredictionSink() = default;
    [[nodiscard]] virtual std::string sink_name() const = 0;
    [[nodiscard]] virtual core::Status on_fire_prediction_updated(
        const FirePredictionResult& result) = 0;
};

class FirePredictionBinaryCodec final {
public:
    [[nodiscard]] static std::vector<std::uint8_t> serialize_result(
        const FirePredictionResult& result);
    [[nodiscard]] static core::Result<FirePredictionResult> deserialize_result(
        const std::vector<std::uint8_t>& bytes);
    [[nodiscard]] static std::string to_json(const FirePredictionResult& result);
};

} // namespace firevision::sensors

#endif // FIREVISION_SENSORS_FIRE_PREDICTION_TYPES_HPP
