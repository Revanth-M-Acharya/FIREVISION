#ifndef FIREVISION_SENSORS_OCCUPANCY_INTELLIGENCE_ENGINE_HPP
#define FIREVISION_SENSORS_OCCUPANCY_INTELLIGENCE_ENGINE_HPP

#include <atomic>
#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <vector>

#include "firevision/core/status.hpp"
#include "firevision/sensors/occupancy_types.hpp"
#include "firevision/sensors/sensor_event_types.hpp"
#include "firevision/time/time.hpp"

namespace firevision::sensors {

class OccupancyIntelligenceEngine;

class ScopedOccupancySink final {
public:
    ScopedOccupancySink() noexcept = default;
    ScopedOccupancySink(OccupancyIntelligenceEngine* engine, std::uint64_t sink_id) noexcept;
    ~ScopedOccupancySink();

    ScopedOccupancySink(const ScopedOccupancySink&) = delete;
    ScopedOccupancySink& operator=(const ScopedOccupancySink&) = delete;
    ScopedOccupancySink(ScopedOccupancySink&& other) noexcept;
    ScopedOccupancySink& operator=(ScopedOccupancySink&& other) noexcept;

    [[nodiscard]] std::uint64_t id() const noexcept { return id_; }
    [[nodiscard]] bool is_active() const noexcept;
    void unregister() noexcept;

private:
    OccupancyIntelligenceEngine* engine_{nullptr};
    std::uint64_t id_{0U};
};

// Real-time multi-role occupant & firefighter tracking, kinematics & trajectory engine.
class OccupancyIntelligenceEngine final : public ISensorBusSubscriber {
public:
    explicit OccupancyIntelligenceEngine(
        OccupancyEngineConfig config = OccupancyEngineConfig{},
        std::string instance_id = "occupancy-intelligence-engine",
        const time::TimeProvider* time_provider = nullptr);
    ~OccupancyIntelligenceEngine() override;

    OccupancyIntelligenceEngine(const OccupancyIntelligenceEngine&) = delete;
    OccupancyIntelligenceEngine& operator=(const OccupancyIntelligenceEngine&) = delete;
    OccupancyIntelligenceEngine(OccupancyIntelligenceEngine&&) = delete;
    OccupancyIntelligenceEngine& operator=(OccupancyIntelligenceEngine&&) = delete;

    // ISensorBusSubscriber entrypoint
    [[nodiscard]] std::string subscriber_name() const override { return instance_id_; }
    [[nodiscard]] DeliveryAck on_sensor_event(const SensorEvent& event) override;

    // Candidate egress management for automatic destination & ETA inference
    void add_candidate_exit(ExitTarget exit_target);
    void clear_candidate_exits();

    // Tracking & lifecycle operations
    [[nodiscard]] core::Result<TrackedEntityRecord> ingest_observation(
        const OccupancyObservationInput& obs);
    bool mark_exited(std::uint64_t track_id, const time::Timestamp& now);
    bool remove_track(std::uint64_t track_id);
    std::size_t prune_stale(const time::Timestamp& now);

    // Snapshot & Queries
    [[nodiscard]] OccupancyIntelligenceSnapshot snapshot(const time::Timestamp& now) const;
    [[nodiscard]] std::optional<TrackedEntityRecord> find_track(std::uint64_t track_id) const;
    [[nodiscard]] std::vector<TrackedEntityRecord> query_by_role(TrackedPersonRole role) const;
    [[nodiscard]] std::vector<TrackedEntityRecord> query_by_zone(
        domain::ids::FloorId floor_id,
        domain::ids::ZoneId zone_id) const;

    // Sink registration
    [[nodiscard]] std::uint64_t register_sink(IOccupancyIntelligenceSink* sink);
    [[nodiscard]] ScopedOccupancySink register_sink_scoped(IOccupancyIntelligenceSink* sink);
    [[nodiscard]] ScopedOccupancySink register_sink_fn(
        std::string name,
        std::function<core::Status(const OccupancyIntelligenceSnapshot&)> callback);
    void unregister_sink(std::uint64_t sink_id) noexcept;

    void set_config(OccupancyEngineConfig config);
    [[nodiscard]] OccupancyEngineConfig config() const;
    [[nodiscard]] OccupancyEngineMetrics metrics() const noexcept;

private:
    struct SinkEntry {
        std::uint64_t id{0U};
        IOccupancyIntelligenceSink* external_sink{nullptr};
        std::shared_ptr<IOccupancyIntelligenceSink> owned_sink{};
        bool active{true};
    };

    struct InternalTrackState {
        TrackedEntityRecord record{};
        time::Timestamp last_significant_motion_at{};
    };

    [[nodiscard]] time::Timestamp current_timestamp() const noexcept;
    [[nodiscard]] std::optional<ExitTarget> find_nearest_exit_locked(
        domain::ids::FloorId floor_id,
        const geometry::Point3D& pos) const noexcept;
    void refresh_predictions_and_priority_locked(TrackedEntityRecord& rec) const;
    [[nodiscard]] OccupancyIntelligenceSnapshot build_snapshot_locked(
        const time::Timestamp& now) const;
    void notify_sinks(const OccupancyIntelligenceSnapshot& snapshot);
    void record_latency(std::uint64_t ns) noexcept;

    OccupancyEngineConfig config_;
    std::string instance_id_;
    time::DefaultTimeProvider default_time_{};
    const time::TimeProvider* time_provider_;

    mutable std::mutex mutex_{};
    std::map<std::uint64_t, InternalTrackState> tracks_{};
    std::vector<ExitTarget> exits_{};
    std::uint64_t next_track_id_{10001U};
    mutable std::atomic<std::uint64_t> next_snapshot_seq_{1U};

    mutable std::mutex sink_mutex_{};
    std::vector<SinkEntry> sinks_{};
    std::atomic<std::uint64_t> next_sink_id_{1U};

    std::atomic<std::uint64_t> observations_ingested_{0U};
    std::atomic<std::uint64_t> tracks_associated_{0U};
    std::atomic<std::uint64_t> tracks_created_{0U};
    std::atomic<std::uint64_t> tracks_pruned_{0U};
    std::atomic<std::uint64_t> stalled_detected_{0U};
    std::atomic<std::uint64_t> sinks_notified_{0U};

    mutable std::mutex latency_mutex_{};
    std::uint64_t min_latency_ns_{0U};
    std::uint64_t max_latency_ns_{0U};
    std::uint64_t total_latency_ns_{0U};
};

} // namespace firevision::sensors

#endif // FIREVISION_SENSORS_OCCUPANCY_INTELLIGENCE_ENGINE_HPP
