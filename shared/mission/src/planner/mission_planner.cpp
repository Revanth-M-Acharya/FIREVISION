#include "firevision/mission/planner/mission_planner.hpp"

#include <algorithm>
#include <sstream>
#include <unordered_map>

namespace firevision::mission::planner {
namespace {

[[nodiscard]] MissionPriority priority_from_victim(const VictimProfile& v) noexcept {
    switch (v.bucket) {
        case VictimPriorityBucket::Critical:
        case VictimPriorityBucket::Trapped:
            return MissionPriority::ImmediateLifeSafety;
        case VictimPriorityBucket::Missing:
        case VictimPriorityBucket::High:
            return MissionPriority::Critical;
        case VictimPriorityBucket::Medium:
            return MissionPriority::High;
        case VictimPriorityBucket::Low:
            return MissionPriority::Medium;
        case VictimPriorityBucket::AlreadySafe:
        case VictimPriorityBucket::AlreadyRescued:
            return MissionPriority::Routine;
    }
    return MissionPriority::Low;
}

[[nodiscard]] MissionPriority priority_from_hazard(double hazard_score) noexcept {
    if (hazard_score >= 0.80) {
        return MissionPriority::Critical;
    }
    if (hazard_score >= 0.60) {
        return MissionPriority::High;
    }
    if (hazard_score >= 0.35) {
        return MissionPriority::Medium;
    }
    return MissionPriority::Low;
}

[[nodiscard]] int priority_rank(MissionPriority p) noexcept {
    return static_cast<int>(p);
}

[[nodiscard]] std::uint64_t find_staging_node_id(
    const MissionInputSnapshot& input) noexcept {
    for (const auto& n : input.graph_nodes) {
        if (n.is_exit || n.is_refuge) {
            return n.node_id;
        }
    }
    if (!input.graph_nodes.empty()) {
        return input.graph_nodes.front().node_id;
    }
    return 0U;
}

} // namespace

MissionPlanner::MissionPlanner(MissionPlannerConfig config)
    : config_(config) {}

MissionPlanOutput MissionPlanner::plan(const MissionInputSnapshot& input) {
    // 1. Prioritize victims (Phase 6.2)
    const victim::VictimPrioritizationResult victim_res = victim_engine_.prioritize(input);

    // 2. Build candidate missions across the 9 MissionKind categories
    std::vector<MissionState> missions;
    std::vector<MissionDependency> graph_edges;
    std::vector<MissionID> graph_nodes;
    std::vector<sensors::RouteRecommendation> route_plans;
    std::vector<MissionDecision> all_decisions;
    all_decisions.reserve(victim_res.decisions.size() + config_.max_missions_per_plan);
    all_decisions.insert(
        all_decisions.end(),
        std::make_move_iterator(victim_res.decisions.begin()),
        std::make_move_iterator(victim_res.decisions.end()));

    std::uint64_t next_mission_id = 1U;
    std::uint64_t next_decision_id = static_cast<std::uint64_t>(all_decisions.size()) + 1U;
    std::uint64_t next_route_id = 1U;

    const std::uint64_t staging_node = find_staging_node_id(input);
    const std::uint64_t plan_version = input.bsm_version > 0U ? input.bsm_version : 1U;

    auto add_mission = [&](MissionState m) -> MissionID {
        if (missions.size() >= config_.max_missions_per_plan) {
            return MissionID{};
        }
        const MissionID mid = m.mission_id;
        graph_nodes.push_back(mid);
        missions.push_back(std::move(m));
        return mid;
    };

    // 2a. Victim-driven missions: Search (missing), Rescue (critical/trapped/high),
    //     Evacuation (medium/low), Medical (child mission when medical_severity is high)
    for (const auto& v : victim_res.prioritized_victims) {
        if (missions.size() >= config_.max_missions_per_plan) {
            break;
        }
        if (v.bucket == VictimPriorityBucket::AlreadySafe ||
            v.bucket == VictimPriorityBucket::AlreadyRescued) {
            continue;
        }

        MissionState m{};
        m.mission_id = MissionID{next_mission_id++};
        if (v.bucket == VictimPriorityBucket::Missing) {
            m.kind = MissionKind::Search;
        } else if (v.bucket == VictimPriorityBucket::Critical ||
                   v.bucket == VictimPriorityBucket::Trapped ||
                   v.bucket == VictimPriorityBucket::High) {
            m.kind = MissionKind::Rescue;
        } else {
            m.kind = MissionKind::Evacuation;
        }
        m.priority = priority_from_victim(v);
        m.status = MissionStatus::Created;
        m.objective.title = std::string(to_string(m.kind)) + " occupant " +
                            std::to_string(v.victim_id.value());
        m.objective.target_floor_id = v.floor_id;
        m.objective.target_room_id = v.room_id;
        m.objective.target_victim_id = v.victim_id;
        m.objective.target_duration_s = std::max(60.0, v.estimated_rescue_time_s);
        m.constraints.require_thermal_imager =
            (v.smoke_density >= 0.40 || v.bucket == VictimPriorityBucket::Missing);
        m.constraints.require_forcible_entry = (v.trapped || !v.accessible || v.collapsed);
        m.constraints.requires_backup = (m.kind == MissionKind::Rescue || m.kind == MissionKind::Search);
        m.constraints.requires_rit = (m.kind == MissionKind::Rescue);

        m.risk.exposure_risk = v.danger_index;
        m.risk.collapse_risk = v.collapse_risk;
        m.risk.composite_risk = v.danger_index;

        m.score.overall_score = v.priority_score;
        m.score.urgency_score = v.priority_score / 100.0;
        m.score.feasibility_score = v.accessible ? 0.90 : 0.65;
        m.score.safety_margin_score = v.survivability;
        m.score.confidence = 0.90;

        m.decision.decision_id = next_decision_id++;
        m.decision.confidence_score = 0.90;
        m.decision.evidence_list.push_back(
            "victim_id=" + std::to_string(v.victim_id.value()) +
            ";bucket=" + to_string(v.bucket) +
            ";priority_score=" + std::to_string(v.priority_score));
        m.decision.reason_codes.push_back(MissionReason{
            "PLAN_VICTIM_MISSION",
            "Generated " + std::string(to_string(m.kind)) + " mission from prioritized victim",
            "mission_planner"});
        m.decision.decision_timestamp = input.timestamp;
        m.decision.decision_version = plan_version;
        m.decision.decision_source = "MissionPlanner";

        m.metadata.creation_tick = input.simulation_tick;
        m.metadata.created_at = input.timestamp;
        m.metadata.updated_at = input.timestamp;
        m.version = plan_version;

        const MissionID parent_id = add_mission(std::move(m));
        if (!parent_id.is_valid()) {
            break;
        }

        // Child Medical mission if medical severity is elevated and capacity permits
        if (v.medical_severity >= config_.medical_followup_threshold &&
            missions.size() < config_.max_missions_per_plan) {
            MissionState med{};
            med.mission_id = MissionID{next_mission_id++};
            med.parent_mission_id = parent_id;
            med.kind = MissionKind::Medical;
            med.priority = MissionPriority::Critical;
            med.status = MissionStatus::Created;
            med.objective.title =
                "Medical stabilization for occupant " + std::to_string(v.victim_id.value());
            med.objective.target_floor_id = v.floor_id;
            med.objective.target_room_id = v.room_id;
            med.objective.target_victim_id = v.victim_id;
            med.objective.target_duration_s = 120.0;
            med.constraints.requires_backup = false;
            med.constraints.requires_rit = false;

            MissionDependency dep{};
            dep.from_mission_id = parent_id;
            dep.to_mission_id = med.mission_id;
            dep.kind = MissionDependencyKind::Follows;
            dep.rationale = "Medical care follows victim extraction";
            med.dependencies.push_back(dep);
            graph_edges.push_back(dep);

            med.decision.decision_id = next_decision_id++;
            med.decision.confidence_score = 0.88;
            med.decision.evidence_list.push_back(
                "medical_severity=" + std::to_string(v.medical_severity));
            med.decision.reason_codes.push_back(MissionReason{
                "PLAN_MEDICAL_FOLLOWUP",
                "Medical severity exceeded threshold; scheduled post-extraction medical mission",
                "mission_planner"});
            med.decision.decision_timestamp = input.timestamp;
            med.decision.decision_version = plan_version;
            med.decision.decision_source = "MissionPlanner";
            med.metadata.creation_tick = input.simulation_tick;
            med.metadata.created_at = input.timestamp;
            med.metadata.updated_at = input.timestamp;
            med.version = plan_version;

            const MissionID child_id = add_mission(std::move(med));
            if (child_id.is_valid()) {
                for (auto& pm : missions) {
                    if (pm.mission_id == parent_id) {
                        pm.child_mission_ids.push_back(child_id);
                        break;
                    }
                }
            }
        }
    }

    // 2b. Hazard-driven missions: Suppression, Containment, Recon, Monitor
    for (const auto& h : input.hazard_assessments) {
        if (missions.size() >= config_.max_missions_per_plan) {
            break;
        }
        MissionKind hkind = MissionKind::Monitor;
        std::string rcode = "PLAN_MONITOR_ROOM";
        std::string rdesc = "Elevated room hazard requires continuous monitoring";
        if (h.confidence < config_.low_confidence_recon_threshold) {
            hkind = MissionKind::Recon;
            rcode = "PLAN_RECON_LOW_CONFIDENCE";
            rdesc = "Low sensor confidence in room; reconnaissance required";
        } else if (!h.tenable || h.hazard_score >= config_.suppression_hazard_threshold) {
            hkind = MissionKind::Suppression;
            rcode = "PLAN_SUPPRESSION";
            rdesc = "Severe room hazard requires fire suppression";
        } else if (h.hazard_score >= config_.containment_hazard_threshold) {
            hkind = MissionKind::Containment;
            rcode = "PLAN_CONTAINMENT";
            rdesc = "Moderate-high room hazard requires spread containment";
        } else if (h.hazard_score >= config_.monitor_hazard_threshold) {
            hkind = MissionKind::Monitor;
        } else {
            continue;
        }

        MissionState hm{};
        hm.mission_id = MissionID{next_mission_id++};
        hm.kind = hkind;
        hm.priority = priority_from_hazard(h.hazard_score);
        hm.status = MissionStatus::Created;
        hm.objective.title = std::string(to_string(hkind)) + " room " +
                             std::to_string(h.room_id.value());
        hm.objective.target_floor_id = h.floor_id;
        hm.objective.target_room_id = h.room_id;
        hm.objective.target_zone_id = h.zone_id;
        hm.objective.target_duration_s = 180.0;
        hm.constraints.requires_backup = (hkind == MissionKind::Suppression || hkind == MissionKind::Containment);
        hm.constraints.requires_rit = (hkind == MissionKind::Suppression);

        hm.risk.exposure_risk = h.hazard_score;
        hm.risk.collapse_risk = h.collapse_risk;
        hm.risk.thermal_risk = h.heat_score;
        hm.risk.smoke_toxicity_risk = std::max(h.smoke_score, h.co_score);
        hm.risk.composite_risk = h.hazard_score;

        hm.score.overall_score = h.hazard_score * 90.0;
        hm.score.urgency_score = h.hazard_score;
        hm.score.confidence = h.confidence;

        hm.decision.decision_id = next_decision_id++;
        hm.decision.confidence_score = std::clamp(h.confidence, 0.0, 1.0);
        hm.decision.supporting_hazards.push_back(h.room_id.value());
        hm.decision.evidence_list.push_back(
            "room_id=" + std::to_string(h.room_id.value()) +
            ";hazard_score=" + std::to_string(h.hazard_score));
        hm.decision.reason_codes.push_back(MissionReason{rcode, rdesc, "mission_planner"});
        hm.decision.decision_timestamp = input.timestamp;
        hm.decision.decision_version = plan_version;
        hm.decision.decision_source = "MissionPlanner";

        hm.metadata.creation_tick = input.simulation_tick;
        hm.metadata.created_at = input.timestamp;
        hm.metadata.updated_at = input.timestamp;
        hm.version = plan_version;

        add_mission(std::move(hm));
    }

    // 2c. Zone-driven Isolation missions
    for (const auto& z : input.zones) {
        if (missions.size() >= config_.max_missions_per_plan) {
            break;
        }
        if (z.isolated || z.hazard_score < config_.isolation_hazard_threshold) {
            continue;
        }

        MissionState zm{};
        zm.mission_id = MissionID{next_mission_id++};
        zm.kind = MissionKind::Isolation;
        zm.priority = priority_from_hazard(z.hazard_score);
        zm.status = MissionStatus::Created;
        zm.objective.title = "Isolate zone " + std::to_string(z.zone_id.value());
        zm.objective.target_floor_id = z.floor_id;
        zm.objective.target_zone_id = z.zone_id;
        if (!z.room_ids.empty()) {
            zm.objective.target_room_id = z.room_ids.front();
        }
        zm.objective.target_duration_s = 120.0;
        zm.constraints.requires_backup = false;
        zm.constraints.requires_rit = false;

        zm.risk.exposure_risk = z.hazard_score;
        zm.risk.composite_risk = z.hazard_score;
        zm.score.overall_score = z.hazard_score * 85.0;

        zm.decision.decision_id = next_decision_id++;
        zm.decision.confidence_score = 0.89;
        zm.decision.evidence_list.push_back(
            "zone_id=" + std::to_string(z.zone_id.value()) +
            ";hazard_score=" + std::to_string(z.hazard_score));
        zm.decision.reason_codes.push_back(MissionReason{
            "PLAN_ZONE_ISOLATION",
            "Unisolated high-hazard zone requires fire/smoke barrier isolation",
            "mission_planner"});
        zm.decision.decision_timestamp = input.timestamp;
        zm.decision.decision_version = plan_version;
        zm.decision.decision_source = "MissionPlanner";

        zm.metadata.creation_tick = input.simulation_tick;
        zm.metadata.created_at = input.timestamp;
        zm.metadata.updated_at = input.timestamp;
        zm.version = plan_version;

        add_mission(std::move(zm));
    }

    // Sort missions deterministically by priority descending, then mission_id ascending
    std::sort(missions.begin(), missions.end(), [](const MissionState& a, const MissionState& b) {
        if (priority_rank(a.priority) != priority_rank(b.priority)) {
            return priority_rank(a.priority) > priority_rank(b.priority);
        }
        if (a.score.overall_score != b.score.overall_score) {
            return a.score.overall_score > b.score.overall_score;
        }
        return a.mission_id.value() < b.mission_id.value();
    });

    // 3. Request routes via isolated SafeRoutePlanner (Phase 6.4) & prepare assignment requests
    std::vector<assignment::AssignmentRequest> assign_requests;
    assign_requests.reserve(missions.size());

    struct CachedRoute {
        bool found{false};
        double travel_time_s{30.0};
    };
    std::unordered_map<std::uint64_t, CachedRoute> route_cache;
    route_cache.reserve(input.graph_nodes.size() * 2U + 1U);

    std::unordered_map<std::uint64_t, const sensors::DecisionGraphNode*> node_by_room;
    node_by_room.reserve(input.graph_nodes.size());
    for (const auto& n : input.graph_nodes) {
        if (node_by_room.find(n.room_id.value()) == node_by_room.end()) {
            node_by_room.emplace(n.room_id.value(), &n);
        }
    }

    for (auto& m : missions) {
        std::uint64_t target_node = 0U;
        geometry::Point3D target_pos{};
        if (const auto nit = node_by_room.find(m.objective.target_room_id.value());
            nit != node_by_room.end()) {
            target_node = nit->second->node_id;
            target_pos = nit->second->position;
        }
        double route_cost_s = 30.0;

        if (staging_node != 0U && target_node != 0U && !input.graph_nodes.empty()) {
            const routing::MissionRouteKind rkind =
                (m.kind == MissionKind::Evacuation)
                    ? routing::MissionRouteKind::EvacuationRoute
                    : routing::MissionRouteKind::FirefighterRoute;
            const std::uint64_t cache_key =
                (target_node << 1U) | (rkind == routing::MissionRouteKind::EvacuationRoute ? 1ULL : 0ULL);
            const auto cit = route_cache.find(cache_key);
            if (cit != route_cache.end()) {
                if (cit->second.found) {
                    route_cost_s = cit->second.travel_time_s;
                }
            } else {
                routing::RouteRequest rreq{};
                rreq.request_id = next_route_id++;
                rreq.mission_id = m.mission_id;
                rreq.source_node_id = staging_node;
                rreq.target_node_id = target_node;
                rreq.route_kind = rkind;
                rreq.algorithm = config_.default_route_algorithm;
                rreq.require_backup = config_.enable_backup_routes;
                rreq.timestamp = input.timestamp;
                rreq.route_version = plan_version;

                const routing::RouteResult rres = route_planner_.plan_route(rreq, input);
                route_plans.push_back(rres.primary_route);
                if (rres.backup_route.has_value()) {
                    route_plans.push_back(*rres.backup_route);
                }
                all_decisions.push_back(rres.decision);
                if (rres.found) {
                    route_cost_s = rres.primary_route.estimated_travel_time_s;
                }
                route_cache.emplace(cache_key, CachedRoute{rres.found, route_cost_s});
            }
        }

        assignment::AssignmentRequest areq{};
        areq.mission = m;
        areq.target_position = target_pos;
        areq.estimated_route_cost_s = route_cost_s;
        assign_requests.push_back(std::move(areq));
    }

    // 4. Assign responders (Phase 6.3)
    const assignment::AssignmentBatchResult assign_res = assignment_engine_.assign_batch(
        assign_requests,
        input.responders,
        input.hazard_assessments,
        input.timestamp,
        plan_version);

    std::unordered_map<std::uint64_t, bool> assigned_map;
    assigned_map.reserve(assign_res.outcomes.size());
    for (const auto& o : assign_res.outcomes) {
        assigned_map[o.mission_id.value()] = o.assigned;
    }
    for (const auto& d : assign_res.decisions) {
        all_decisions.push_back(d);
    }

    for (auto& m : missions) {
        const auto it = assigned_map.find(m.mission_id.value());
        if (it != assigned_map.end() && it->second) {
            m.status = MissionStatus::Assigned;
        } else {
            m.status = MissionStatus::Queued;
        }
        all_decisions.push_back(m.decision);
    }

    // 5. Assemble immutable MissionSnapshot
    auto snap = std::make_shared<MissionSnapshot>();
    std::uint64_t next_snap_ver = 1U;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        next_snap_ver = state_.versions.snapshot_version + 1U;
        state_.plan_version = plan_version;
        state_.versions.mission_version = plan_version;
        state_.versions.assignment_version = plan_version;
        state_.versions.route_version = plan_version;
        state_.versions.decision_version = plan_version;
        state_.versions.recommendation_version = plan_version;
        state_.versions.snapshot_version = next_snap_ver;
        state_.active_mission_count = missions.size();
        state_.initialized = true;
    }

    snap->versions.mission_version = plan_version;
    snap->versions.assignment_version = plan_version;
    snap->versions.route_version = plan_version;
    snap->versions.decision_version = plan_version;
    snap->versions.recommendation_version = plan_version;
    snap->versions.snapshot_version = next_snap_ver;
    snap->timestamp = input.timestamp;
    snap->simulation_tick = input.simulation_tick;
    snap->environment_tag = input.environment_tag;

    snap->graph.graph_version = plan_version;
    snap->graph.nodes = std::move(graph_nodes);
    snap->graph.edges = std::move(graph_edges);

    snap->mission_list = std::move(missions);
    snap->assignments = assign_res.assignments;
    snap->victim_priorities = victim_res.prioritized_victims;
    snap->route_plans = std::move(route_plans);
    snap->decision_evidence = std::move(all_decisions);

    double sum_conf = 0.0;
    for (const auto& d : snap->decision_evidence) {
        sum_conf += d.confidence_score;
    }
    snap->average_confidence =
        snap->decision_evidence.empty()
            ? 1.0
            : (sum_conf / static_cast<double>(snap->decision_evidence.size()));

    snap->statistics.total_missions = snap->mission_list.size();
    snap->statistics.active_missions = snap->mission_list.size();
    snap->statistics.assigned_responders = assign_res.assigned_count;
    snap->statistics.average_confidence = snap->average_confidence;

    const MissionValidationReport report = MissionValidator::validate_snapshot(*snap);

    MissionPlannerState state_copy{};
    {
        std::lock_guard<std::mutex> lock(mutex_);
        latest_snapshot_ = snap;
        state_copy = state_;
    }

    MissionPlanOutput output{};
    output.snapshot = std::move(snap);
    output.validation_report = report;
    output.planner_state = state_copy;
    return output;
}

std::shared_ptr<const MissionSnapshot> MissionPlanner::latest_snapshot() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return latest_snapshot_;
}

MissionPlannerState MissionPlanner::planner_state() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return state_;
}

} // namespace firevision::mission::planner
