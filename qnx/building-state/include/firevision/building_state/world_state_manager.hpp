#ifndef FIREVISION_BUILDING_STATE_WORLD_STATE_MANAGER_HPP
#define FIREVISION_BUILDING_STATE_WORLD_STATE_MANAGER_HPP

#include <cstddef>
#include <cstdint>
#include <deque>
#include <mutex>
#include <optional>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "firevision/building_state/delta_engine.hpp"
#include "firevision/building_state/dynamic_building_state.hpp"
#include "firevision/building_state/environment_model.hpp"
#include "firevision/building_state/sensor_layer.hpp"
#include "firevision/building_state/static_building_digital_model.hpp"
#include "firevision/core/status.hpp"
#include "firevision/diagnostics/diagnostics.hpp"
#include "firevision/domain/building_state.hpp"
#include "firevision/events/events.hpp"
#include "firevision/state_machine/state_machine.hpp"
#include "firevision/time/time.hpp"
#include "firevision/time/time_sync.hpp"

namespace firevision::building_state {

inline constexpr std::size_t kMaxWorldDedupEntries = 8192U;
inline constexpr std::size_t kMaxUpdateTimeHistory = 1024U;
inline constexpr std::size_t kMaxDeltaHistoryEntries = 512U;

struct UpdateEnvelope {
    std::string source_id{};
    std::uint64_t event_sequence{0U};
    std::optional<time::TimeSyncMetadata> time_sync{};

    UpdateEnvelope() = default;
    UpdateEnvelope(std::string src, std::uint64_t seq)
        : source_id(std::move(src)), event_sequence(seq) {}
    UpdateEnvelope(std::string src, std::uint64_t seq, time::TimeSyncMetadata sync)
        : source_id(std::move(src)), event_sequence(seq), time_sync(std::move(sync)) {}
};

/**
 * @brief Immutable, versioned composite BSM snapshot (Phase 2.5).
 */
struct WorldStateSnapshot {
    domain::ids::BuildingId building_id{};
    std::uint64_t bsm_version{0U};
    std::uint64_t map_revision{0U};
    time::Timestamp captured_at{};
    StaticBuildingModel static_model{};
    DynamicBuildingStateSnapshot dynamic_state{};
    EnvironmentSnapshot environment{};
    std::vector<SensorRegistrationRecord> sensors{};
    bool degraded{false};
    std::string degraded_reason{};
    std::uint64_t integrity_hash{0U};
    time::TimeSyncMetadata last_update_time{};
    std::vector<time::TimeSyncMetadata> update_time_history{};

    WorldStateSnapshot() = default;
    WorldStateSnapshot(const WorldStateSnapshot& other);
    WorldStateSnapshot(WorldStateSnapshot&& other) noexcept = default;
    WorldStateSnapshot& operator=(const WorldStateSnapshot& other);
    WorldStateSnapshot& operator=(WorldStateSnapshot&& other) noexcept = default;
    ~WorldStateSnapshot() = default;

    [[nodiscard]] domain::BuildingState to_domain_building_state(
        const StaticBuildingDigitalModel& static_dm) const;
};

/**
 * @brief Authoritative, thread-safe coordinator for BSM updates and consistent snapshots (Phase 2.5).
 * @note Owns BSM materialized state only; never owns MOC mission lifecycle or dispatch authority.
 */
class WorldStateManager final : public diagnostics::DiagnosticProvider {
public:
    WorldStateManager(StaticBuildingDigitalModel static_model,
                      time::Duration freshness_limit,
                      const time::TimeProvider& time_provider,
                      events::EventDispatcher* dispatcher = nullptr);

    // Atomic, deduplicated update operations (return failure and preserve state on invalid input).
    [[nodiscard]] core::Status apply_door_update(const UpdateEnvelope& env,
                                                 const DoorDynamicState& update);
    [[nodiscard]] core::Status apply_elevator_update(const UpdateEnvelope& env,
                                                     const ElevatorDynamicState& update);
    [[nodiscard]] core::Status apply_stair_update(const UpdateEnvelope& env,
                                                  const StairDynamicState& update);
    [[nodiscard]] core::Status apply_exit_update(const UpdateEnvelope& env,
                                                 const ExitDynamicState& update);
    [[nodiscard]] core::Status apply_occupant_update(const UpdateEnvelope& env,
                                                     const OccupantDynamicState& update);
    [[nodiscard]] core::Status apply_firefighter_update(const UpdateEnvelope& env,
                                                        const FirefighterDynamicState& update);
    [[nodiscard]] core::Status apply_commander_update(const UpdateEnvelope& env,
                                                      const CommanderDynamicState& update);

    [[nodiscard]] core::Status register_sensor(const UpdateEnvelope& env,
                                                 const SensorRegistrationRecord& record);
    [[nodiscard]] core::Status update_sensor_health(const UpdateEnvelope& env,
                                                    domain::ids::SensorId sensor_id,
                                                    SensorHealthStatus new_health);
    [[nodiscard]] core::Result<RawSensorMeasurement> ingest_sensor_measurement(
        const UpdateEnvelope& env,
        RawSensorMeasurement measurement);

    [[nodiscard]] core::Status update_zone_condition(const UpdateEnvelope& env,
                                                     EnvironmentalZoneCondition condition);
    [[nodiscard]] core::Status update_hazard_region(const UpdateEnvelope& env,
                                                    HazardRegion region);

    void set_degraded(bool degraded, std::string reason);
    [[nodiscard]] core::Status restore_from_snapshot(const WorldStateSnapshot& snapshot);

    // Full Snapshot + Incremental Delta Snapshot APIs (Phase 2.9.5)
    [[nodiscard]] WorldStateSnapshot snapshot() const;
    [[nodiscard]] WorldStateSnapshot snapshot_at(const time::Timestamp& now) const;
    [[nodiscard]] BuildingStateDelta capture_delta_since(
        const WorldStateSnapshot& baseline,
        DeltaStatistics* out_stats = nullptr) const;
    [[nodiscard]] core::Result<BuildingStateDelta> delta_snapshot(
        std::uint64_t since_bsm_version,
        DeltaStatistics* out_stats = nullptr) const;
    [[nodiscard]] core::Status apply_delta(
        const BuildingStateDelta& delta,
        ConflictResolutionPolicy policy = ConflictResolutionPolicy::FailOnConflict,
        DeltaMergeResult* out_details = nullptr);
    [[nodiscard]] core::Status rollback_delta(
        const BuildingStateDelta& delta,
        DeltaMergeResult* out_details = nullptr);
    [[nodiscard]] DeltaStatistics delta_statistics() const noexcept;

    [[nodiscard]] std::uint64_t bsm_version() const noexcept;
    [[nodiscard]] state_machine::StateId lifecycle_state() const noexcept;
    [[nodiscard]] const StaticBuildingDigitalModel& static_digital_model() const noexcept;
    [[nodiscard]] time::TimeSyncMetadata last_update_time() const;

    // diagnostics::DiagnosticProvider
    [[nodiscard]] diagnostics::ServiceStatus current_status() const noexcept override;
    [[nodiscard]] diagnostics::VersionInfo version_info() const override;
    [[nodiscard]] diagnostics::HealthSnapshot health_snapshot() const override;
    [[nodiscard]] diagnostics::RuntimeMetrics runtime_metrics() const override;
    [[nodiscard]] diagnostics::DiagnosticRecord diagnostic_record() const override;

private:
    using DedupKey = std::pair<std::string, std::uint64_t>;

    WorldStateSnapshot snapshot_locked(const time::Timestamp& now) const;
    core::Status check_and_record_dedup_locked(const UpdateEnvelope& env);
    core::Result<time::TimeSyncMetadata> resolve_time_sync_locked(
        const UpdateEnvelope& env,
        const time::Timestamp& origin_ts,
        double confidence) const;
    void record_time_sync_locked(const time::TimeSyncMetadata& sync);
    void record_step_delta_locked(BuildingStateDelta step_delta);
    void commit_version_locked(const std::string& event_name, std::uint64_t entity_id);

    template <typename Fn>
    core::Status apply_timed_update_locked(const UpdateEnvelope& env,
                                           const time::Timestamp& origin_ts,
                                           double confidence,
                                           const std::string& event_name,
                                           std::uint64_t entity_id,
                                           Fn&& fn);

    StaticBuildingDigitalModel static_model_;
    const time::TimeProvider& time_provider_;
    events::EventDispatcher* dispatcher_{nullptr};

    mutable std::mutex mutex_;
    DynamicBuildingStateTracker dynamic_tracker_;
    SensorRegistry sensor_registry_;
    EnvironmentModelTracker env_tracker_;

    std::uint64_t bsm_version_{0U};
    std::uint64_t updates_processed_{0U};
    std::uint64_t updates_rejected_{0U};
    time::Timestamp started_at_{};
    bool degraded_{false};
    std::string degraded_reason_{};
    state_machine::StateId sm_state_{1U}; // 1 = Active, 2 = Degraded

    std::set<DedupKey> dedup_set_;
    std::deque<DedupKey> dedup_queue_;
    time::TimeSyncMetadata last_update_time_{};
    std::deque<time::TimeSyncMetadata> update_time_history_{};
    std::deque<BuildingStateDelta> delta_history_{};
    DeltaStatistics delta_stats_{};
};

} // namespace firevision::building_state

#endif // FIREVISION_BUILDING_STATE_WORLD_STATE_MANAGER_HPP
