#ifndef FIREVISION_SIMULATION_VIRTUAL_SENSORS_VIRTUAL_SENSOR_SIMULATOR_HPP
#define FIREVISION_SIMULATION_VIRTUAL_SENSORS_VIRTUAL_SENSOR_SIMULATOR_HPP

#include <cstdint>
#include <map>
#include <mutex>
#include <optional>
#include <string>
#include <vector>

#include "firevision/core/status.hpp"
#include "firevision/events/event_bus.hpp"
#include "firevision/simulation/events/event_injection_types.hpp"
#include "firevision/simulation/scenario/scenario_types.hpp"
#include "firevision/simulation/virtual_sensors/virtual_sensor_types.hpp"
#include "firevision/time/time_sync.hpp"

namespace firevision::simulation {

[[nodiscard]] sensors::UniversalSensorType to_universal_sensor_type(
    VirtualSensorKind kind) noexcept;
[[nodiscard]] VirtualSensorKind from_universal_sensor_type(
    sensors::UniversalSensorType type) noexcept;

class VirtualSensorValidator final {
public:
    [[nodiscard]] static VirtualSensorValidationReport validate_profile(
        const VirtualSensorProfile& profile);
};

// Combines physical room/responder stimulus baselines with Phase 5.2 synthetic injected effects.
[[nodiscard]] VirtualEnvironmentStimulus apply_event_effects_to_stimulus(
    const VirtualEnvironmentStimulus& baseline,
    const SimulationWorldEffectsSnapshot& effects);

// Single-Owner Deterministic Virtual Sensor Simulator (Phase 5.3).
// Software-only synthetic telemetry producer supporting noise, latency delay queues,
// packet loss, calibration drift, random errors, false positives/negatives, RSSI, battery,
// offline failures, sampling frequency gating, and confidence estimation.
class VirtualSensorSimulator final {
public:
    explicit VirtualSensorSimulator(std::string simulator_id = "sim-virtual-sensors",
                                    std::uint64_t start_time_ns = 0ULL,
                                    std::uint64_t seed = 42ULL);
    ~VirtualSensorSimulator() = default;

    VirtualSensorSimulator(const VirtualSensorSimulator&) = delete;
    VirtualSensorSimulator& operator=(const VirtualSensorSimulator&) = delete;

    void attach_event_bus(events::EventBus* bus) noexcept;

    [[nodiscard]] core::Status register_sensor(VirtualSensorProfile profile);
    [[nodiscard]] core::Result<std::size_t> register_from_facility(
        const ScenarioFacilitySnapshot& facility,
        const VirtualSensorFaultModel& default_fault_model = VirtualSensorFaultModel{});
    [[nodiscard]] core::Status set_sensor_online(std::uint64_t sensor_id, bool online);
    [[nodiscard]] core::Status set_sensor_faulted(std::uint64_t sensor_id, bool faulted);
    [[nodiscard]] core::Status set_signal_strength(std::uint64_t sensor_id, double dbm);
    [[nodiscard]] core::Status set_battery_percent(std::uint64_t sensor_id, double pct);
    [[nodiscard]] core::Status reset_calibration_drift(std::uint64_t sensor_id);

    // Steps simulation clock by dt_seconds, evaluates sampling schedules for every registered
    // virtual sensor against stimulus, queues delayed frames, and returns delivered frames
    // whose receive_time <= current_time.
    [[nodiscard]] std::vector<VirtualSensorTelemetryFrame> step(
        double dt_seconds,
        const VirtualEnvironmentStimulus& stimulus);

    void reset();
    void clear();

    [[nodiscard]] std::optional<VirtualSensorProfile> find_sensor(std::uint64_t sensor_id) const;
    [[nodiscard]] std::vector<VirtualSensorProfile> sensors() const;
    [[nodiscard]] std::optional<VirtualSensorTelemetryFrame> latest_frame(
        std::uint64_t sensor_id) const;
    [[nodiscard]] VirtualSensorSimulatorStats statistics() const;
    [[nodiscard]] time::Timestamp simulation_time() const noexcept;
    [[nodiscard]] double elapsed_seconds() const noexcept;

private:
    struct SensorRuntimeState {
        VirtualSensorProfile profile{};
        double next_sample_time_s{0.0};
        double accumulated_drift{0.0};
        std::uint64_t next_sequence{1U};
        std::optional<VirtualSensorTelemetryFrame> last_delivered{};
    };

    struct DelayedEntry {
        std::uint64_t release_time_ns{0ULL};
        VirtualSensorTelemetryFrame frame{};
    };

    [[nodiscard]] double next_gaussian_locked() noexcept;
    [[nodiscard]] bool is_effect_offline_locked(
        const VirtualSensorProfile& prof,
        const VirtualEnvironmentStimulus& stim,
        double& out_effective_rssi) const noexcept;
    [[nodiscard]] double compute_confidence_locked(
        const SensorRuntimeState& st,
        double effective_rssi,
        double drift_abs,
        bool comms_degraded,
        bool is_random_err,
        bool is_fn,
        bool is_fp) const noexcept;
    void emit_bus_frame_locked(const VirtualSensorTelemetryFrame& frame);

    std::string id_;
    std::uint64_t seed_{42ULL};
    std::uint64_t start_time_ns_{0ULL};
    mutable std::mutex mutex_{};
    DeterministicPrng prng_{42ULL};
    events::EventBus* event_bus_{nullptr};
    time::SimulationClock sim_clock_{"sim-sensor-clock", 0ULL, time::ClockDomain::Steady};

    std::map<std::uint64_t, SensorRuntimeState> sensors_{};
    std::vector<DelayedEntry> delayed_queue_{};
    VirtualSensorSimulatorStats stats_{};
};

} // namespace firevision::simulation

#endif // FIREVISION_SIMULATION_VIRTUAL_SENSORS_VIRTUAL_SENSOR_SIMULATOR_HPP
