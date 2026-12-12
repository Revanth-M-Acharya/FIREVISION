#ifndef FIREVISION_SIMULATION_VERIFICATION_MONTE_CARLO_VERIFIER_HPP
#define FIREVISION_SIMULATION_VERIFICATION_MONTE_CARLO_VERIFIER_HPP

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "firevision/simulation/scenario/scenario_types.hpp"
#include "firevision/simulation/simulation_types.hpp"
#include "firevision/simulation/timeline/emergency_timeline_types.hpp"

namespace firevision::simulation {

struct MonteCarloSweepConfig {
    std::vector<ScenarioPresetKind> presets{};
    std::vector<std::uint64_t> seeds{11ULL, 22ULL, 33ULL};
    double horizon_s{16.0};
    double step_dt_s{2.0};
    bool inject_randomized_faults{true};
    bool verify_replay_determinism{true};

    MonteCarloSweepConfig() = default;
    ~MonteCarloSweepConfig() = default;
    MonteCarloSweepConfig(const MonteCarloSweepConfig& other);
    MonteCarloSweepConfig& operator=(const MonteCarloSweepConfig& other);
    MonteCarloSweepConfig(MonteCarloSweepConfig&&) noexcept = default;
    MonteCarloSweepConfig& operator=(MonteCarloSweepConfig&&) noexcept = default;
};

struct MonteCarloTrialOutcome {
    ScenarioPresetKind preset{ScenarioPresetKind::OfficeFire};
    std::uint64_t seed{0U};
    ScenarioExecutionStatus final_status{ScenarioExecutionStatus::Running};
    double final_score{0.0};
    std::size_t burning_rooms{0U};
    std::size_t evacuated_count{0U};
    std::size_t total_agents{0U};
    std::uint64_t trace_checksum_fnv1a{0U};
    bool determinism_verified{false};
    bool invariants_ok{false};
};

struct MonteCarloSweepReport {
    std::string environment_tag{kSimulatedEnvironmentTag};
    std::size_t total_trials{0U};
    std::size_t passed_trials{0U};
    std::size_t failed_trials{0U};
    double mean_score{0.0};
    double min_score{0.0};
    double max_score{0.0};
    std::vector<MonteCarloTrialOutcome> trials{};
    std::vector<std::string> invariant_violations{};

    MonteCarloSweepReport() = default;
    ~MonteCarloSweepReport() = default;
    MonteCarloSweepReport(const MonteCarloSweepReport& other);
    MonteCarloSweepReport& operator=(const MonteCarloSweepReport& other);
    MonteCarloSweepReport(MonteCarloSweepReport&&) noexcept = default;
    MonteCarloSweepReport& operator=(MonteCarloSweepReport&&) noexcept = default;
};

struct TraceComparisonReport {
    bool identical{false};
    bool provenance_valid{false};
    double score_delta{0.0};
    double elapsed_delta_s{0.0};
    double max_temp_delta_c{0.0};
    std::int64_t evacuated_delta{0};
    std::int64_t burning_rooms_delta{0};
    std::uint64_t baseline_checksum{0U};
    std::uint64_t variant_checksum{0U};
    std::vector<std::string> differences{};

    TraceComparisonReport() = default;
    ~TraceComparisonReport() = default;
    TraceComparisonReport(const TraceComparisonReport& other);
    TraceComparisonReport& operator=(const TraceComparisonReport& other);
    TraceComparisonReport(TraceComparisonReport&&) noexcept = default;
    TraceComparisonReport& operator=(TraceComparisonReport&&) noexcept = default;
};

// Seeded Monte Carlo Sweep, Invariant & Trace Comparison Verifier (Phase 5.7).
class MonteCarloVerifier final {
public:
    [[nodiscard]] static MonteCarloSweepReport run_sweep(const MonteCarloSweepConfig& config);

    [[nodiscard]] static bool verify_determinism(ScenarioPresetKind preset,
                                                 std::uint64_t seed,
                                                 double horizon_s = 12.0,
                                                 double step_dt_s = 2.0);

    [[nodiscard]] static TraceComparisonReport compare_traces(
        const IncidentTimelineTrace& baseline,
        const IncidentTimelineTrace& variant);
};

} // namespace firevision::simulation

#endif // FIREVISION_SIMULATION_VERIFICATION_MONTE_CARLO_VERIFIER_HPP
