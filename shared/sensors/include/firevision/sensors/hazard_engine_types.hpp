#ifndef FIREVISION_SENSORS_HAZARD_ENGINE_TYPES_HPP
#define FIREVISION_SENSORS_HAZARD_ENGINE_TYPES_HPP

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "firevision/core/status.hpp"
#include "firevision/domain/ids/ids.hpp"
#include "firevision/sensors/fire_prediction_types.hpp"
#include "firevision/sensors/occupancy_types.hpp"
#include "firevision/sensors/sensor_fusion_types.hpp"
#include "firevision/serialization/serialization.hpp"
#include "firevision/time/time.hpp"

namespace firevision::sensors {

inline constexpr std::uint32_t kHazardEngineMagic = 0x46564845U; // "FVHE"
inline constexpr serialization::ContractVersion kHazardEngineContractVersion{1U, 0U, 0U};

enum class RoomHazardSeverity : std::uint8_t {
    Safe = 0U,
    Advisory = 1U,
    Warning = 2U,
    Severe = 3U,
    Critical = 4U,
    Unsurvivable = 5U
};

[[nodiscard]] constexpr const char* to_string(RoomHazardSeverity sev) noexcept {
    switch (sev) {
        case RoomHazardSeverity::Safe: return "Safe";
        case RoomHazardSeverity::Advisory: return "Advisory";
        case RoomHazardSeverity::Warning: return "Warning";
        case RoomHazardSeverity::Severe: return "Severe";
        case RoomHazardSeverity::Critical: return "Critical";
        case RoomHazardSeverity::Unsurvivable: return "Unsurvivable";
    }
    return "Safe";
}

struct RoomHazardInput {
    domain::ids::BuildingId building_id{};
    domain::ids::FloorId floor_id{};
    domain::ids::ZoneId zone_id{};
    domain::ids::RoomId room_id{};
    std::string label{};

    FireMaterialClass material_class{FireMaterialClass::StandardCommercial};
    double floor_area_sqm{25.0};
    double ceiling_height_m{3.0};
    bool refuge_or_stair{false};

    // Measured / fused instantaneous conditions
    double temperature_k{293.15};
    double smoke_density{0.0};
    double co_ppm{0.0};
    double gas_ppm{0.0};
    double heat_flux_kw_m2{0.0};
    double water_flow_l_per_min{0.0};
    double water_depth_m{0.0};
    double pressure_delta_pa{0.0};
    double electrical_power_w{0.0};
    bool power_faulted{false};
    double ups_percent{100.0};
    bool sprinkler_active{false};
    bool egress_blocked{false};
    double fusion_fire_probability{0.0};
    double fusion_confidence{1.0};

    // Phase 3.4 predictive horizon lookahead
    double predicted_temperature_k{293.15};
    double predicted_smoke_density{0.0};
    double predicted_heat_flux_kw_m2{0.0};
    double flashover_risk{0.0};
    std::optional<double> fire_arrival_time_s{};

    // Phase 3.5 occupancy state in room/zone
    std::uint32_t occupant_count{0U};
    std::uint32_t vulnerable_occupants{0U};
    std::uint32_t stalled_or_trapped{0U};
    std::uint32_t firefighter_count{0U};
    double max_occupant_priority{0.0};

    [[nodiscard]] bool operator==(const RoomHazardInput& other) const noexcept;
};

struct RoomHazardAssessment {
    domain::ids::BuildingId building_id{};
    domain::ids::FloorId floor_id{};
    domain::ids::ZoneId zone_id{};
    domain::ids::RoomId room_id{};
    std::string label{};
    time::Timestamp assessed_at{};

    // Canonical Phase 3.6 per-room scores (all scores normalized to [0.0, 1.0], plus Visibility m)
    double heat_score{0.0};
    double smoke_score{0.0};
    double co_score{0.0};
    double visibility_m{30.0};
    double visibility_risk_score{0.0};
    double collapse_risk{0.0};
    double electrical_risk{0.0};
    double explosion_risk{0.0};
    double water_risk{0.0};
    double occupancy_risk{0.0};
    double firefighter_risk{0.0};
    double hazard_score{0.0};
    double safety_score{1.0};
    double evacuation_score{0.0};

    RoomHazardSeverity severity{RoomHazardSeverity::Safe};
    bool tenable{true};
    double confidence{1.0};
    std::string dominant_threat{};
    std::string summary{};

    [[nodiscard]] bool operator==(const RoomHazardAssessment& other) const noexcept;
};

struct BuildingHazardSnapshot final : public serialization::Serializable {
    domain::ids::BuildingId building_id{};
    time::Timestamp assessed_at{};
    std::uint64_t snapshot_sequence{0U};
    domain::ids::RoomId highest_hazard_room_id{};
    domain::ids::RoomId highest_evacuation_room_id{};
    double max_hazard_score{0.0};
    double min_safety_score{1.0};
    double max_evacuation_score{0.0};
    std::size_t unsafe_room_count{0U};
    std::size_t critical_room_count{0U};
    std::vector<RoomHazardAssessment> room_assessments{};
    std::string summary{};

    BuildingHazardSnapshot() = default;
    BuildingHazardSnapshot(const BuildingHazardSnapshot& other);
    BuildingHazardSnapshot(BuildingHazardSnapshot&& other) noexcept = default;
    BuildingHazardSnapshot& operator=(const BuildingHazardSnapshot& other);
    BuildingHazardSnapshot& operator=(BuildingHazardSnapshot&& other) noexcept = default;
    ~BuildingHazardSnapshot() override = default;

    [[nodiscard]] serialization::ContractVersion schema_version() const noexcept override {
        return kHazardEngineContractVersion;
    }

    [[nodiscard]] const RoomHazardAssessment* find_room(
        domain::ids::RoomId room_id) const noexcept;
    [[nodiscard]] bool operator==(const BuildingHazardSnapshot& other) const noexcept;
};

struct HazardEngineConfig {
    double ambient_temperature_k{293.15};
    double tenability_max_temp_k{338.15};   // 65 C tenability limit
    double tenability_max_smoke{0.50};      // 1/m (visibility ~ 6m)
    double tenability_max_co_ppm{120.0};
    double min_tenable_visibility_m{5.0};
    double severe_hazard_threshold{0.55};
    double critical_hazard_threshold{0.78};
    double explosive_gas_lel_ppm{2500.0};
    double electrical_high_power_w{25000.0};
    std::size_t max_rooms{16384U};
};

struct HazardEngineMetrics {
    std::uint64_t rooms_assessed{0U};
    std::uint64_t snapshots_computed{0U};
    std::uint64_t critical_rooms_flagged{0U};
    std::uint64_t sinks_notified{0U};
    std::uint64_t min_latency_ns{0U};
    std::uint64_t max_latency_ns{0U};
    std::uint64_t total_latency_ns{0U};

    [[nodiscard]] double average_latency_ns() const noexcept {
        if (snapshots_computed == 0U) {
            return 0.0;
        }
        return static_cast<double>(total_latency_ns) /
               static_cast<double>(snapshots_computed);
    }
};

class IHazardEngineSink {
public:
    virtual ~IHazardEngineSink() = default;
    [[nodiscard]] virtual std::string sink_name() const = 0;
    [[nodiscard]] virtual core::Status on_hazard_updated(
        const BuildingHazardSnapshot& snapshot) = 0;
};

class HazardBinaryCodec final {
public:
    [[nodiscard]] static std::vector<std::uint8_t> serialize_snapshot(
        const BuildingHazardSnapshot& snapshot);
    [[nodiscard]] static core::Result<BuildingHazardSnapshot> deserialize_snapshot(
        const std::vector<std::uint8_t>& bytes);
    [[nodiscard]] static std::string to_json(const BuildingHazardSnapshot& snapshot);
};

} // namespace firevision::sensors

#endif // FIREVISION_SENSORS_HAZARD_ENGINE_TYPES_HPP
