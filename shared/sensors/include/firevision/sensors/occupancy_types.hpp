#ifndef FIREVISION_SENSORS_OCCUPANCY_TYPES_HPP
#define FIREVISION_SENSORS_OCCUPANCY_TYPES_HPP

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "firevision/core/status.hpp"
#include "firevision/domain/ids/ids.hpp"
#include "firevision/geometry/geometry.hpp"
#include "firevision/serialization/serialization.hpp"
#include "firevision/time/time.hpp"

namespace firevision::sensors {

inline constexpr std::uint32_t kOccupancyIntelligenceMagic = 0x46564F49U; // "FVOI"
inline constexpr serialization::ContractVersion kOccupancyIntelligenceVersion{1U, 0U, 0U};

enum class TrackedPersonRole : std::uint8_t {
    People = 0U,
    Firefighter = 1U,
    Visitor = 2U,
    Disabled = 3U,
    Child = 4U,
    Patient = 5U,
    Security = 6U,
    Maintenance = 7U
};

inline constexpr std::size_t kTrackedPersonRoleCount = 8U;

[[nodiscard]] constexpr const char* to_string(TrackedPersonRole role) noexcept {
    switch (role) {
        case TrackedPersonRole::People: return "People";
        case TrackedPersonRole::Firefighter: return "Firefighter";
        case TrackedPersonRole::Visitor: return "Visitor";
        case TrackedPersonRole::Disabled: return "Disabled";
        case TrackedPersonRole::Child: return "Child";
        case TrackedPersonRole::Patient: return "Patient";
        case TrackedPersonRole::Security: return "Security";
        case TrackedPersonRole::Maintenance: return "Maintenance";
    }
    return "People";
}

[[nodiscard]] constexpr bool is_vulnerable_role(TrackedPersonRole role) noexcept {
    return role == TrackedPersonRole::Disabled || role == TrackedPersonRole::Child ||
           role == TrackedPersonRole::Patient;
}

[[nodiscard]] constexpr double baseline_evacuation_speed_m_per_s(
    TrackedPersonRole role) noexcept {
    switch (role) {
        case TrackedPersonRole::People: return 1.35;
        case TrackedPersonRole::Firefighter: return 1.65;
        case TrackedPersonRole::Visitor: return 1.25;
        case TrackedPersonRole::Disabled: return 0.55;
        case TrackedPersonRole::Child: return 0.90;
        case TrackedPersonRole::Patient: return 0.45;
        case TrackedPersonRole::Security: return 1.50;
        case TrackedPersonRole::Maintenance: return 1.40;
    }
    return 1.35;
}

enum class MovementState : std::uint8_t {
    Unknown = 0U,
    Stationary = 1U,
    Moving = 2U,
    Evacuating = 3U,
    Ascending = 4U,
    Descending = 5U,
    Stalled = 6U,
    Trapped = 7U,
    ExitedBuilding = 8U
};

[[nodiscard]] constexpr const char* to_string(MovementState state) noexcept {
    switch (state) {
        case MovementState::Unknown: return "Unknown";
        case MovementState::Stationary: return "Stationary";
        case MovementState::Moving: return "Moving";
        case MovementState::Evacuating: return "Evacuating";
        case MovementState::Ascending: return "Ascending";
        case MovementState::Descending: return "Descending";
        case MovementState::Stalled: return "Stalled";
        case MovementState::Trapped: return "Trapped";
        case MovementState::ExitedBuilding: return "ExitedBuilding";
    }
    return "Unknown";
}

struct Velocity3D {
    double vx_m_per_s{0.0};
    double vy_m_per_s{0.0};
    double vz_m_per_s{0.0};

    [[nodiscard]] double speed_m_per_s() const noexcept;
    [[nodiscard]] double horizontal_speed_m_per_s() const noexcept;
    [[nodiscard]] double heading_deg() const noexcept;

    [[nodiscard]] bool operator==(const Velocity3D& other) const noexcept {
        return vx_m_per_s == other.vx_m_per_s && vy_m_per_s == other.vy_m_per_s &&
               vz_m_per_s == other.vz_m_per_s;
    }
};

struct TrackedTrajectorySample {
    time::Timestamp timestamp{};
    geometry::Point3D position{};
    Velocity3D velocity{};
    double speed_m_per_s{0.0};
    domain::ids::FloorId floor_id{};
    domain::ids::ZoneId zone_id{};
    domain::ids::RoomId room_id{};
    double confidence{0.0};
    domain::ids::SensorId source_sensor_id{};
    MovementState movement_state{MovementState::Unknown};

    [[nodiscard]] bool operator==(const TrackedTrajectorySample& other) const noexcept;
};

struct PredictedTrajectoryPoint {
    double horizon_s{10.0};
    geometry::Point3D predicted_position{};
    domain::ids::FloorId estimated_floor_id{};
    double confidence{0.0};
    double uncertainty_radius_m{0.5};

    [[nodiscard]] bool operator==(const PredictedTrajectoryPoint& other) const noexcept;
};

struct ExitTarget {
    domain::ids::ExitId exit_id{};
    domain::ids::FloorId floor_id{};
    geometry::Point3D position{};
    std::string label{};
    bool passable{true};

    [[nodiscard]] bool operator==(const ExitTarget& other) const noexcept;
};

struct OccupancyObservationInput {
    std::uint64_t track_id{0U}; // 0 => automatic nearest-neighbor track association
    TrackedPersonRole role{TrackedPersonRole::People};
    std::uint32_t group_count{1U};
    std::string label{};
    domain::ids::BuildingId building_id{};
    domain::ids::FloorId floor_id{};
    domain::ids::ZoneId zone_id{};
    domain::ids::RoomId room_id{};
    geometry::Point3D position{};
    std::optional<Velocity3D> measured_velocity{};
    domain::ids::RoomId destination_room_id{};
    domain::ids::ExitId destination_exit_id{};
    std::optional<geometry::Point3D> destination_position{};
    std::string destination_label{};
    double confidence{0.90};
    domain::ids::SensorId source_sensor_id{};
    time::Timestamp observed_at{};
    bool trapped_flag{false};
    bool simulated{false};
};

struct TrackedEntityRecord {
    std::uint64_t track_id{0U};
    TrackedPersonRole role{TrackedPersonRole::People};
    std::uint32_t group_count{1U};
    std::string callsign_or_label{};
    domain::ids::BuildingId building_id{};
    domain::ids::FloorId floor_id{};
    domain::ids::ZoneId zone_id{};
    domain::ids::RoomId room_id{};

    geometry::Point3D current_position{};
    Velocity3D velocity{};
    double speed_m_per_s{0.0};
    double heading_deg{0.0};
    double distance_traveled_m{0.0};
    MovementState movement_state{MovementState::Unknown};

    double confidence{0.0};
    time::Timestamp first_seen_at{};
    time::Timestamp last_seen_at{};
    domain::ids::SensorId last_source_sensor_id{};
    bool stale{false};
    bool evacuated{false};
    bool requires_assistance{false};
    bool simulated{false};

    domain::ids::RoomId destination_room_id{};
    domain::ids::ExitId destination_exit_id{};
    std::optional<geometry::Point3D> destination_position{};
    std::string destination_label{};
    std::optional<double> estimated_eta_s{};
    double evacuation_priority_score{0.0};

    std::vector<TrackedTrajectorySample> history{};
    std::vector<PredictedTrajectoryPoint> predicted_positions{};

    TrackedEntityRecord() = default;
    TrackedEntityRecord(const TrackedEntityRecord& other);
    TrackedEntityRecord(TrackedEntityRecord&& other) noexcept = default;
    TrackedEntityRecord& operator=(const TrackedEntityRecord& other);
    TrackedEntityRecord& operator=(TrackedEntityRecord&& other) noexcept = default;
    ~TrackedEntityRecord() = default;

    [[nodiscard]] bool operator==(const TrackedEntityRecord& other) const noexcept;
};

struct ZoneOccupancySnapshot {
    domain::ids::BuildingId building_id{};
    domain::ids::FloorId floor_id{};
    domain::ids::ZoneId zone_id{};
    domain::ids::RoomId room_id{};
    std::uint32_t total_people{0U};
    std::uint32_t firefighters{0U};
    std::uint32_t visitors{0U};
    std::uint32_t disabled{0U};
    std::uint32_t children{0U};
    std::uint32_t patients{0U};
    std::uint32_t security{0U};
    std::uint32_t maintenance{0U};
    std::uint32_t moving_count{0U};
    std::uint32_t stalled_or_trapped{0U};
    double max_evacuation_priority{0.0};
    double average_confidence{0.0};

    [[nodiscard]] bool operator==(const ZoneOccupancySnapshot& other) const noexcept;
};

struct OccupancyIntelligenceSnapshot final : public serialization::Serializable {
    time::Timestamp captured_at{};
    std::uint64_t snapshot_sequence{0U};
    std::uint32_t total_active_occupants{0U};
    std::uint32_t total_firefighters{0U};
    std::uint32_t vulnerable_count{0U};
    std::uint32_t stalled_or_trapped_count{0U};
    std::vector<TrackedEntityRecord> tracks{};
    std::vector<ZoneOccupancySnapshot> zone_summaries{};
    std::string summary{};

    OccupancyIntelligenceSnapshot() = default;
    OccupancyIntelligenceSnapshot(const OccupancyIntelligenceSnapshot& other);
    OccupancyIntelligenceSnapshot(OccupancyIntelligenceSnapshot&& other) noexcept = default;
    OccupancyIntelligenceSnapshot& operator=(const OccupancyIntelligenceSnapshot& other);
    OccupancyIntelligenceSnapshot& operator=(OccupancyIntelligenceSnapshot&& other) noexcept = default;
    ~OccupancyIntelligenceSnapshot() override = default;

    [[nodiscard]] serialization::ContractVersion schema_version() const noexcept override {
        return kOccupancyIntelligenceVersion;
    }

    [[nodiscard]] const TrackedEntityRecord* find_track(std::uint64_t track_id) const noexcept;
    [[nodiscard]] std::uint32_t count_by_role(TrackedPersonRole role) const noexcept;

    [[nodiscard]] bool operator==(const OccupancyIntelligenceSnapshot& other) const noexcept;
};

struct OccupancyEngineConfig {
    std::chrono::milliseconds stale_horizon{std::chrono::milliseconds(15000)};
    std::chrono::milliseconds confidence_half_life{std::chrono::milliseconds(8000)};
    double association_radius_m{2.5};
    double alpha_position_gain{0.75};
    double beta_velocity_gain{0.45};
    double max_human_speed_m_per_s{6.5};
    double stationary_speed_threshold_m_per_s{0.15};
    std::chrono::milliseconds stall_timeout{std::chrono::milliseconds(8000)};
    std::vector<double> prediction_horizons_s{10.0, 30.0, 60.0};
    std::size_t max_history_per_track{64U};
    std::size_t max_tracks{65536U};
};

struct OccupancyEngineMetrics {
    std::uint64_t observations_ingested{0U};
    std::uint64_t tracks_associated{0U};
    std::uint64_t tracks_created{0U};
    std::uint64_t tracks_pruned{0U};
    std::uint64_t stalled_detected{0U};
    std::uint64_t sinks_notified{0U};
    std::size_t active_track_count{0U};
    std::uint64_t min_update_latency_ns{0U};
    std::uint64_t max_update_latency_ns{0U};
    std::uint64_t total_update_latency_ns{0U};

    [[nodiscard]] double average_update_latency_ns() const noexcept {
        if (observations_ingested == 0U) {
            return 0.0;
        }
        return static_cast<double>(total_update_latency_ns) /
               static_cast<double>(observations_ingested);
    }
};

class IOccupancyIntelligenceSink {
public:
    virtual ~IOccupancyIntelligenceSink() = default;
    [[nodiscard]] virtual std::string sink_name() const = 0;
    [[nodiscard]] virtual core::Status on_occupancy_updated(
        const OccupancyIntelligenceSnapshot& snapshot) = 0;
};

class OccupancyBinaryCodec final {
public:
    [[nodiscard]] static std::vector<std::uint8_t> serialize_snapshot(
        const OccupancyIntelligenceSnapshot& snapshot);
    [[nodiscard]] static core::Result<OccupancyIntelligenceSnapshot> deserialize_snapshot(
        const std::vector<std::uint8_t>& bytes);
    [[nodiscard]] static std::string to_json(const OccupancyIntelligenceSnapshot& snapshot);
};

} // namespace firevision::sensors

#endif // FIREVISION_SENSORS_OCCUPANCY_TYPES_HPP
