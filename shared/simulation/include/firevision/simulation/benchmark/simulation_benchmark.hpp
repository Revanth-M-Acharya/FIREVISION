#ifndef FIREVISION_SIMULATION_BENCHMARK_SIMULATION_BENCHMARK_HPP
#define FIREVISION_SIMULATION_BENCHMARK_SIMULATION_BENCHMARK_HPP

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "firevision/simulation/scenario/scenario_types.hpp"
#include "firevision/simulation/simulation_types.hpp"

namespace firevision::simulation {

struct SimulationBenchmarkConfig {
    ScenarioPresetKind preset{ScenarioPresetKind::OfficeFire};
    std::uint64_t seed{42ULL};
    double duration_s{30.0};
    double step_dt_s{1.0};
    std::uint32_t warmup_ticks{2U};
    std::uint32_t override_floors{0U};
    std::uint32_t override_rooms_per_floor{0U};
    std::uint32_t override_occupants_per_floor{0U};
};

struct SimulationBenchmarkResult {
    ScenarioPresetKind preset{ScenarioPresetKind::OfficeFire};
    std::string preset_name{};
    std::string environment_tag{kSimulatedEnvironmentTag};
    std::uint64_t ticks_executed{0U};
    std::size_t room_count{0U};
    std::size_t agent_count{0U};
    std::size_t sensor_count{0U};
    double total_wall_ms{0.0};
    double avg_tick_us{0.0};
    double p95_tick_us{0.0};
    double max_tick_us{0.0};
    double ticks_per_second{0.0};
    std::size_t peak_emitted_sensor_frames{0U};
    std::size_t final_burning_rooms{0U};
    std::size_t final_evacuated_count{0U};
    double final_score{0.0};
    bool ok{false};
};

struct SimulationBenchmarkSuiteReport {
    std::string environment_tag{kSimulatedEnvironmentTag};
    std::size_t scenarios_benchmarked{0U};
    double total_suite_wall_ms{0.0};
    std::vector<SimulationBenchmarkResult> results{};

    SimulationBenchmarkSuiteReport() = default;
    ~SimulationBenchmarkSuiteReport() = default;
    SimulationBenchmarkSuiteReport(const SimulationBenchmarkSuiteReport& other);
    SimulationBenchmarkSuiteReport& operator=(const SimulationBenchmarkSuiteReport& other);
    SimulationBenchmarkSuiteReport(SimulationBenchmarkSuiteReport&&) noexcept = default;
    SimulationBenchmarkSuiteReport& operator=(SimulationBenchmarkSuiteReport&&) noexcept = default;
};

// Deterministic Simulation Performance & Scalability Benchmark Runner (Phase 5.7).
class SimulationBenchmarkRunner final {
public:
    [[nodiscard]] static SimulationBenchmarkResult run(
        const SimulationBenchmarkConfig& config);

    [[nodiscard]] static SimulationBenchmarkSuiteReport run_all_presets_suite(
        double duration_s = 12.0,
        double step_dt_s = 1.0,
        std::uint64_t seed = 42ULL);
};

} // namespace firevision::simulation

#endif // FIREVISION_SIMULATION_BENCHMARK_SIMULATION_BENCHMARK_HPP
