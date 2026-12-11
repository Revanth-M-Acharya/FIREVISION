#ifndef FIREVISION_SENSORS_HAZARD_ENGINE_HPP
#define FIREVISION_SENSORS_HAZARD_ENGINE_HPP

#include <atomic>
#include <cstdint>
#include <functional>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <vector>

#include "firevision/core/status.hpp"
#include "firevision/sensors/hazard_engine_types.hpp"
#include "firevision/time/time.hpp"

namespace firevision::sensors {

class HazardEngine;

class ScopedHazardSink final {
public:
    ScopedHazardSink() noexcept = default;
    ScopedHazardSink(HazardEngine* engine, std::uint64_t sink_id) noexcept;
    ~ScopedHazardSink();

    ScopedHazardSink(const ScopedHazardSink&) = delete;
    ScopedHazardSink& operator=(const ScopedHazardSink&) = delete;
    ScopedHazardSink(ScopedHazardSink&& other) noexcept;
    ScopedHazardSink& operator=(ScopedHazardSink&& other) noexcept;

    [[nodiscard]] std::uint64_t id() const noexcept { return id_; }
    [[nodiscard]] bool is_active() const noexcept;
    void unregister() noexcept;

private:
    HazardEngine* engine_{nullptr};
    std::uint64_t id_{0U};
};

// Computes all 13 room-level hazard, risk, safety, visibility, and evacuation scores.
class HazardEngine final {
public:
    explicit HazardEngine(HazardEngineConfig config = HazardEngineConfig{},
                          std::string instance_id = "hazard-engine",
                          const time::TimeProvider* time_provider = nullptr);
    ~HazardEngine();

    HazardEngine(const HazardEngine&) = delete;
    HazardEngine& operator=(const HazardEngine&) = delete;
    HazardEngine(HazardEngine&&) = delete;
    HazardEngine& operator=(HazardEngine&&) = delete;

    [[nodiscard]] RoomHazardAssessment assess_room(
        const RoomHazardInput& input,
        const time::Timestamp& now = time::Timestamp{}) const;

    [[nodiscard]] core::Result<BuildingHazardSnapshot> evaluate_building(
        domain::ids::BuildingId building_id,
        const std::vector<RoomHazardInput>& rooms,
        const time::Timestamp& now = time::Timestamp{});

    [[nodiscard]] std::optional<BuildingHazardSnapshot> latest_snapshot() const;
    [[nodiscard]] std::vector<RoomHazardAssessment> unsafe_rooms() const;
    [[nodiscard]] std::vector<RoomHazardAssessment> top_evacuation_priorities(
        std::size_t limit = 10U) const;

    [[nodiscard]] std::uint64_t register_sink(IHazardEngineSink* sink);
    [[nodiscard]] ScopedHazardSink register_sink_scoped(IHazardEngineSink* sink);
    [[nodiscard]] ScopedHazardSink register_sink_fn(
        std::string name,
        std::function<core::Status(const BuildingHazardSnapshot&)> callback);
    void unregister_sink(std::uint64_t sink_id) noexcept;

    void set_config(HazardEngineConfig config);
    [[nodiscard]] HazardEngineConfig config() const;
    [[nodiscard]] HazardEngineMetrics metrics() const noexcept;

private:
    struct SinkEntry {
        std::uint64_t id{0U};
        IHazardEngineSink* external_sink{nullptr};
        std::shared_ptr<IHazardEngineSink> owned_sink{};
        bool active{true};
    };

    [[nodiscard]] time::Timestamp current_timestamp() const noexcept;
    [[nodiscard]] RoomHazardAssessment compute_room_locked(
        const RoomHazardInput& in,
        const HazardEngineConfig& cfg,
        const time::Timestamp& now) const noexcept;
    void notify_sinks(const BuildingHazardSnapshot& snapshot);
    void record_latency(std::uint64_t ns, std::size_t rooms, std::size_t crit) const noexcept;

    HazardEngineConfig config_;
    std::string instance_id_;
    time::DefaultTimeProvider default_time_{};
    const time::TimeProvider* time_provider_;

    mutable std::mutex mutex_{};
    std::optional<BuildingHazardSnapshot> latest_snapshot_{};

    mutable std::mutex sink_mutex_{};
    std::vector<SinkEntry> sinks_{};

    std::atomic<std::uint64_t> next_sink_id_{1U};
    std::atomic<std::uint64_t> next_seq_{1U};
    mutable std::atomic<std::uint64_t> rooms_assessed_{0U};
    mutable std::atomic<std::uint64_t> snapshots_computed_{0U};
    mutable std::atomic<std::uint64_t> critical_rooms_flagged_{0U};
    std::atomic<std::uint64_t> sinks_notified_{0U};

    mutable std::mutex latency_mutex_{};
    mutable std::uint64_t min_latency_ns_{0U};
    mutable std::uint64_t max_latency_ns_{0U};
    mutable std::uint64_t total_latency_ns_{0U};
};

} // namespace firevision::sensors

#endif // FIREVISION_SENSORS_HAZARD_ENGINE_HPP
