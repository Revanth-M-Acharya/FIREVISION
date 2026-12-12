#include "firevision/simulation/benchmark/simulation_benchmark.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <utility>

#include "firevision/simulation/scenario/scenario_engine.hpp"
#include "firevision/simulation/timeline/emergency_timeline_engine.hpp"

namespace firevision::simulation {

namespace {

template <typename T>
void copy_vec(std::vector<T>& dst, const std::vector<T>& src) {
    dst.clear();
    dst.reserve(src.size());
    for (const auto& item : src) {
        dst.push_back(item);
    }
}

ScenarioDefinition build_benchmark_scenario(const SimulationBenchmarkConfig& cfg) {
    ScenarioDefinition def = ScenarioCatalog::create_preset(cfg.preset, cfg.seed);
    if (cfg.override_floors > 0U) {
        def.building.floor_count = cfg.override_floors;
    }
    if (cfg.override_rooms_per_floor > 0U) {
        def.building.rooms_per_floor = cfg.override_rooms_per_floor;
    }
    if (cfg.override_occupants_per_floor > 0U) {
        def.occupants.clear();
        for (std::uint32_t f = 1U; f <= def.building.floor_count; ++f) {
            ScenarioOccupantSpawn sp{};
            sp.spawn_id = f;
            sp.role = sensors::TrackedPersonRole::People;
            sp.count = cfg.override_occupants_per_floor;
            sp.floor_id = f;
            sp.room_id = static_cast<std::uint64_t>(f) * 100ULL + 1ULL;
            def.occupants.push_back(sp);
        }
    }
    return def;
}

} // namespace

SimulationBenchmarkSuiteReport::SimulationBenchmarkSuiteReport(
    const SimulationBenchmarkSuiteReport& other)
    : environment_tag(other.environment_tag),
      scenarios_benchmarked(other.scenarios_benchmarked),
      total_suite_wall_ms(other.total_suite_wall_ms) {
    copy_vec(results, other.results);
}

SimulationBenchmarkSuiteReport& SimulationBenchmarkSuiteReport::operator=(
    const SimulationBenchmarkSuiteReport& other) {
    if (this == &other) {
        return *this;
    }
    environment_tag = other.environment_tag;
    scenarios_benchmarked = other.scenarios_benchmarked;
    total_suite_wall_ms = other.total_suite_wall_ms;
    copy_vec(results, other.results);
    return *this;
}

SimulationBenchmarkResult SimulationBenchmarkRunner::run(
    const SimulationBenchmarkConfig& cfg) {
    SimulationBenchmarkResult out{};
    out.preset = cfg.preset;
    out.preset_name = to_string(cfg.preset);
    out.environment_tag = kSimulatedEnvironmentTag;

    TimelineConfig tcfg{};
    tcfg.default_step_dt_s = std::max(0.05, cfg.step_dt_s);
    tcfg.stop_on_scenario_outcome = false;

    EmergencyTimelineEngine tl("sim-bench", tcfg);
    const ScenarioDefinition def = build_benchmark_scenario(cfg);
    if (!tl.initialize(def).ok() || !tl.start().ok()) {
        out.ok = false;
        return out;
    }

    for (std::uint32_t w = 0U; w < cfg.warmup_ticks; ++w) {
        (void)tl.step(tcfg.default_step_dt_s);
    }

    const std::size_t target_ticks = std::max<std::size_t>(
        1U, static_cast<std::size_t>(std::ceil(std::max(0.1, cfg.duration_s) / tcfg.default_step_dt_s)));
    std::vector<double> tick_us;
    tick_us.reserve(target_ticks);

    const auto suite_t0 = std::chrono::steady_clock::now();
    for (std::size_t i = 0U; i < target_ticks; ++i) {
        const auto t0 = std::chrono::steady_clock::now();
        const auto frame = tl.step(tcfg.default_step_dt_s);
        const auto t1 = std::chrono::steady_clock::now();
        if (!frame.ok()) {
            out.ok = false;
            return out;
        }
        const double us =
            static_cast<double>(std::chrono::duration_cast<std::chrono::nanoseconds>(t1 - t0).count()) /
            1000.0;
        tick_us.push_back(us);
        out.peak_emitted_sensor_frames =
            std::max(out.peak_emitted_sensor_frames, frame.value().emitted_sensor_frames.size());
    }
    const auto suite_t1 = std::chrono::steady_clock::now();
    out.total_wall_ms =
        static_cast<double>(std::chrono::duration_cast<std::chrono::microseconds>(suite_t1 - suite_t0).count()) /
        1000.0;

    std::sort(tick_us.begin(), tick_us.end());
    double sum_us = 0.0;
    for (const double v : tick_us) {
        sum_us += v;
    }
    out.ticks_executed = tick_us.size();
    out.avg_tick_us = sum_us / static_cast<double>(tick_us.size());
    const std::size_t p95_idx =
        std::min(tick_us.size() - 1U, static_cast<std::size_t>(tick_us.size() * 95U / 100U));
    out.p95_tick_us = tick_us[p95_idx];
    out.max_tick_us = tick_us.back();
    out.ticks_per_second =
        out.total_wall_ms > 1e-6 ? (static_cast<double>(tick_us.size()) * 1000.0 / out.total_wall_ms) : 0.0;

    const auto tr = tl.export_trace();
    out.room_count = tl.fire_simulator().rooms().size();
    out.agent_count = tl.human_simulator().agents().size();
    out.sensor_count = tl.sensor_simulator().sensors().size();
    out.final_burning_rooms = tr.final_fire_metrics.burning_rooms;
    out.final_evacuated_count = tr.final_human_metrics.evacuated_count;
    out.final_score = tr.final_scenario_score;
    out.ok = true;
    return out;
}

SimulationBenchmarkSuiteReport SimulationBenchmarkRunner::run_all_presets_suite(
    double duration_s,
    double step_dt_s,
    std::uint64_t seed) {
    SimulationBenchmarkSuiteReport rep{};
    rep.environment_tag = kSimulatedEnvironmentTag;
    const auto t0 = std::chrono::steady_clock::now();
    for (const auto preset : ScenarioCatalog::all_presets()) {
        SimulationBenchmarkConfig cfg{};
        cfg.preset = preset;
        cfg.seed = seed;
        cfg.duration_s = duration_s;
        cfg.step_dt_s = step_dt_s;
        cfg.warmup_ticks = 1U;
        rep.results.push_back(run(cfg));
    }
    const auto t1 = std::chrono::steady_clock::now();
    rep.scenarios_benchmarked = rep.results.size();
    rep.total_suite_wall_ms =
        static_cast<double>(std::chrono::duration_cast<std::chrono::microseconds>(t1 - t0).count()) /
        1000.0;
    return rep;
}

} // namespace firevision::simulation
