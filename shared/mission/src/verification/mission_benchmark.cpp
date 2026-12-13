#include "firevision/mission/verification/mission_benchmark.hpp"

#include <algorithm>
#include <chrono>

#include "firevision/mission/planner/mission_planner.hpp"
#include "firevision/mission/recommendations/command_recommendation_engine.hpp"
#include "firevision/mission/replanning/dynamic_replanning_engine.hpp"

namespace firevision::mission::verification {

MissionInputSnapshot MissionBenchmarkRunner::build_synthetic_input(
    const MissionBenchmarkConfig& config) {
    MissionInputSnapshot in{};
    in.building_id = domain::ids::BuildingId{1U};
    in.bsm_version = 1U;
    in.simulation_tick = 100U;
    in.timestamp = time::Timestamp(10'000'000'000ULL, time::ClockDomain::Steady);

    const std::size_t rooms = std::max<std::size_t>(2U, config.room_count);
    in.graph_nodes.reserve(rooms);
    for (std::size_t r = 1U; r <= rooms; ++r) {
        sensors::DecisionGraphNode n{};
        n.node_id = static_cast<std::uint64_t>(r);
        n.room_id = domain::ids::RoomId{static_cast<std::uint64_t>(r)};
        n.floor_id = domain::ids::FloorId{1U};
        n.position = geometry::Point3D{static_cast<double>(r) * 4.0, 0.0, 0.0};
        n.is_exit = (r == 1U);
        if (n.is_exit) {
            n.exit_id = domain::ids::ExitId{1U};
            n.kind = sensors::DecisionNodeKind::ExitExterior;
        }
        in.graph_nodes.push_back(n);
    }
    in.graph_edges.reserve(rooms - 1U);
    for (std::size_t r = 1U; r < rooms; ++r) {
        sensors::DecisionGraphEdge e{};
        e.edge_id = static_cast<std::uint64_t>(r);
        e.from_node = static_cast<std::uint64_t>(r);
        e.to_node = static_cast<std::uint64_t>(r + 1U);
        e.distance_m = 4.0;
        e.bidirectional = true;
        in.graph_edges.push_back(e);
    }

    in.hazard_assessments.reserve(rooms);
    for (std::size_t r = 1U; r <= rooms; ++r) {
        sensors::RoomHazardAssessment h{};
        h.room_id = domain::ids::RoomId{static_cast<std::uint64_t>(r)};
        h.floor_id = domain::ids::FloorId{1U};
        h.hazard_score = (r % 5U == 0U) ? 0.72 : 0.25;
        h.smoke_score = h.hazard_score * 0.8;
        h.heat_score = h.hazard_score * 0.6;
        h.tenable = (h.hazard_score < 0.70);
        h.confidence = 0.92;
        in.hazard_assessments.push_back(h);
    }

    in.victims.reserve(config.occupant_count);
    for (std::size_t i = 1U; i <= config.occupant_count; ++i) {
        VictimProfile v{};
        v.victim_id = domain::ids::OccupantId{static_cast<std::uint64_t>(i)};
        v.floor_id = domain::ids::FloorId{1U};
        v.room_id = domain::ids::RoomId{static_cast<std::uint64_t>((i % (rooms - 1U)) + 2U)};
        v.smoke_density = static_cast<double>(i % 80U) / 100.0;
        v.temperature_k = 300.0 + static_cast<double>(i % 120U);
        v.co_ppm = static_cast<double>(i % 500U);
        v.medical_severity = static_cast<double>(i % 70U) / 100.0;
        v.distance_to_exit_m = 10.0 + static_cast<double>(i % 40U);
        v.trapped = (i % 10U == 0U);
        in.victims.push_back(v);
    }

    in.responders.reserve(config.responder_count);
    for (std::size_t i = 1U; i <= config.responder_count; ++i) {
        ResponderProfile ff{};
        ff.responder_id = domain::ids::FirefighterId{static_cast<std::uint64_t>(i)};
        ff.callsign = "FF-" + std::to_string(i);
        ff.floor_id = domain::ids::FloorId{1U};
        ff.room_id = domain::ids::RoomId{1U};
        ff.scba_pressure_bar = 290.0;
        ff.scba_remaining_s = 1800.0;
        ff.rit_capable = true;
        in.responders.push_back(ff);
    }

    return in;
}

MissionBenchmarkReport MissionBenchmarkRunner::run(const MissionBenchmarkConfig& config) {
    MissionBenchmarkReport report{};
    const MissionInputSnapshot base_in = build_synthetic_input(config);
    MissionInputSnapshot delta_in = base_in;
    delta_in.bsm_version = 2U;
    delta_in.simulation_tick = 101U;
    delta_in.timestamp = time::Timestamp(11'000'000'000ULL, time::ClockDomain::Steady);
    if (!delta_in.hazard_assessments.empty()) {
        delta_in.hazard_assessments.back().hazard_score = 0.90;
        delta_in.hazard_assessments.back().tenable = false;
    }

    planner::MissionPlannerConfig pcfg{};
    pcfg.max_missions_per_plan = config.max_missions;
    pcfg.enable_backup_routes = false;
    planner::MissionPlanner planner{pcfg};
    replanning::DynamicReplanningEngine replanner{};
    recommendations::CommandRecommendationEngine rec_engine{};

    const std::size_t iters = std::max<std::size_t>(1U, config.iterations);
    double total_gen_us = 0.0;
    double total_replan_us = 0.0;
    double total_rec_us = 0.0;

    planner::MissionPlanOutput last_plan{};
    recommendations::RecommendationReport last_rec{};

    for (std::size_t i = 0U; i < iters; ++i) {
        const auto t0 = std::chrono::steady_clock::now();
        last_plan = planner.plan(base_in);
        const auto t1 = std::chrono::steady_clock::now();
        total_gen_us += static_cast<double>(
            std::chrono::duration_cast<std::chrono::microseconds>(t1 - t0).count());

        if (last_plan.snapshot != nullptr) {
            const auto r0 = std::chrono::steady_clock::now();
            const auto rep = replanner.evaluate_and_replan(
                base_in, delta_in, *last_plan.snapshot, planner);
            const auto r1 = std::chrono::steady_clock::now();
            total_replan_us += static_cast<double>(
                std::chrono::duration_cast<std::chrono::microseconds>(r1 - r0).count());
            (void)rep;

            const auto c0 = std::chrono::steady_clock::now();
            last_rec = rec_engine.recommend(base_in, *last_plan.snapshot);
            const auto c1 = std::chrono::steady_clock::now();
            total_rec_us += static_cast<double>(
                std::chrono::duration_cast<std::chrono::microseconds>(c1 - c0).count());
        }
    }

    const double denom = static_cast<double>(iters) * 1000.0;
    report.mission_generation_ms = total_gen_us / denom;
    report.mission_replan_ms = total_replan_us / denom;
    report.recommendation_generation_ms = total_rec_us / denom;
    report.victims_processed = base_in.victims.size();
    report.responders_evaluated = base_in.responders.size();
    report.missions_generated =
        last_plan.snapshot != nullptr ? last_plan.snapshot->mission_list.size() : 0U;
    report.recommendations_generated = last_rec.recommendations.size();
    report.within_release_budgets =
        (report.mission_generation_ms < 10.0) &&
        (report.mission_replan_ms < 5.0) &&
        (report.recommendation_generation_ms < 3.0);

    return report;
}

} // namespace firevision::mission::verification
