#include "firevision/simulation/verification/monte_carlo_verifier.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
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

std::uint64_t fnv1a_vec(const std::vector<std::uint8_t>& bytes) noexcept {
    std::uint64_t h = 14695981039346656037ULL;
    for (const auto b : bytes) {
        h ^= static_cast<std::uint64_t>(b);
        h *= 1099511628211ULL;
    }
    return h;
}

IncidentTimelineTrace execute_trial(ScenarioPresetKind preset,
                                    std::uint64_t seed,
                                    double horizon_s,
                                    double step_dt_s,
                                    bool inject_fault) {
    TimelineConfig cfg{};
    cfg.default_step_dt_s = std::max(0.1, step_dt_s);
    cfg.stop_on_scenario_outcome = false;

    EmergencyTimelineEngine tl("mc-trial", cfg);
    (void)tl.initialize_preset(preset, seed);
    (void)tl.start();

    if (inject_fault) {
        DeterministicPrng rng(seed ^ 0xA5A5A5A5ULL);
        const auto packet = tl.latest_world_packet();
        if (!packet.facility.rooms.empty()) {
            const std::size_t idx =
                static_cast<std::size_t>(rng.next_u64() % packet.facility.rooms.size());
            InjectedEventSpec fault{};
            fault.event_id = 77000ULL + (seed % 10000ULL);
            fault.kind = (rng.next_u64() % 2ULL == 0ULL) ? InjectedEventKind::SensorFailure
                                                         : InjectedEventKind::PowerFailure;
            fault.priority = SimulationEventPriority::High;
            fault.target_floor_id = packet.facility.rooms[idx].floor_id;
            fault.target_room_id = packet.facility.rooms[idx].room_id;
            fault.environment_tag = kSimulatedEnvironmentTag;
            (void)tl.inject_runtime_event(std::move(fault));
        }
    }

    (void)tl.run_until(horizon_s, cfg.default_step_dt_s);
    return tl.export_trace();
}

} // namespace

MonteCarloSweepConfig::MonteCarloSweepConfig(const MonteCarloSweepConfig& other)
    : horizon_s(other.horizon_s),
      step_dt_s(other.step_dt_s),
      inject_randomized_faults(other.inject_randomized_faults),
      verify_replay_determinism(other.verify_replay_determinism) {
    copy_vec(presets, other.presets);
    copy_vec(seeds, other.seeds);
}

MonteCarloSweepConfig& MonteCarloSweepConfig::operator=(const MonteCarloSweepConfig& other) {
    if (this == &other) {
        return *this;
    }
    copy_vec(presets, other.presets);
    copy_vec(seeds, other.seeds);
    horizon_s = other.horizon_s;
    step_dt_s = other.step_dt_s;
    inject_randomized_faults = other.inject_randomized_faults;
    verify_replay_determinism = other.verify_replay_determinism;
    return *this;
}

MonteCarloSweepReport::MonteCarloSweepReport(const MonteCarloSweepReport& other)
    : environment_tag(other.environment_tag),
      total_trials(other.total_trials),
      passed_trials(other.passed_trials),
      failed_trials(other.failed_trials),
      mean_score(other.mean_score),
      min_score(other.min_score),
      max_score(other.max_score) {
    copy_vec(trials, other.trials);
    copy_vec(invariant_violations, other.invariant_violations);
}

MonteCarloSweepReport& MonteCarloSweepReport::operator=(const MonteCarloSweepReport& other) {
    if (this == &other) {
        return *this;
    }
    environment_tag = other.environment_tag;
    total_trials = other.total_trials;
    passed_trials = other.passed_trials;
    failed_trials = other.failed_trials;
    mean_score = other.mean_score;
    min_score = other.min_score;
    max_score = other.max_score;
    copy_vec(trials, other.trials);
    copy_vec(invariant_violations, other.invariant_violations);
    return *this;
}

TraceComparisonReport::TraceComparisonReport(const TraceComparisonReport& other)
    : identical(other.identical),
      provenance_valid(other.provenance_valid),
      score_delta(other.score_delta),
      elapsed_delta_s(other.elapsed_delta_s),
      max_temp_delta_c(other.max_temp_delta_c),
      evacuated_delta(other.evacuated_delta),
      burning_rooms_delta(other.burning_rooms_delta),
      baseline_checksum(other.baseline_checksum),
      variant_checksum(other.variant_checksum) {
    copy_vec(differences, other.differences);
}

TraceComparisonReport& TraceComparisonReport::operator=(const TraceComparisonReport& other) {
    if (this == &other) {
        return *this;
    }
    identical = other.identical;
    provenance_valid = other.provenance_valid;
    score_delta = other.score_delta;
    elapsed_delta_s = other.elapsed_delta_s;
    max_temp_delta_c = other.max_temp_delta_c;
    evacuated_delta = other.evacuated_delta;
    burning_rooms_delta = other.burning_rooms_delta;
    baseline_checksum = other.baseline_checksum;
    variant_checksum = other.variant_checksum;
    copy_vec(differences, other.differences);
    return *this;
}

MonteCarloSweepReport MonteCarloVerifier::run_sweep(const MonteCarloSweepConfig& cfg) {
    MonteCarloSweepReport rep{};
    rep.environment_tag = kSimulatedEnvironmentTag;

    const std::vector<ScenarioPresetKind> presets =
        cfg.presets.empty() ? ScenarioCatalog::all_presets() : cfg.presets;
    const std::vector<std::uint64_t> seeds =
        cfg.seeds.empty() ? std::vector<std::uint64_t>{42ULL} : cfg.seeds;

    double sum_score = 0.0;
    double lo = std::numeric_limits<double>::max();
    double hi = std::numeric_limits<double>::lowest();

    for (const auto p : presets) {
        for (const auto sd : seeds) {
            const auto t1 = execute_trial(
                p, sd, cfg.horizon_s, cfg.step_dt_s, cfg.inject_randomized_faults);
            const auto bin1 = TimelineTraceCodec::serialize_binary(t1);
            const std::uint64_t c1 = fnv1a_vec(bin1);

            bool det_ok = true;
            if (cfg.verify_replay_determinism) {
                const auto t2 = execute_trial(
                    p, sd, cfg.horizon_s, cfg.step_dt_s, cfg.inject_randomized_faults);
                const auto bin2 = TimelineTraceCodec::serialize_binary(t2);
                det_ok = (bin1 == bin2) && (t1 == t2);
            }

            const bool inv_ok =
                (t1.environment_tag == kSimulatedEnvironmentTag) &&
                std::isfinite(t1.final_scenario_score) &&
                std::isfinite(t1.final_fire_metrics.max_temperature_c) &&
                t1.final_fire_metrics.max_temperature_c >= -30.0 &&
                t1.final_fire_metrics.max_temperature_c <= 1500.0 &&
                (t1.final_human_metrics.evacuated_count <= t1.final_human_metrics.total_agents) &&
                det_ok;

            MonteCarloTrialOutcome out{};
            out.preset = p;
            out.seed = sd;
            out.final_status = t1.final_status;
            out.final_score = t1.final_scenario_score;
            out.burning_rooms = t1.final_fire_metrics.burning_rooms;
            out.evacuated_count = t1.final_human_metrics.evacuated_count;
            out.total_agents = t1.final_human_metrics.total_agents;
            out.trace_checksum_fnv1a = c1;
            out.determinism_verified = det_ok;
            out.invariants_ok = inv_ok;

            if (inv_ok) {
                ++rep.passed_trials;
            } else {
                ++rep.failed_trials;
                rep.invariant_violations.push_back(
                    std::string(to_string(p)) + " seed=" + std::to_string(sd) +
                    " failed physical/determinism invariant");
            }
            sum_score += out.final_score;
            lo = std::min(lo, out.final_score);
            hi = std::max(hi, out.final_score);
            rep.trials.push_back(std::move(out));
        }
    }

    rep.total_trials = rep.trials.size();
    rep.mean_score =
        rep.total_trials > 0U ? sum_score / static_cast<double>(rep.total_trials) : 0.0;
    rep.min_score = rep.total_trials > 0U ? lo : 0.0;
    rep.max_score = rep.total_trials > 0U ? hi : 0.0;
    return rep;
}

bool MonteCarloVerifier::verify_determinism(ScenarioPresetKind preset,
                                            std::uint64_t seed,
                                            double horizon_s,
                                            double step_dt_s) {
    const auto a = execute_trial(preset, seed, horizon_s, step_dt_s, true);
    const auto b = execute_trial(preset, seed, horizon_s, step_dt_s, true);
    return (a == b) &&
           (TimelineTraceCodec::serialize_binary(a) == TimelineTraceCodec::serialize_binary(b));
}

TraceComparisonReport MonteCarloVerifier::compare_traces(
    const IncidentTimelineTrace& baseline,
    const IncidentTimelineTrace& variant) {
    TraceComparisonReport rep{};
    rep.provenance_valid = (baseline.environment_tag == kSimulatedEnvironmentTag) &&
                           (variant.environment_tag == kSimulatedEnvironmentTag);
    rep.baseline_checksum = fnv1a_vec(TimelineTraceCodec::serialize_binary(baseline));
    rep.variant_checksum = fnv1a_vec(TimelineTraceCodec::serialize_binary(variant));
    rep.score_delta = variant.final_scenario_score - baseline.final_scenario_score;
    rep.elapsed_delta_s = variant.total_elapsed_s - baseline.total_elapsed_s;
    rep.max_temp_delta_c =
        variant.final_fire_metrics.max_temperature_c - baseline.final_fire_metrics.max_temperature_c;
    rep.evacuated_delta =
        static_cast<std::int64_t>(variant.final_human_metrics.evacuated_count) -
        static_cast<std::int64_t>(baseline.final_human_metrics.evacuated_count);
    rep.burning_rooms_delta =
        static_cast<std::int64_t>(variant.final_fire_metrics.burning_rooms) -
        static_cast<std::int64_t>(baseline.final_fire_metrics.burning_rooms);

    if (baseline.scenario_id != variant.scenario_id) {
        rep.differences.push_back("scenario_id differs");
    }
    if (std::fabs(rep.score_delta) > 1e-6) {
        rep.differences.push_back("final_scenario_score differs");
    }
    if (rep.evacuated_delta != 0) {
        rep.differences.push_back("evacuated_count differs");
    }
    if (rep.burning_rooms_delta != 0) {
        rep.differences.push_back("burning_rooms differs");
    }
    if (std::fabs(rep.max_temp_delta_c) > 1e-4) {
        rep.differences.push_back("max_temperature_c differs");
    }
    rep.identical = (rep.baseline_checksum == rep.variant_checksum) && rep.differences.empty();
    return rep;
}

} // namespace firevision::simulation
