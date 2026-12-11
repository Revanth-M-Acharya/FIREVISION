#ifndef FIREVISION_SENSORS_FIREFIGHTER_TWIN_ENGINE_HPP
#define FIREVISION_SENSORS_FIREFIGHTER_TWIN_ENGINE_HPP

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
#include "firevision/sensors/firefighter_twin_types.hpp"
#include "firevision/sensors/hazard_engine_types.hpp"
#include "firevision/sensors/occupancy_types.hpp"
#include "firevision/time/time.hpp"

namespace firevision::sensors {

class FirefighterDigitalTwinEngine;

class ScopedFirefighterTwinSink final {
public:
    ScopedFirefighterTwinSink() noexcept = default;
    ScopedFirefighterTwinSink(FirefighterDigitalTwinEngine* engine, std::uint64_t sink_id) noexcept;
    ~ScopedFirefighterTwinSink();

    ScopedFirefighterTwinSink(const ScopedFirefighterTwinSink&) = delete;
    ScopedFirefighterTwinSink& operator=(const ScopedFirefighterTwinSink&) = delete;
    ScopedFirefighterTwinSink(ScopedFirefighterTwinSink&& other) noexcept;
    ScopedFirefighterTwinSink& operator=(ScopedFirefighterTwinSink&& other) noexcept;

    [[nodiscard]] std::uint64_t id() const noexcept { return id_; }
    [[nodiscard]] bool is_active() const noexcept;
    void unregister() noexcept;

private:
    FirefighterDigitalTwinEngine* engine_{nullptr};
    std::uint64_t id_{0U};
};

// Live per-firefighter digital twin managing vitals, SCBA air, PPE/thermal, comms, missions & RIT.
class FirefighterDigitalTwinEngine final : public IHazardEngineSink,
                                             public IOccupancyIntelligenceSink {
public:
    explicit FirefighterDigitalTwinEngine(
        FirefighterTwinConfig config = FirefighterTwinConfig{},
        std::string instance_id = "firefighter-digital-twin",
        const time::TimeProvider* time_provider = nullptr);
    ~FirefighterDigitalTwinEngine() override;

    FirefighterDigitalTwinEngine(const FirefighterDigitalTwinEngine&) = delete;
    FirefighterDigitalTwinEngine& operator=(const FirefighterDigitalTwinEngine&) = delete;
    FirefighterDigitalTwinEngine(FirefighterDigitalTwinEngine&&) = delete;
    FirefighterDigitalTwinEngine& operator=(FirefighterDigitalTwinEngine&&) = delete;

    // Upstream environment / occupancy listeners
    [[nodiscard]] std::string sink_name() const override { return instance_id_; }
    [[nodiscard]] core::Status on_hazard_updated(const BuildingHazardSnapshot& snapshot) override;
    [[nodiscard]] core::Status on_occupancy_updated(
        const OccupancyIntelligenceSnapshot& snapshot) override;

    // Egress point registration for live exit ETA
    void add_candidate_exit(ExitTarget exit_target);

    // Live firefighter telemetry & mission control
    [[nodiscard]] core::Result<FirefighterDigitalTwinState> ingest_telemetry(
        const FirefighterTelemetryInput& input);

    [[nodiscard]] core::Status assign_mission(domain::ids::FirefighterId id,
                                              FirefighterMissionAssignment mission,
                                              const time::Timestamp& now);
    [[nodiscard]] core::Status update_mission_status(domain::ids::FirefighterId id,
                                                     FirefighterMissionStatus status,
                                                     const time::Timestamp& now);
    [[nodiscard]] core::Status trigger_mayday(domain::ids::FirefighterId id,
                                              const std::string& reason,
                                              const time::Timestamp& now);
    [[nodiscard]] core::Status clear_mayday(domain::ids::FirefighterId id,
                                            const time::Timestamp& now);

    [[nodiscard]] SquadDigitalTwinSnapshot evaluate_watchdog(const time::Timestamp& now);
    [[nodiscard]] SquadDigitalTwinSnapshot snapshot(const time::Timestamp& now) const;
    [[nodiscard]] std::optional<FirefighterDigitalTwinState> find_firefighter(
        domain::ids::FirefighterId id) const;

    [[nodiscard]] std::uint64_t register_sink(IFirefighterTwinSink* sink);
    [[nodiscard]] ScopedFirefighterTwinSink register_sink_scoped(IFirefighterTwinSink* sink);
    [[nodiscard]] ScopedFirefighterTwinSink register_sink_fn(
        std::string name,
        std::function<core::Status(const SquadDigitalTwinSnapshot&)> callback);
    void unregister_sink(std::uint64_t sink_id) noexcept;

    void set_config(FirefighterTwinConfig config);
    [[nodiscard]] FirefighterTwinConfig config() const;
    [[nodiscard]] FirefighterTwinMetrics metrics() const noexcept;

private:
    struct SinkEntry {
        std::uint64_t id{0U};
        IFirefighterTwinSink* external_sink{nullptr};
        std::shared_ptr<IFirefighterTwinSink> owned_sink{};
        bool active{true};
    };

    struct RoomEnvState {
        double temperature_k{293.15};
        double heat_flux_kw_m2{0.0};
    };

    [[nodiscard]] time::Timestamp current_timestamp() const noexcept;
    void evaluate_safety_locked(FirefighterDigitalTwinState& st,
                                const time::Timestamp& now);
    [[nodiscard]] std::optional<double> compute_exit_eta_locked(
        domain::ids::FloorId floor_id,
        const geometry::Point3D& pos,
        double speed) const noexcept;
    [[nodiscard]] SquadDigitalTwinSnapshot build_snapshot_locked(
        const time::Timestamp& now) const;
    void notify_sinks(const SquadDigitalTwinSnapshot& snapshot);
    void record_latency(std::uint64_t ns, std::size_t alerts_added) noexcept;

    FirefighterTwinConfig config_;
    std::string instance_id_;
    time::DefaultTimeProvider default_time_{};
    const time::TimeProvider* time_provider_;

    mutable std::mutex mutex_{};
    domain::ids::BuildingId building_id_{};
    std::map<domain::ids::FirefighterId, FirefighterDigitalTwinState> firefighters_{};
    std::map<domain::ids::RoomId, RoomEnvState> room_env_{};
    std::vector<ExitTarget> exits_{};
    mutable std::atomic<std::uint64_t> next_seq_{1U};

    mutable std::mutex sink_mutex_{};
    std::vector<SinkEntry> sinks_{};
    std::atomic<std::uint64_t> next_sink_id_{1U};

    std::atomic<std::uint64_t> packets_ingested_{0U};
    std::atomic<std::uint64_t> alerts_raised_{0U};
    std::atomic<std::uint64_t> maydays_triggered_{0U};
    std::atomic<std::uint64_t> pass_alarms_triggered_{0U};
    std::atomic<std::uint64_t> comms_dropouts_detected_{0U};
    std::atomic<std::uint64_t> sinks_notified_{0U};

    mutable std::mutex latency_mutex_{};
    std::uint64_t min_latency_ns_{0U};
    std::uint64_t max_latency_ns_{0U};
    std::uint64_t total_latency_ns_{0U};
};

} // namespace firevision::sensors

#endif // FIREVISION_SENSORS_FIREFIGHTER_TWIN_ENGINE_HPP
