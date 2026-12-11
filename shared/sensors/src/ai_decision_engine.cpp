#include "firevision/sensors/ai_decision_engine.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <map>
#include <queue>
#include <set>
#include <sstream>
#include <utility>

namespace firevision::sensors {

namespace {

class FnAiDecisionSink final : public IAiDecisionSink {
public:
    FnAiDecisionSink(std::string name,
                     std::function<core::Status(const BuildingDecisionPlan&)> cb)
        : name_(std::move(name)), cb_(std::move(cb)) {}

    [[nodiscard]] std::string sink_name() const override { return name_; }

    [[nodiscard]] core::Status on_decision_plan_updated(
        const BuildingDecisionPlan& plan) override {
        return cb_ ? cb_(plan) : core::Status::success();
    }

private:
    std::string name_;
    std::function<core::Status(const BuildingDecisionPlan&)> cb_;
};

struct RoomConditionSummary {
    bool known{false};
    domain::ids::FloorId floor_id{};
    domain::ids::ZoneId zone_id{};
    double hazard_score{0.0};
    double safety_score{1.0};
    double evacuation_score{0.0};
    double heat_score{0.0};
    double smoke_score{0.0};
    double co_score{0.0};
    double collapse_risk{0.0};
    double electrical_risk{0.0};
    double explosion_risk{0.0};
    bool egress_blocked{false};
    bool tenable{true};
    RoomHazardSeverity severity{RoomHazardSeverity::Safe};
    double fire_arrival_s{1e9};
    bool fire_arrival_known{false};
    std::uint32_t occupant_count{0U};
    std::uint32_t vulnerable_count{0U};
    std::uint32_t trapped_count{0U};
};

RoomConditionSummary lookup_room_condition(
    domain::ids::RoomId room_id,
    const std::optional<BuildingHazardSnapshot>& hazard,
    const std::optional<FirePredictionResult>& fire,
    const std::optional<OccupancyIntelligenceSnapshot>& occupancy) {
    RoomConditionSummary cond;
    if (hazard.has_value()) {
        if (const auto* ra = hazard->find_room(room_id)) {
            cond.known = true;
            cond.floor_id = ra->floor_id;
            cond.zone_id = ra->zone_id;
            cond.hazard_score = ra->hazard_score;
            cond.safety_score = ra->safety_score;
            cond.evacuation_score = ra->evacuation_score;
            cond.heat_score = ra->heat_score;
            cond.smoke_score = ra->smoke_score;
            cond.co_score = ra->co_score;
            cond.collapse_risk = ra->collapse_risk;
            cond.electrical_risk = ra->electrical_risk;
            cond.explosion_risk = ra->explosion_risk;
            cond.tenable = ra->tenable;
            cond.severity = ra->severity;
        }
    }
    if (fire.has_value()) {
        if (const auto* h0 = fire->horizon_prediction(PredictionHorizon::TenSeconds)) {
            if (const auto* fr = h0->find_room(room_id)) {
                cond.known = true;
                if (fr->arrival_time_s.has_value()) {
                    cond.fire_arrival_known = true;
                    cond.fire_arrival_s = *fr->arrival_time_s;
                }
                if (fr->zone_kind == RoomPredictionZoneKind::ActiveFireCore) {
                    cond.fire_arrival_known = true;
                    cond.fire_arrival_s = 0.0;
                }
            }
        }
    }
    if (occupancy.has_value()) {
        for (const auto& za : occupancy->zone_summaries) {
            if ((za.room_id.is_valid() && za.room_id == room_id) ||
                (!za.room_id.is_valid() && cond.zone_id.is_valid() && za.zone_id == cond.zone_id)) {
                cond.occupant_count += za.total_people;
                cond.vulnerable_count += (za.disabled + za.children + za.patients);
                cond.trapped_count += za.stalled_or_trapped;
            }
        }
        std::uint32_t exact_occ = 0U;
        std::uint32_t exact_vuln = 0U;
        std::uint32_t exact_trapped = 0U;
        bool has_exact = false;
        for (const auto& tr : occupancy->tracks) {
            if (tr.room_id == room_id &&
                tr.movement_state != MovementState::ExitedBuilding) {
                has_exact = true;
                exact_occ += tr.group_count;
                if (is_vulnerable_role(tr.role)) {
                    exact_vuln += tr.group_count;
                }
                if (tr.movement_state == MovementState::Stalled ||
                    tr.movement_state == MovementState::Trapped) {
                    exact_trapped += tr.group_count;
                }
            }
        }
        if (has_exact) {
            cond.occupant_count = exact_occ;
            cond.vulnerable_count = exact_vuln;
            cond.trapped_count = exact_trapped;
        }
    }
    return cond;
}

RouteBlockCause evaluate_edge_block(
    const DecisionGraphEdge& edge,
    const std::optional<DecisionGraphNode>& to_node,
    const RoomConditionSummary& to_cond,
    double cumulative_time_s,
    RouteProfile profile,
    const AiDecisionEngineConfig& cfg,
    double& out_hazard) {
    out_hazard = to_cond.hazard_score;
    if (edge.manual_blocked) {
        return RouteBlockCause::ManualBlock;
    }
    if (to_cond.collapse_risk >= cfg.block_collapse_threshold) {
        return RouteBlockCause::StructuralCollapse;
    }
    if (to_cond.explosion_risk >= cfg.block_explosion_threshold) {
        return RouteBlockCause::ExplosionRisk;
    }
    if (to_cond.severity == RoomHazardSeverity::Unsurvivable) {
        return RouteBlockCause::FlashoverUnsurvivable;
    }
    if (to_cond.egress_blocked) {
        return RouteBlockCause::EgressObstructed;
    }
    const bool is_ff = (profile == RouteProfile::FirefighterTactical);
    const double max_haz = is_ff ? cfg.firefighter_block_hazard_threshold
                                 : cfg.occupant_block_hazard_threshold;
    if (to_cond.hazard_score >= max_haz) {
        return is_ff ? RouteBlockCause::FlashoverUnsurvivable
                     : RouteBlockCause::SmokeTenabilityExceeded;
    }
    if (!is_ff && to_cond.known && !to_cond.tenable &&
        !(to_node.has_value() && to_node->is_exit)) {
        return RouteBlockCause::SmokeTenabilityExceeded;
    }
    if (!is_ff && to_cond.fire_arrival_known &&
        !(to_node.has_value() && to_node->is_exit)) {
        if (to_cond.fire_arrival_s < cumulative_time_s + cfg.fire_arrival_safety_margin_s) {
            return RouteBlockCause::ImminentFireArrival;
        }
    }
    return RouteBlockCause::None;
}

} // namespace

ScopedAiDecisionSink::ScopedAiDecisionSink(AiDecisionEngine* engine,
                                           std::uint64_t sink_id) noexcept
    : engine_(engine), id_(sink_id) {}

ScopedAiDecisionSink::~ScopedAiDecisionSink() { unregister(); }

ScopedAiDecisionSink::ScopedAiDecisionSink(ScopedAiDecisionSink&& other) noexcept
    : engine_(other.engine_), id_(other.id_) {
    other.engine_ = nullptr;
    other.id_ = 0U;
}

ScopedAiDecisionSink& ScopedAiDecisionSink::operator=(ScopedAiDecisionSink&& other) noexcept {
    if (this != &other) {
        unregister();
        engine_ = other.engine_;
        id_ = other.id_;
        other.engine_ = nullptr;
        other.id_ = 0U;
    }
    return *this;
}

bool ScopedAiDecisionSink::is_active() const noexcept {
    return engine_ != nullptr && id_ != 0U;
}

void ScopedAiDecisionSink::unregister() noexcept {
    if (engine_ != nullptr && id_ != 0U) {
        engine_->unregister_sink(id_);
    }
    engine_ = nullptr;
    id_ = 0U;
}

AiDecisionEngine::AiDecisionEngine(AiDecisionEngineConfig config,
                                   std::string instance_id,
                                   const time::TimeProvider* time_provider)
    : config_(std::move(config)),
      instance_id_(instance_id.empty() ? "ai-decision-engine" : std::move(instance_id)),
      time_provider_(time_provider) {}

AiDecisionEngine::~AiDecisionEngine() = default;

time::Timestamp AiDecisionEngine::current_timestamp() const noexcept {
    if (time_provider_ != nullptr) {
        return time_provider_->steady_clock().now();
    }
    return fallback_clock_.now();
}

void AiDecisionEngine::clear_topology() {
    std::lock_guard<std::mutex> lock(mutex_);
    nodes_.clear();
    edges_.clear();
    adj_.clear();
    room_to_node_.clear();
}

void AiDecisionEngine::add_node(DecisionGraphNode node) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (node.node_id == 0U && node.room_id.is_valid()) {
        node.node_id = node.room_id.value();
    }
    if (node.room_id.is_valid()) {
        room_to_node_[node.room_id] = node.node_id;
    }
    nodes_[node.node_id] = std::move(node);
}

void AiDecisionEngine::add_edge(DecisionGraphEdge edge) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (edge.distance_m < 0.1) {
        edge.distance_m = 0.1;
    }
    edges_[edge.edge_id] = edge;
    adj_[edge.from_node].push_back(DirectedEdge{edge, edge.from_node, edge.to_node});
    if (edge.bidirectional) {
        DirectedEdge rev{edge, edge.to_node, edge.from_node};
        adj_[edge.to_node].push_back(std::move(rev));
    }
}

bool AiDecisionEngine::set_edge_blocked(std::uint64_t edge_id,
                                        bool blocked,
                                        std::string reason) {
    std::lock_guard<std::mutex> lock(mutex_);
    auto it = edges_.find(edge_id);
    if (it == edges_.end()) {
        return false;
    }
    it->second.manual_blocked = blocked;
    it->second.block_reason = std::move(reason);
    for (auto& [nid, vec] : adj_) {
        (void)nid;
        for (auto& de : vec) {
            if (de.edge.edge_id == edge_id) {
                de.edge.manual_blocked = it->second.manual_blocked;
                de.edge.block_reason = it->second.block_reason;
            }
        }
    }
    return true;
}

std::size_t AiDecisionEngine::node_count() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return nodes_.size();
}

std::size_t AiDecisionEngine::edge_count() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return edges_.size();
}

RouteRecommendation AiDecisionEngine::compute_route_locked(
    std::uint64_t source_node_id,
    RouteProfile profile,
    std::optional<std::uint64_t> target_node_id,
    std::uint64_t& route_seq) const {
    RouteRecommendation rec;
    rec.route_id = route_seq++;
    rec.source_node_id = source_node_id;
    if (const auto sit = nodes_.find(source_node_id); sit != nodes_.end()) {
        rec.source_room_id = sit->second.room_id;
    }
    rec.profile = profile;

    if (nodes_.find(source_node_id) == nodes_.end()) {
        rec.status = RouteEvaluationStatus::NoRouteAvailable;
        rec.passable = false;
        rec.rationale = "Source node not registered in decision topology";
        return rec;
    }

    const double base_speed = (profile == RouteProfile::FirefighterTactical)
                                  ? config_.firefighter_speed_mps
                                  : config_.occupant_speed_mps;
    const double hazard_weight =
        (profile == RouteProfile::SafestMinHazard)
            ? config_.safe_route_hazard_weight
            : ((profile == RouteProfile::FirefighterTactical)
                   ? config_.tactical_route_hazard_weight
                   : config_.best_route_hazard_weight);

    struct QueueEntry {
        double cost{0.0};
        double dist_m{0.0};
        double time_s{0.0};
        double cum_hazard{0.0};
        double max_hazard{0.0};
        double min_margin_s{1e9};
        std::uint64_t node_id{0U};
        bool operator>(const QueueEntry& other) const noexcept {
            if (cost != other.cost) {
                return cost > other.cost;
            }
            return node_id > other.node_id;
        }
    };

    struct ParentRef {
        std::uint64_t prev_node{0U};
        std::uint64_t edge_id{0U};
        double edge_dist_m{0.0};
        double step_hazard{0.0};
        double step_fire_arrival_s{1e9};
    };

    std::map<std::uint64_t, double> best_cost;
    std::map<std::uint64_t, QueueEntry> best_state;
    std::map<std::uint64_t, ParentRef> parents;
    std::priority_queue<QueueEntry, std::vector<QueueEntry>, std::greater<QueueEntry>> pq;

    QueueEntry start;
    start.node_id = source_node_id;
    best_cost[source_node_id] = 0.0;
    best_state[source_node_id] = start;
    pq.push(start);

    std::optional<std::uint64_t> reached_goal;

    while (!pq.empty()) {
        const QueueEntry cur = pq.top();
        pq.pop();

        const auto cit = best_cost.find(cur.node_id);
        if (cit != best_cost.end() && cur.cost > cit->second + 1e-12) {
            continue;
        }

        const auto node_it = nodes_.find(cur.node_id);
        if (node_it == nodes_.end()) {
            continue;
        }
        const bool goal_hit = target_node_id.has_value()
                                  ? (cur.node_id == *target_node_id)
                                  : node_it->second.is_exit;
        if (goal_hit) {
            reached_goal = cur.node_id;
            break;
        }

        const auto adj_it = adj_.find(cur.node_id);
        if (adj_it == adj_.end()) {
            continue;
        }

        for (const auto& de : adj_it->second) {
            const auto to_it = nodes_.find(de.to_node);
            if (to_it == nodes_.end()) {
                continue;
            }
            const auto cond = lookup_room_condition(
                to_it->second.room_id, latest_hazard_, latest_fire_, latest_occupancy_);
            const double edge_speed = de.edge.stair_transition
                                          ? (base_speed / config_.stair_time_penalty_factor)
                                          : base_speed;
            const double step_time_s = de.edge.distance_m / std::max(0.25, edge_speed);
            const double next_time_s = cur.time_s + step_time_s;

            double seg_hazard = 0.0;
            const auto block = evaluate_edge_block(
                de.edge, to_it->second, cond, next_time_s, profile, config_, seg_hazard);
            if (block != RouteBlockCause::None) {
                continue;
            }

            double step_cost = step_time_s + (seg_hazard * hazard_weight * (1.0 + step_time_s * 0.2));
            if (profile == RouteProfile::SafestMinHazard && cond.fire_arrival_known &&
                !to_it->second.is_exit) {
                const double margin = std::max(1.0, cond.fire_arrival_s - next_time_s);
                step_cost += 60.0 / margin;
            }
            if (de.edge.fire_door_rated && profile == RouteProfile::SafestMinHazard) {
                step_cost *= 0.92;
            }

            const double next_cost = cur.cost + step_cost;
            const auto b_it = best_cost.find(de.to_node);
            if (b_it == best_cost.end() || next_cost + 1e-12 < b_it->second) {
                QueueEntry nxt;
                nxt.cost = next_cost;
                nxt.dist_m = cur.dist_m + de.edge.distance_m;
                nxt.time_s = next_time_s;
                nxt.cum_hazard = cur.cum_hazard + seg_hazard;
                nxt.max_hazard = std::max(cur.max_hazard, seg_hazard);
                double next_margin = cur.min_margin_s;
                if (cond.fire_arrival_known) {
                    next_margin = std::min(next_margin, cond.fire_arrival_s - next_time_s);
                }
                nxt.min_margin_s = next_margin;
                nxt.node_id = de.to_node;

                best_cost[de.to_node] = next_cost;
                best_state[de.to_node] = nxt;
                parents[de.to_node] = ParentRef{cur.node_id, de.edge.edge_id, de.edge.distance_m,
                                                seg_hazard, cond.fire_arrival_s};
                pq.push(nxt);
            }
        }
    }

    if (!reached_goal.has_value()) {
        rec.status = RouteEvaluationStatus::BlockedUnsurvivable;
        rec.passable = false;
        rec.rationale = "No passable safe path to exit under current hazard/blockage constraints";
        return rec;
    }

    const std::uint64_t goal_id = *reached_goal;
    const auto& final_state = best_state.at(goal_id);
    rec.target_node_id = goal_id;
    if (const auto git = nodes_.find(goal_id); git != nodes_.end()) {
        rec.target_exit_id = git->second.exit_id;
    }
    rec.passable = true;
    rec.total_distance_m = final_state.dist_m;
    rec.estimated_travel_time_s = final_state.time_s;
    rec.max_segment_hazard = final_state.max_hazard;
    rec.cumulative_exposure_risk = final_state.cum_hazard;
    rec.min_fire_margin_s = final_state.min_margin_s;

    if (final_state.max_hazard >= 0.48) {
        rec.status = RouteEvaluationStatus::DegradedPassable;
    } else if (final_state.max_hazard >= 0.25) {
        rec.status = RouteEvaluationStatus::SuboptimalHazardExposed;
    } else {
        rec.status = RouteEvaluationStatus::OptimalSafe;
    }

    // Reconstruct forward path
    std::vector<std::uint64_t> rev_nodes;
    std::vector<ParentRef> rev_steps;
    std::uint64_t cursor = goal_id;
    rev_nodes.push_back(cursor);
    while (cursor != source_node_id) {
        const auto pit = parents.find(cursor);
        if (pit == parents.end()) {
            break;
        }
        rev_steps.push_back(pit->second);
        cursor = pit->second.prev_node;
        rev_nodes.push_back(cursor);
    }

    std::reverse(rev_nodes.begin(), rev_nodes.end());
    std::reverse(rev_steps.begin(), rev_steps.end());

    rec.waypoint_nodes = std::move(rev_nodes);
    for (std::size_t i = 0U; i < rec.waypoint_nodes.size(); ++i) {
        const std::uint64_t nid = rec.waypoint_nodes[i];
        const auto nit = nodes_.find(nid);
        if (nit != nodes_.end() && nit->second.room_id.is_valid()) {
            rec.waypoint_rooms.push_back(nit->second.room_id);
        }
        if (i > 0U && (i - 1U) < rev_steps.size()) {
            const auto& pr = rev_steps[i - 1U];
            RouteStep step;
            step.node_id = nid;
            if (nit != nodes_.end()) {
                step.room_id = nit->second.room_id;
            }
            step.edge_id = pr.edge_id;
            step.distance_m = pr.edge_dist_m;
            step.exposure_risk = pr.step_hazard;
            step.predicted_fire_arrival_s = pr.step_fire_arrival_s;
            rec.steps.push_back(std::move(step));
        }
    }

    std::ostringstream rs;
    rs << to_string(profile) << " route via " << rec.waypoint_nodes.size()
       << " nodes (" << rec.total_distance_m << " m, max_haz=" << rec.max_segment_hazard << ")";
    rec.rationale = rs.str();
    return rec;
}

RouteRecommendation AiDecisionEngine::compute_route_from_room(
    domain::ids::RoomId source_room_id,
    RouteProfile profile,
    std::optional<domain::ids::RoomId> target_room_id) const {
    std::lock_guard<std::mutex> lock(mutex_);
    std::uint64_t src_node = source_room_id.value();
    if (const auto it = room_to_node_.find(source_room_id); it != room_to_node_.end()) {
        src_node = it->second;
    }
    std::optional<std::uint64_t> dst_node;
    if (target_room_id.has_value()) {
        if (const auto it = room_to_node_.find(*target_room_id); it != room_to_node_.end()) {
            dst_node = it->second;
        } else {
            dst_node = target_room_id->value();
        }
    }
    std::uint64_t temp_seq = 1U;
    return compute_route_locked(src_node, profile, dst_node, temp_seq);
}

core::Status AiDecisionEngine::on_risk_assessed(const BuildingRiskAssessment& assessment) {
    BuildingDecisionPlan plan;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        latest_risk_ = assessment;
        auto res = evaluate_locked(assessment.building_id, false, ReplanTriggerReason::InitialPlan);
        if (!res.ok()) {
            return res.status();
        }
        plan = std::move(res).value();
    }
    notify_sinks(plan);
    return core::Status::success();
}

core::Status AiDecisionEngine::on_hazard_updated(const BuildingHazardSnapshot& snapshot) {
    BuildingDecisionPlan plan;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        latest_hazard_ = snapshot;
        auto res = evaluate_locked(snapshot.building_id, false, ReplanTriggerReason::InitialPlan);
        if (!res.ok()) {
            return res.status();
        }
        plan = std::move(res).value();
    }
    notify_sinks(plan);
    return core::Status::success();
}

core::Status AiDecisionEngine::on_fire_prediction_updated(const FirePredictionResult& result) {
    std::lock_guard<std::mutex> lock(mutex_);
    latest_fire_ = result;
    return core::Status::success();
}

core::Status AiDecisionEngine::on_occupancy_updated(
    const OccupancyIntelligenceSnapshot& snapshot) {
    std::lock_guard<std::mutex> lock(mutex_);
    latest_occupancy_ = snapshot;
    return core::Status::success();
}

core::Status AiDecisionEngine::on_firefighter_twin_updated(
    const SquadDigitalTwinSnapshot& snapshot) {
    BuildingDecisionPlan plan;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        latest_squad_ = snapshot;
        const domain::ids::BuildingId bid = latest_hazard_.has_value()
                                                ? latest_hazard_->building_id
                                                : domain::ids::BuildingId{1U};
        auto res = evaluate_locked(bid, false, ReplanTriggerReason::InitialPlan);
        if (!res.ok()) {
            return res.status();
        }
        plan = std::move(res).value();
    }
    notify_sinks(plan);
    return core::Status::success();
}

core::Result<BuildingDecisionPlan> AiDecisionEngine::compute_plan(
    domain::ids::BuildingId building_id,
    bool force_replan_reason,
    ReplanTriggerReason explicit_reason) {
    BuildingDecisionPlan plan;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        auto res = evaluate_locked(building_id, force_replan_reason, explicit_reason);
        if (!res.ok()) {
            return res.status();
        }
        plan = std::move(res).value();
    }
    notify_sinks(plan);
    return plan;
}

core::Result<BuildingDecisionPlan> AiDecisionEngine::evaluate_locked(
    domain::ids::BuildingId building_id,
    bool force_replan,
    ReplanTriggerReason explicit_reason) {
    const auto t0 = current_timestamp();

    BuildingDecisionPlan plan;
    plan.building_id = building_id.is_valid() ? building_id : domain::ids::BuildingId{1U};
    plan.generated_at = t0;
    plan.plan_sequence = next_plan_seq_++;
    plan.plan_revision = current_revision_;

    if (latest_risk_.has_value()) {
        plan.overall_threat = latest_risk_->threat_level;
        plan.resource_allocations = latest_risk_->resource_allocations;
        plan.unmet_shortfalls = latest_risk_->unmet_resource_shortfalls;
    } else if (latest_hazard_.has_value()) {
        if (latest_hazard_->max_hazard_score >= 0.85) {
            plan.overall_threat = ThreatLevel::Severe;
        } else if (latest_hazard_->max_hazard_score >= 0.55) {
            plan.overall_threat = ThreatLevel::High;
        } else if (latest_hazard_->max_hazard_score >= 0.25) {
            plan.overall_threat = ThreatLevel::Moderate;
        }
    }

    // 1. Scan all edges for Blocked Route Reports
    std::set<std::uint64_t> blocked_edge_ids;
    for (const auto& [eid, edge] : edges_) {
        (void)eid;
        const auto from_it = nodes_.find(edge.from_node);
        const auto to_it = nodes_.find(edge.to_node);
        if (from_it == nodes_.end() || to_it == nodes_.end()) {
            continue;
        }
        const auto c_from = lookup_room_condition(
            from_it->second.room_id, latest_hazard_, latest_fire_, latest_occupancy_);
        const auto c_to = lookup_room_condition(
            to_it->second.room_id, latest_hazard_, latest_fire_, latest_occupancy_);

        double h1 = 0.0;
        double h2 = 0.0;
        const auto b1 = evaluate_edge_block(
            edge, to_it->second, c_to, 5.0, RouteProfile::SafestMinHazard, config_, h1);
        const auto b2 = edge.bidirectional
                            ? evaluate_edge_block(edge, from_it->second, c_from, 5.0,
                                                  RouteProfile::SafestMinHazard, config_, h2)
                            : RouteBlockCause::None;
        const RouteBlockCause worst = (b1 != RouteBlockCause::None) ? b1 : b2;
        if (worst != RouteBlockCause::None) {
            blocked_edge_ids.insert(edge.edge_id);
            BlockedRouteReport br;
            br.edge_id = edge.edge_id;
            br.from_node = edge.from_node;
            br.to_node = edge.to_node;
            br.from_room_id = from_it->second.room_id;
            br.to_room_id = to_it->second.room_id;
            br.via_infra_id = edge.via_infra_id;
            br.block_cause = worst;
            br.hazard_score = std::max(h1, h2);
            if (c_to.fire_arrival_known || c_from.fire_arrival_known) {
                br.predicted_fire_arrival_s = std::min(c_to.fire_arrival_s, c_from.fire_arrival_s);
            }
            br.reopen_unlikely = (worst == RouteBlockCause::StructuralCollapse ||
                                  worst == RouteBlockCause::ExplosionRisk ||
                                  worst == RouteBlockCause::FlashoverUnsurvivable);
            br.summary = std::string("Edge ") + std::to_string(edge.edge_id) + " blocked (" +
                         to_string(worst) + ")";
            plan.blocked_routes.push_back(std::move(br));
        }
    }

    // 2. Compute Best Route, Safe Route & Evacuation Plan per Room Node
    std::set<domain::ids::RoomId> seen_rooms;
    std::set<domain::ids::RoomId> rescue_candidate_rooms;
    std::set<domain::ids::RoomId> attack_candidate_rooms;
    for (const auto& [nid, node] : nodes_) {
        if (node.is_exit || !node.room_id.is_valid() || !seen_rooms.insert(node.room_id).second) {
            continue;
        }
        auto best_r =
            compute_route_locked(nid, RouteProfile::FastestDirect, std::nullopt, next_route_seq_);
        auto safe_r =
            compute_route_locked(nid, RouteProfile::SafestMinHazard, std::nullopt, next_route_seq_);

        const auto cond = lookup_room_condition(
            node.room_id, latest_hazard_, latest_fire_, latest_occupancy_);
        if (cond.heat_score >= 0.45 || cond.smoke_score >= 0.50) {
            attack_candidate_rooms.insert(node.room_id);
        }

        if (cond.occupant_count > 0U || cond.evacuation_score >= 0.30 || !safe_r.passable) {
            EvacuationPlanItem ev;
            ev.room_id = node.room_id;
            ev.floor_id = node.floor_id.is_valid() ? node.floor_id : cond.floor_id;
            ev.zone_id = node.zone_id.is_valid() ? node.zone_id : cond.zone_id;
            ev.occupant_count = cond.occupant_count;
            ev.vulnerable_count = cond.vulnerable_count;
            ev.trapped_count = cond.trapped_count;
            ev.recommended_exit_id = safe_r.passable ? safe_r.target_exit_id : best_r.target_exit_id;
            ev.best_route = best_r;
            ev.safe_route = safe_r;
            ev.requires_assisted_rescue =
                (!safe_r.passable || cond.trapped_count > 0U || cond.vulnerable_count > 0U);
            ev.urgency_score = std::clamp(
                cond.evacuation_score + (cond.trapped_count > 0U ? 0.35 : 0.0) +
                    (cond.vulnerable_count > 0U ? 0.20 : 0.0) + (!safe_r.passable ? 0.25 : 0.0),
                0.0, 1.0);
            if (!safe_r.passable) {
                ev.directive_text =
                    "SHELTER-IN-PLACE / DISPATCH RESCUE: Primary egress obstructed";
                rescue_candidate_rooms.insert(node.room_id);
            } else if (ev.requires_assisted_rescue) {
                ev.directive_text = "ASSISTED EVACUATION via safest corridor";
                rescue_candidate_rooms.insert(node.room_id);
            } else {
                ev.directive_text = "IMMEDIATE SELF-EVACUATION via safest exit";
            }
            plan.evacuation_plan.push_back(std::move(ev));
        }

        plan.best_routes.push_back(std::move(best_r));
        plan.safe_routes.push_back(std::move(safe_r));
    }

    std::sort(plan.evacuation_plan.begin(), plan.evacuation_plan.end(),
              [](const EvacuationPlanItem& a, const EvacuationPlanItem& b) {
                  if (a.urgency_score != b.urgency_score) {
                      return a.urgency_score > b.urgency_score;
                  }
                  return a.room_id < b.room_id;
              });

    // 3. Fire / Smoke / Utility Isolation Directives
    for (const auto& [eid, edge] : edges_) {
        (void)eid;
        if (edge.kind != DecisionEdgeKind::FireBarrierDoor && !edge.fire_door_rated) {
            continue;
        }
        const auto from_it = nodes_.find(edge.from_node);
        const auto to_it = nodes_.find(edge.to_node);
        if (from_it == nodes_.end() || to_it == nodes_.end()) {
            continue;
        }
        const auto ca = lookup_room_condition(
            from_it->second.room_id, latest_hazard_, latest_fire_, latest_occupancy_);
        const auto cb = lookup_room_condition(
            to_it->second.room_id, latest_hazard_, latest_fire_, latest_occupancy_);
        const double max_smoke = std::max(ca.smoke_score, cb.smoke_score);
        const double max_heat = std::max(ca.heat_score, cb.heat_score);
        const double min_haz = std::min(ca.hazard_score, cb.hazard_score);
        const double max_haz = std::max(ca.hazard_score, cb.hazard_score);
        if ((max_smoke >= config_.isolation_smoke_threshold ||
             max_heat >= config_.isolation_heat_threshold) &&
            (max_haz - min_haz) >= 0.20) {
            const bool a_hotter = ca.hazard_score >= cb.hazard_score;
            const auto& hot_node = a_hotter ? from_it->second : to_it->second;
            IsolationDirective iso;
            iso.directive_id = next_directive_seq_++;
            iso.actuator_kind = IsolationActuatorKind::FireDoor;
            iso.target_room_id = hot_node.room_id;
            iso.target_zone_id = hot_node.zone_id;
            iso.target_infra_id = edge.via_infra_id;
            iso.edge_id = edge.edge_id;
            iso.isolate_now = true;
            iso.priority = (max_heat >= 0.70) ? TacticalPriorityTier::CriticalLifeSafety
                                              : TacticalPriorityTier::Immediate;
            iso.expected_spread_reduction = std::clamp(0.45 + 0.40 * max_haz, 0.0, 0.92);
            iso.reason = "Close rated fire barrier door to arrest smoke/thermal migration";
            plan.isolation_directives.push_back(std::move(iso));
        }
    }

    for (const auto& [nid, node] : nodes_) {
        (void)nid;
        const auto cond = lookup_room_condition(
            node.room_id, latest_hazard_, latest_fire_, latest_occupancy_);
        if (node.has_isolation_actuator &&
            (cond.smoke_score >= config_.isolation_smoke_threshold ||
             cond.electrical_risk >= 0.50 || cond.explosion_risk >= 0.45)) {
            IsolationDirective iso;
            iso.directive_id = next_directive_seq_++;
            iso.actuator_kind = node.actuator_kind;
            iso.target_room_id = node.room_id;
            iso.target_zone_id = node.zone_id;
            iso.target_infra_id = node.infra_id;
            iso.isolate_now = true;
            iso.priority = (cond.explosion_risk >= 0.45)
                               ? TacticalPriorityTier::CriticalLifeSafety
                               : TacticalPriorityTier::Immediate;
            iso.expected_spread_reduction = 0.35;
            iso.reason = std::string("Engage ") + to_string(node.actuator_kind) +
                         " isolation due to elevated hazard";
            plan.isolation_directives.push_back(std::move(iso));
        }
    }

    // 4. Tactical Firefighter Mission Assignment & SCBA Margin Guard
    std::vector<domain::ids::RoomId> ordered_rescue(
        rescue_candidate_rooms.begin(), rescue_candidate_rooms.end());
    std::vector<domain::ids::RoomId> ordered_attack(
        attack_candidate_rooms.begin(), attack_candidate_rooms.end());

    if (latest_squad_.has_value()) {
        std::vector<domain::ids::RoomId> mayday_rooms;
        for (const auto& ff : latest_squad_->firefighters) {
            if (ff.needs_rescue_rit || ff.comms.mayday_active || ff.equipment.pass_alarm_active) {
                if (ff.room_id.is_valid()) {
                    mayday_rooms.push_back(ff.room_id);
                }
            }
        }

        std::size_t mayday_idx = 0U;
        std::size_t rescue_idx = 0U;
        std::size_t attack_idx = 0U;

        for (const auto& ff : latest_squad_->firefighters) {
            DecisionMissionAssignment ma;
            ma.mission_id = next_mission_seq_++;
            ma.firefighter_id = ff.firefighter_id;
            ma.callsign = ff.callsign;

            std::uint64_t ff_node = ff.room_id.value();
            if (const auto rit = room_to_node_.find(ff.room_id); rit != room_to_node_.end()) {
                ff_node = rit->second;
            }
            ma.withdrawal_route = compute_route_locked(
                ff_node, RouteProfile::SafestMinHazard, std::nullopt, next_route_seq_);
            if (!ma.withdrawal_route.passable) {
                ma.withdrawal_route = compute_route_locked(
                    ff_node, RouteProfile::FirefighterTactical, std::nullopt, next_route_seq_);
            }
            ma.target_exit_id = ma.withdrawal_route.target_exit_id;

            const double ff_scba_rem_s = ff.air_tank.estimated_minutes_remaining * 60.0;
            const bool distressed =
                (ff.needs_rescue_rit || ff.comms.mayday_active || ff.equipment.pass_alarm_active ||
                 ff.health == FirefighterBiometricHealth::CriticalIncapacitated);
            const bool force_withdraw =
                (ff.recall_recommended ||
                 ff_scba_rem_s <
                     (ma.withdrawal_route.estimated_travel_time_s +
                      config_.min_scba_withdrawal_margin_s) ||
                 ff.thermal.exposure_zone == ThermalExposureZone::FlashoverCritical ||
                 ff.thermal.exposure_zone == ThermalExposureZone::TurnoutLimitWarning);

            if (distressed) {
                ma.kind = MissionOrderKind::TacticalWithdraw;
                ma.status = MissionOrderStatus::AbortedSafetyOverride;
                ma.priority = TacticalPriorityTier::CriticalLifeSafety;
                ma.assigned_route = ma.withdrawal_route;
                ma.target_room_id = ff.room_id;
                ma.estimated_scba_margin_s =
                    ff_scba_rem_s -
                    ma.withdrawal_route.estimated_travel_time_s;
                ma.rationale = "MAYDAY/PASS emergency self-extrication override; RIT alerted";
            } else if (force_withdraw) {
                ma.kind = MissionOrderKind::TacticalWithdraw;
                ma.status = MissionOrderStatus::AbortedSafetyOverride;
                ma.priority = TacticalPriorityTier::Immediate;
                ma.assigned_route = ma.withdrawal_route;
                ma.target_room_id = ff.room_id;
                ma.estimated_scba_margin_s =
                    ff_scba_rem_s -
                    ma.withdrawal_route.estimated_travel_time_s;
                ma.rationale = "SCBA reserve or thermal turnout limit reached; withdraw immediately";
            } else if (mayday_idx < mayday_rooms.size()) {
                const auto tgt_room = mayday_rooms[mayday_idx++];
                const std::uint64_t tgt_node =
                    room_to_node_.count(tgt_room) > 0U ? room_to_node_.at(tgt_room) : tgt_room.value();
                ma.kind = MissionOrderKind::RapidInterventionMayday;
                ma.status = MissionOrderStatus::Assigned;
                ma.priority = TacticalPriorityTier::CriticalLifeSafety;
                ma.target_room_id = tgt_room;
                ma.assigned_route = compute_route_locked(
                    ff_node, RouteProfile::FirefighterTactical, tgt_node, next_route_seq_);
                ma.estimated_scba_margin_s =
                    ff_scba_rem_s -
                    (ma.assigned_route.estimated_travel_time_s * 2.0);
                ma.rationale = "RIT rapid intervention toward downed firefighter location";
            } else if (rescue_idx < ordered_rescue.size()) {
                const auto tgt_room = ordered_rescue[rescue_idx++];
                const std::uint64_t tgt_node =
                    room_to_node_.count(tgt_room) > 0U ? room_to_node_.at(tgt_room) : tgt_room.value();
                ma.kind = MissionOrderKind::VulnerableEvacuationAssist;
                ma.status = MissionOrderStatus::Assigned;
                ma.priority = TacticalPriorityTier::CriticalLifeSafety;
                ma.target_room_id = tgt_room;
                ma.assigned_route = compute_route_locked(
                    ff_node, RouteProfile::FirefighterTactical, tgt_node, next_route_seq_);
                ma.estimated_scba_margin_s =
                    ff_scba_rem_s -
                    (ma.assigned_route.estimated_travel_time_s +
                     ma.withdrawal_route.estimated_travel_time_s);
                ma.rationale = "Assisted evacuation / rescue for stalled or vulnerable occupants";
            } else if (attack_idx < ordered_attack.size()) {
                const auto tgt_room = ordered_attack[attack_idx++];
                const std::uint64_t tgt_node =
                    room_to_node_.count(tgt_room) > 0U ? room_to_node_.at(tgt_room) : tgt_room.value();
                ma.kind = MissionOrderKind::InteriorFireAttack;
                ma.status = MissionOrderStatus::Assigned;
                ma.priority = TacticalPriorityTier::Immediate;
                ma.target_room_id = tgt_room;
                ma.assigned_route = compute_route_locked(
                    ff_node, RouteProfile::FirefighterTactical, tgt_node, next_route_seq_);
                ma.estimated_scba_margin_s =
                    ff_scba_rem_s -
                    (ma.assigned_route.estimated_travel_time_s +
                     ma.withdrawal_route.estimated_travel_time_s);
                ma.rationale = "Interior nozzle attack on high heat/smoke compartment";
            } else {
                ma.kind = !plan.isolation_directives.empty() ? MissionOrderKind::ContainmentIsolation
                                                             : MissionOrderKind::StagingStandby;
                ma.status = MissionOrderStatus::Proposed;
                ma.priority = TacticalPriorityTier::Monitor;
                ma.target_room_id = ff.room_id;
                ma.assigned_route = ma.withdrawal_route;
                ma.estimated_scba_margin_s = ff_scba_rem_s;
                ma.rationale = !plan.isolation_directives.empty()
                                   ? "Verify containment / fire barrier isolation"
                                   : "Hold tactical reserve / staging readiness";
            }

            plan.mission_assignments.push_back(std::move(ma));
        }
    }

    // 5. Dynamic Replanning Detection against Previous Plan
    std::vector<domain::ids::RoomId> changed_rooms;
    std::vector<domain::ids::FirefighterId> changed_ffs;
    if (latest_plan_.has_value()) {
        for (const auto& prev_ev : latest_plan_->evacuation_plan) {
            if (prev_ev.safe_route.passable) {
                const auto* cur_safe = plan.find_safe_route(prev_ev.room_id);
                if (cur_safe == nullptr || !cur_safe->passable) {
                    plan.replan_triggered = true;
                    plan.replan_reasons.push_back(ReplanTriggerReason::BlockedRouteDetected);
                    changed_rooms.push_back(prev_ev.room_id);
                    break;
                }
                if (cur_safe->waypoint_nodes != prev_ev.safe_route.waypoint_nodes) {
                    plan.replan_triggered = true;
                    plan.replan_reasons.push_back(ReplanTriggerReason::FireSpreadAccelerated);
                    changed_rooms.push_back(prev_ev.room_id);
                    break;
                }
            }
        }
        for (const auto& cur_ev : plan.evacuation_plan) {
            if (cur_ev.trapped_count > 0U) {
                bool prev_trapped = false;
                for (const auto& pev : latest_plan_->evacuation_plan) {
                    if (pev.room_id == cur_ev.room_id && pev.trapped_count > 0U) {
                        prev_trapped = true;
                        break;
                    }
                }
                if (!prev_trapped) {
                    plan.replan_triggered = true;
                    plan.replan_reasons.push_back(ReplanTriggerReason::OccupantStalledOrTrapped);
                    changed_rooms.push_back(cur_ev.room_id);
                }
            }
        }
        for (const auto& cur_m : plan.mission_assignments) {
            if (cur_m.status == MissionOrderStatus::AbortedSafetyOverride) {
                const auto* prev_m = latest_plan_->find_mission_for(cur_m.firefighter_id);
                if (prev_m == nullptr ||
                    prev_m->status != MissionOrderStatus::AbortedSafetyOverride) {
                    plan.replan_triggered = true;
                    plan.replan_reasons.push_back(ReplanTriggerReason::FirefighterMaydayOrLowAir);
                    changed_ffs.push_back(cur_m.firefighter_id);
                }
            }
        }
        if (static_cast<int>(plan.overall_threat) >
            static_cast<int>(latest_plan_->overall_threat)) {
            plan.replan_triggered = true;
            plan.replan_reasons.push_back(ReplanTriggerReason::RiskEscalation);
        }
    } else if (force_replan) {
        plan.replan_triggered = true;
        plan.replan_reasons.push_back(explicit_reason);
    }

    if (force_replan && latest_plan_.has_value() && !plan.replan_triggered) {
        plan.replan_triggered = true;
        plan.replan_reasons.push_back(explicit_reason);
    }

    if (plan.replan_triggered) {
        const std::uint64_t prev_rev = current_revision_;
        ++current_revision_;
        plan.plan_revision = current_revision_;
        for (auto& m : plan.mission_assignments) {
            if (std::find(changed_ffs.begin(), changed_ffs.end(), m.firefighter_id) !=
                changed_ffs.end()) {
                m.replanned = true;
                if (m.status == MissionOrderStatus::Assigned) {
                    m.status = MissionOrderStatus::Replanned;
                }
            }
        }
        ReplanEvent ev;
        ev.replan_sequence = next_replan_seq_++;
        ev.triggered_at = t0;
        ev.reason = plan.replan_reasons.front();
        ev.previous_plan_revision = prev_rev;
        ev.new_plan_revision = current_revision_;
        ev.affected_rooms = std::move(changed_rooms);
        ev.affected_firefighters = std::move(changed_ffs);
        ev.summary = std::string("Dynamic replan rev ") + std::to_string(current_revision_) +
                     " triggered by " + to_string(ev.reason);
        replan_history_.push_back(std::move(ev));
        if (replan_history_.size() > config_.max_replan_history) {
            replan_history_.erase(replan_history_.begin());
        }
    }
    plan.replan_history = replan_history_;

    std::ostringstream ss;
    ss << "threat=" << to_string(plan.overall_threat)
       << ", rev=" << plan.plan_revision
       << ", safe_routes=" << plan.safe_routes.size()
       << ", blocked=" << plan.blocked_routes.size()
       << ", evac_items=" << plan.evacuation_plan.size()
       << ", isolations=" << plan.isolation_directives.size()
       << ", missions=" << plan.mission_assignments.size();
    plan.summary = ss.str();

    latest_plan_ = plan;

    const auto t1 = current_timestamp();
    const std::uint64_t dt_ns = (t1.nanoseconds() > t0.nanoseconds())
                                    ? static_cast<std::uint64_t>(t1.nanoseconds() - t0.nanoseconds())
                                    : 1ULL;
    record_metrics(dt_ns,
                   plan.best_routes.size() + plan.safe_routes.size(),
                   plan.blocked_routes.size(),
                   plan.isolation_directives.size(),
                   plan.mission_assignments.size(),
                   plan.replan_triggered);

    return plan;
}

std::optional<BuildingDecisionPlan> AiDecisionEngine::latest_plan() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return latest_plan_;
}

std::uint64_t AiDecisionEngine::register_sink(IAiDecisionSink* sink) {
    if (sink == nullptr) {
        return 0U;
    }
    std::lock_guard<std::mutex> lock(mutex_);
    const std::uint64_t id = next_sink_id_++;
    SinkEntry e;
    e.id = id;
    e.external_sink = sink;
    sinks_.push_back(std::move(e));
    return id;
}

ScopedAiDecisionSink AiDecisionEngine::register_sink_scoped(IAiDecisionSink* sink) {
    return ScopedAiDecisionSink{this, register_sink(sink)};
}

ScopedAiDecisionSink AiDecisionEngine::register_sink_fn(
    std::string name,
    std::function<core::Status(const BuildingDecisionPlan&)> callback) {
    std::lock_guard<std::mutex> lock(mutex_);
    const std::uint64_t id = next_sink_id_++;
    SinkEntry e;
    e.id = id;
    e.owned_sink = std::make_shared<FnAiDecisionSink>(std::move(name), std::move(callback));
    sinks_.push_back(std::move(e));
    return ScopedAiDecisionSink{this, id};
}

void AiDecisionEngine::unregister_sink(std::uint64_t sink_id) noexcept {
    std::lock_guard<std::mutex> lock(mutex_);
    sinks_.erase(std::remove_if(sinks_.begin(), sinks_.end(),
                                [sink_id](const SinkEntry& e) { return e.id == sink_id; }),
                 sinks_.end());
}

void AiDecisionEngine::notify_sinks(const BuildingDecisionPlan& plan) {
    std::vector<IAiDecisionSink*> raw_targets;
    std::vector<std::shared_ptr<IAiDecisionSink>> owned_targets;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        raw_targets.reserve(sinks_.size());
        owned_targets.reserve(sinks_.size());
        for (const auto& s : sinks_) {
            if (!s.active) {
                continue;
            }
            if (s.external_sink != nullptr) {
                raw_targets.push_back(s.external_sink);
            } else if (s.owned_sink != nullptr) {
                owned_targets.push_back(s.owned_sink);
            }
        }
    }
    for (auto* sink : raw_targets) {
        (void)sink->on_decision_plan_updated(plan);
        sinks_notified_.fetch_add(1U, std::memory_order_relaxed);
    }
    for (const auto& sink : owned_targets) {
        (void)sink->on_decision_plan_updated(plan);
        sinks_notified_.fetch_add(1U, std::memory_order_relaxed);
    }
}

void AiDecisionEngine::record_metrics(std::uint64_t ns,
                                      std::size_t routes,
                                      std::size_t blocked,
                                      std::size_t isolations,
                                      std::size_t missions,
                                      bool replanned) noexcept {
    plans_generated_.fetch_add(1U, std::memory_order_relaxed);
    routes_computed_.fetch_add(static_cast<std::uint64_t>(routes), std::memory_order_relaxed);
    blocked_edges_detected_.fetch_add(
        static_cast<std::uint64_t>(blocked), std::memory_order_relaxed);
    isolation_directives_issued_.fetch_add(
        static_cast<std::uint64_t>(isolations), std::memory_order_relaxed);
    missions_assigned_.fetch_add(static_cast<std::uint64_t>(missions), std::memory_order_relaxed);
    if (replanned) {
        replans_triggered_.fetch_add(1U, std::memory_order_relaxed);
    }
    total_latency_ns_.fetch_add(ns, std::memory_order_relaxed);

    std::uint64_t cur_min = min_latency_ns_.load(std::memory_order_relaxed);
    while ((cur_min == 0U || ns < cur_min) &&
           !min_latency_ns_.compare_exchange_weak(
               cur_min, ns, std::memory_order_relaxed, std::memory_order_relaxed)) {
    }
    std::uint64_t cur_max = max_latency_ns_.load(std::memory_order_relaxed);
    while (ns > cur_max &&
           !max_latency_ns_.compare_exchange_weak(
               cur_max, ns, std::memory_order_relaxed, std::memory_order_relaxed)) {
    }
}

void AiDecisionEngine::set_config(AiDecisionEngineConfig config) {
    std::lock_guard<std::mutex> lock(mutex_);
    config_ = std::move(config);
}

AiDecisionEngineConfig AiDecisionEngine::config() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return config_;
}

AiDecisionEngineMetrics AiDecisionEngine::metrics() const noexcept {
    AiDecisionEngineMetrics m;
    m.plans_generated = plans_generated_.load(std::memory_order_relaxed);
    m.routes_computed = routes_computed_.load(std::memory_order_relaxed);
    m.blocked_edges_detected = blocked_edges_detected_.load(std::memory_order_relaxed);
    m.isolation_directives_issued =
        isolation_directives_issued_.load(std::memory_order_relaxed);
    m.missions_assigned = missions_assigned_.load(std::memory_order_relaxed);
    m.replans_triggered = replans_triggered_.load(std::memory_order_relaxed);
    m.sinks_notified = sinks_notified_.load(std::memory_order_relaxed);
    m.min_latency_ns = min_latency_ns_.load(std::memory_order_relaxed);
    m.max_latency_ns = max_latency_ns_.load(std::memory_order_relaxed);
    m.total_latency_ns = total_latency_ns_.load(std::memory_order_relaxed);
    return m;
}

} // namespace firevision::sensors
