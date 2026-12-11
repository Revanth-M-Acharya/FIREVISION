#include "firevision/sensors/ai_decision_types.hpp"

#include <cmath>
#include <cstring>
#include <sstream>

namespace firevision::sensors {

namespace {

bool approx_equal(double a, double b) noexcept {
    return std::fabs(a - b) <= 1e-9;
}

template <typename T>
void copy_vector_bounded(std::vector<T>& dst, const std::vector<T>& src) {
    dst.clear();
    dst.reserve(src.size());
    for (const auto& item : src) {
        dst.push_back(item);
    }
}

void write_u8(std::vector<std::uint8_t>& out, std::uint8_t v) { out.push_back(v); }

void write_u32(std::vector<std::uint8_t>& out, std::uint32_t v) {
    for (int s = 24; s >= 0; s -= 8) {
        out.push_back(static_cast<std::uint8_t>((v >> static_cast<unsigned>(s)) & 0xFFU));
    }
}

void write_u64(std::vector<std::uint8_t>& out, std::uint64_t v) {
    for (int s = 56; s >= 0; s -= 8) {
        out.push_back(static_cast<std::uint8_t>((v >> static_cast<unsigned>(s)) & 0xFFU));
    }
}

void write_f64(std::vector<std::uint8_t>& out, double v) {
    std::uint64_t bits = 0U;
    std::memcpy(&bits, &v, sizeof(bits));
    write_u64(out, bits);
}

void write_str(std::vector<std::uint8_t>& out, const std::string& s) {
    const std::uint32_t len = static_cast<std::uint32_t>(s.size());
    write_u32(out, len);
    for (const char ch : s) {
        out.push_back(static_cast<std::uint8_t>(ch));
    }
}

class ByteReader {
public:
    explicit ByteReader(const std::vector<std::uint8_t>& buf) : buf_(buf) {}

    [[nodiscard]] bool read_u8(std::uint8_t& v) noexcept {
        if (pos_ + 1U > buf_.size()) {
            return false;
        }
        v = buf_[pos_++];
        return true;
    }

    [[nodiscard]] bool read_u32(std::uint32_t& v) noexcept {
        if (pos_ + 4U > buf_.size()) {
            return false;
        }
        v = 0U;
        for (int i = 0; i < 4; ++i) {
            v = (v << 8U) | static_cast<std::uint32_t>(buf_[pos_++]);
        }
        return true;
    }

    [[nodiscard]] bool read_u64(std::uint64_t& v) noexcept {
        if (pos_ + 8U > buf_.size()) {
            return false;
        }
        v = 0U;
        for (int i = 0; i < 8; ++i) {
            v = (v << 8U) | static_cast<std::uint64_t>(buf_[pos_++]);
        }
        return true;
    }

    [[nodiscard]] bool read_f64(double& v) noexcept {
        std::uint64_t bits = 0U;
        if (!read_u64(bits)) {
            return false;
        }
        std::memcpy(&v, &bits, sizeof(v));
        return true;
    }

    [[nodiscard]] bool read_str(std::string& s) {
        std::uint32_t len = 0U;
        if (!read_u32(len) || len > 65536U || pos_ + len > buf_.size()) {
            return false;
        }
        s.assign(reinterpret_cast<const char*>(buf_.data() + pos_), len);
        pos_ += len;
        return true;
    }

    [[nodiscard]] std::size_t pos() const noexcept { return pos_; }

private:
    const std::vector<std::uint8_t>& buf_;
    std::size_t pos_{0U};
};

std::uint64_t fnv1a_64(const std::uint8_t* data, std::size_t len) noexcept {
    std::uint64_t h = 14695981039346656037ULL;
    for (std::size_t i = 0U; i < len; ++i) {
        h ^= static_cast<std::uint64_t>(data[i]);
        h *= 1099511628211ULL;
    }
    return h;
}

void write_route(std::vector<std::uint8_t>& out, const RouteRecommendation& r) {
    write_u64(out, r.route_id);
    write_u64(out, r.source_node_id);
    write_u64(out, r.source_room_id.value());
    write_u64(out, r.target_node_id);
    write_u64(out, r.target_exit_id.value());
    write_u8(out, static_cast<std::uint8_t>(r.profile));
    write_u8(out, static_cast<std::uint8_t>(r.status));
    write_u8(out, r.passable ? 1U : 0U);
    write_u32(out, static_cast<std::uint32_t>(r.waypoint_nodes.size()));
    for (std::uint64_t nid : r.waypoint_nodes) {
        write_u64(out, nid);
    }
    write_u32(out, static_cast<std::uint32_t>(r.waypoint_rooms.size()));
    for (const auto& rid : r.waypoint_rooms) {
        write_u64(out, rid.value());
    }
    write_u32(out, static_cast<std::uint32_t>(r.steps.size()));
    for (const auto& st : r.steps) {
        write_u64(out, st.node_id);
        write_u64(out, st.room_id.value());
        write_u64(out, st.edge_id);
        write_f64(out, st.distance_m);
        write_f64(out, st.exposure_risk);
        write_f64(out, st.predicted_fire_arrival_s);
    }
    write_f64(out, r.total_distance_m);
    write_f64(out, r.estimated_travel_time_s);
    write_f64(out, r.max_segment_hazard);
    write_f64(out, r.cumulative_exposure_risk);
    write_f64(out, r.min_fire_margin_s);
    write_str(out, r.rationale);
}

bool read_route(ByteReader& rd, RouteRecommendation& r) {
    std::uint64_t sroom = 0U;
    std::uint64_t texit = 0U;
    std::uint8_t prof = 0U;
    std::uint8_t st = 0U;
    std::uint8_t pass = 0U;
    if (!rd.read_u64(r.route_id) || !rd.read_u64(r.source_node_id) || !rd.read_u64(sroom) ||
        !rd.read_u64(r.target_node_id) || !rd.read_u64(texit) || !rd.read_u8(prof) ||
        !rd.read_u8(st) || !rd.read_u8(pass)) {
        return false;
    }
    r.source_room_id = domain::ids::RoomId{sroom};
    r.target_exit_id = domain::ids::ExitId{texit};
    r.profile = static_cast<RouteProfile>(prof);
    r.status = static_cast<RouteEvaluationStatus>(st);
    r.passable = (pass != 0U);

    std::uint32_t wn = 0U;
    if (!rd.read_u32(wn) || wn > 4096U) {
        return false;
    }
    r.waypoint_nodes.resize(wn);
    for (std::uint32_t i = 0U; i < wn; ++i) {
        if (!rd.read_u64(r.waypoint_nodes[i])) {
            return false;
        }
    }

    std::uint32_t wr = 0U;
    if (!rd.read_u32(wr) || wr > 4096U) {
        return false;
    }
    r.waypoint_rooms.resize(wr);
    for (std::uint32_t i = 0U; i < wr; ++i) {
        std::uint64_t rv = 0U;
        if (!rd.read_u64(rv)) {
            return false;
        }
        r.waypoint_rooms[i] = domain::ids::RoomId{rv};
    }

    std::uint32_t sc = 0U;
    if (!rd.read_u32(sc) || sc > 4096U) {
        return false;
    }
    r.steps.resize(sc);
    for (std::uint32_t i = 0U; i < sc; ++i) {
        std::uint64_t rv = 0U;
        if (!rd.read_u64(r.steps[i].node_id) || !rd.read_u64(rv) ||
            !rd.read_u64(r.steps[i].edge_id) || !rd.read_f64(r.steps[i].distance_m) ||
            !rd.read_f64(r.steps[i].exposure_risk) ||
            !rd.read_f64(r.steps[i].predicted_fire_arrival_s)) {
            return false;
        }
        r.steps[i].room_id = domain::ids::RoomId{rv};
    }

    return rd.read_f64(r.total_distance_m) && rd.read_f64(r.estimated_travel_time_s) &&
           rd.read_f64(r.max_segment_hazard) && rd.read_f64(r.cumulative_exposure_risk) &&
           rd.read_f64(r.min_fire_margin_s) && rd.read_str(r.rationale);
}

std::string json_escape(const std::string& in) {
    std::string out;
    out.reserve(in.size() + 8U);
    for (const char c : in) {
        if (c == '"' || c == '\\') {
            out.push_back('\\');
            out.push_back(c);
        } else if (c == '\n') {
            out += "\\n";
        } else {
            out.push_back(c);
        }
    }
    return out;
}

} // namespace

bool DecisionGraphNode::operator==(const DecisionGraphNode& other) const noexcept {
    return node_id == other.node_id && room_id == other.room_id && floor_id == other.floor_id &&
           zone_id == other.zone_id && exit_id == other.exit_id && kind == other.kind &&
           position == other.position && label == other.label && is_exit == other.is_exit &&
           is_refuge == other.is_refuge && has_isolation_actuator == other.has_isolation_actuator &&
           actuator_kind == other.actuator_kind && infra_id == other.infra_id;
}

bool DecisionGraphEdge::operator==(const DecisionGraphEdge& other) const noexcept {
    return edge_id == other.edge_id && from_node == other.from_node && to_node == other.to_node &&
           via_infra_id == other.via_infra_id && kind == other.kind &&
           approx_equal(distance_m, other.distance_m) &&
           approx_equal(clear_width_m, other.clear_width_m) &&
           bidirectional == other.bidirectional && stair_transition == other.stair_transition &&
           fire_door_rated == other.fire_door_rated && manual_blocked == other.manual_blocked &&
           block_reason == other.block_reason;
}

bool RouteStep::operator==(const RouteStep& other) const noexcept {
    return node_id == other.node_id && room_id == other.room_id && edge_id == other.edge_id &&
           approx_equal(distance_m, other.distance_m) &&
           approx_equal(exposure_risk, other.exposure_risk) &&
           approx_equal(predicted_fire_arrival_s, other.predicted_fire_arrival_s);
}

RouteRecommendation::RouteRecommendation(const RouteRecommendation& other)
    : route_id(other.route_id),
      source_node_id(other.source_node_id),
      source_room_id(other.source_room_id),
      target_node_id(other.target_node_id),
      target_exit_id(other.target_exit_id),
      profile(other.profile),
      status(other.status),
      passable(other.passable),
      total_distance_m(other.total_distance_m),
      estimated_travel_time_s(other.estimated_travel_time_s),
      max_segment_hazard(other.max_segment_hazard),
      cumulative_exposure_risk(other.cumulative_exposure_risk),
      min_fire_margin_s(other.min_fire_margin_s),
      rationale(other.rationale) {
    copy_vector_bounded(waypoint_nodes, other.waypoint_nodes);
    copy_vector_bounded(waypoint_rooms, other.waypoint_rooms);
    copy_vector_bounded(steps, other.steps);
}

RouteRecommendation& RouteRecommendation::operator=(const RouteRecommendation& other) {
    if (this == &other) {
        return *this;
    }
    route_id = other.route_id;
    source_node_id = other.source_node_id;
    source_room_id = other.source_room_id;
    target_node_id = other.target_node_id;
    target_exit_id = other.target_exit_id;
    profile = other.profile;
    status = other.status;
    passable = other.passable;
    copy_vector_bounded(waypoint_nodes, other.waypoint_nodes);
    copy_vector_bounded(waypoint_rooms, other.waypoint_rooms);
    copy_vector_bounded(steps, other.steps);
    total_distance_m = other.total_distance_m;
    estimated_travel_time_s = other.estimated_travel_time_s;
    max_segment_hazard = other.max_segment_hazard;
    cumulative_exposure_risk = other.cumulative_exposure_risk;
    min_fire_margin_s = other.min_fire_margin_s;
    rationale = other.rationale;
    return *this;
}

bool RouteRecommendation::operator==(const RouteRecommendation& other) const noexcept {
    return route_id == other.route_id && source_node_id == other.source_node_id &&
           source_room_id == other.source_room_id && target_node_id == other.target_node_id &&
           target_exit_id == other.target_exit_id && profile == other.profile &&
           status == other.status && passable == other.passable &&
           waypoint_nodes == other.waypoint_nodes && waypoint_rooms == other.waypoint_rooms &&
           steps == other.steps && approx_equal(total_distance_m, other.total_distance_m) &&
           approx_equal(estimated_travel_time_s, other.estimated_travel_time_s) &&
           approx_equal(max_segment_hazard, other.max_segment_hazard) &&
           approx_equal(cumulative_exposure_risk, other.cumulative_exposure_risk) &&
           approx_equal(min_fire_margin_s, other.min_fire_margin_s) &&
           rationale == other.rationale;
}

bool BlockedRouteReport::operator==(const BlockedRouteReport& other) const noexcept {
    return edge_id == other.edge_id && from_node == other.from_node && to_node == other.to_node &&
           from_room_id == other.from_room_id && to_room_id == other.to_room_id &&
           via_infra_id == other.via_infra_id && block_cause == other.block_cause &&
           approx_equal(hazard_score, other.hazard_score) &&
           predicted_fire_arrival_s == other.predicted_fire_arrival_s &&
           reopen_unlikely == other.reopen_unlikely && summary == other.summary;
}

EvacuationPlanItem::EvacuationPlanItem(const EvacuationPlanItem& other)
    : room_id(other.room_id),
      floor_id(other.floor_id),
      zone_id(other.zone_id),
      occupant_count(other.occupant_count),
      vulnerable_count(other.vulnerable_count),
      trapped_count(other.trapped_count),
      recommended_exit_id(other.recommended_exit_id),
      best_route(other.best_route),
      safe_route(other.safe_route),
      requires_assisted_rescue(other.requires_assisted_rescue),
      urgency_score(other.urgency_score),
      directive_text(other.directive_text) {}

EvacuationPlanItem& EvacuationPlanItem::operator=(const EvacuationPlanItem& other) {
    if (this == &other) {
        return *this;
    }
    room_id = other.room_id;
    floor_id = other.floor_id;
    zone_id = other.zone_id;
    occupant_count = other.occupant_count;
    vulnerable_count = other.vulnerable_count;
    trapped_count = other.trapped_count;
    recommended_exit_id = other.recommended_exit_id;
    best_route = other.best_route;
    safe_route = other.safe_route;
    requires_assisted_rescue = other.requires_assisted_rescue;
    urgency_score = other.urgency_score;
    directive_text = other.directive_text;
    return *this;
}

bool EvacuationPlanItem::operator==(const EvacuationPlanItem& other) const noexcept {
    return room_id == other.room_id && floor_id == other.floor_id && zone_id == other.zone_id &&
           occupant_count == other.occupant_count && vulnerable_count == other.vulnerable_count &&
           trapped_count == other.trapped_count &&
           recommended_exit_id == other.recommended_exit_id && best_route == other.best_route &&
           safe_route == other.safe_route &&
           requires_assisted_rescue == other.requires_assisted_rescue &&
           approx_equal(urgency_score, other.urgency_score) &&
           directive_text == other.directive_text;
}

bool IsolationDirective::operator==(const IsolationDirective& other) const noexcept {
    return directive_id == other.directive_id && actuator_kind == other.actuator_kind &&
           target_room_id == other.target_room_id && target_zone_id == other.target_zone_id &&
           target_infra_id == other.target_infra_id && edge_id == other.edge_id &&
           isolate_now == other.isolate_now && priority == other.priority &&
           approx_equal(expected_spread_reduction, other.expected_spread_reduction) &&
           reason == other.reason;
}

ReplanEvent::ReplanEvent(const ReplanEvent& other)
    : replan_sequence(other.replan_sequence),
      triggered_at(other.triggered_at),
      reason(other.reason),
      previous_plan_revision(other.previous_plan_revision),
      new_plan_revision(other.new_plan_revision),
      summary(other.summary) {
    copy_vector_bounded(affected_rooms, other.affected_rooms);
    copy_vector_bounded(affected_firefighters, other.affected_firefighters);
}

ReplanEvent& ReplanEvent::operator=(const ReplanEvent& other) {
    if (this == &other) {
        return *this;
    }
    replan_sequence = other.replan_sequence;
    triggered_at = other.triggered_at;
    reason = other.reason;
    previous_plan_revision = other.previous_plan_revision;
    new_plan_revision = other.new_plan_revision;
    copy_vector_bounded(affected_rooms, other.affected_rooms);
    copy_vector_bounded(affected_firefighters, other.affected_firefighters);
    summary = other.summary;
    return *this;
}

bool ReplanEvent::operator==(const ReplanEvent& other) const noexcept {
    return replan_sequence == other.replan_sequence && triggered_at == other.triggered_at &&
           reason == other.reason && previous_plan_revision == other.previous_plan_revision &&
           new_plan_revision == other.new_plan_revision && affected_rooms == other.affected_rooms &&
           affected_firefighters == other.affected_firefighters && summary == other.summary;
}

DecisionMissionAssignment::DecisionMissionAssignment(const DecisionMissionAssignment& other)
    : mission_id(other.mission_id),
      firefighter_id(other.firefighter_id),
      callsign(other.callsign),
      kind(other.kind),
      status(other.status),
      priority(other.priority),
      target_room_id(other.target_room_id),
      target_exit_id(other.target_exit_id),
      assigned_route(other.assigned_route),
      withdrawal_route(other.withdrawal_route),
      estimated_scba_margin_s(other.estimated_scba_margin_s),
      replanned(other.replanned),
      rationale(other.rationale) {}

DecisionMissionAssignment& DecisionMissionAssignment::operator=(
    const DecisionMissionAssignment& other) {
    if (this == &other) {
        return *this;
    }
    mission_id = other.mission_id;
    firefighter_id = other.firefighter_id;
    callsign = other.callsign;
    kind = other.kind;
    status = other.status;
    priority = other.priority;
    target_room_id = other.target_room_id;
    target_exit_id = other.target_exit_id;
    assigned_route = other.assigned_route;
    withdrawal_route = other.withdrawal_route;
    estimated_scba_margin_s = other.estimated_scba_margin_s;
    replanned = other.replanned;
    rationale = other.rationale;
    return *this;
}

bool DecisionMissionAssignment::operator==(const DecisionMissionAssignment& other) const noexcept {
    return mission_id == other.mission_id && firefighter_id == other.firefighter_id &&
           callsign == other.callsign && kind == other.kind && status == other.status &&
           priority == other.priority && target_room_id == other.target_room_id &&
           target_exit_id == other.target_exit_id && assigned_route == other.assigned_route &&
           withdrawal_route == other.withdrawal_route &&
           approx_equal(estimated_scba_margin_s, other.estimated_scba_margin_s) &&
           replanned == other.replanned && rationale == other.rationale;
}

BuildingDecisionPlan::BuildingDecisionPlan(const BuildingDecisionPlan& other)
    : building_id(other.building_id),
      generated_at(other.generated_at),
      plan_sequence(other.plan_sequence),
      plan_revision(other.plan_revision),
      overall_threat(other.overall_threat),
      replan_triggered(other.replan_triggered),
      summary(other.summary) {
    copy_vector_bounded(replan_reasons, other.replan_reasons);
    copy_vector_bounded(best_routes, other.best_routes);
    copy_vector_bounded(safe_routes, other.safe_routes);
    copy_vector_bounded(blocked_routes, other.blocked_routes);
    copy_vector_bounded(evacuation_plan, other.evacuation_plan);
    copy_vector_bounded(isolation_directives, other.isolation_directives);
    copy_vector_bounded(resource_allocations, other.resource_allocations);
    copy_vector_bounded(unmet_shortfalls, other.unmet_shortfalls);
    copy_vector_bounded(mission_assignments, other.mission_assignments);
    copy_vector_bounded(replan_history, other.replan_history);
}

BuildingDecisionPlan& BuildingDecisionPlan::operator=(const BuildingDecisionPlan& other) {
    if (this == &other) {
        return *this;
    }
    building_id = other.building_id;
    generated_at = other.generated_at;
    plan_sequence = other.plan_sequence;
    plan_revision = other.plan_revision;
    overall_threat = other.overall_threat;
    replan_triggered = other.replan_triggered;
    copy_vector_bounded(replan_reasons, other.replan_reasons);
    copy_vector_bounded(best_routes, other.best_routes);
    copy_vector_bounded(safe_routes, other.safe_routes);
    copy_vector_bounded(blocked_routes, other.blocked_routes);
    copy_vector_bounded(evacuation_plan, other.evacuation_plan);
    copy_vector_bounded(isolation_directives, other.isolation_directives);
    copy_vector_bounded(resource_allocations, other.resource_allocations);
    copy_vector_bounded(unmet_shortfalls, other.unmet_shortfalls);
    copy_vector_bounded(mission_assignments, other.mission_assignments);
    copy_vector_bounded(replan_history, other.replan_history);
    summary = other.summary;
    return *this;
}

const RouteRecommendation* BuildingDecisionPlan::find_safe_route(
    domain::ids::RoomId source_room_id) const noexcept {
    for (const auto& r : safe_routes) {
        if (r.source_room_id == source_room_id) {
            return &r;
        }
    }
    return nullptr;
}

const DecisionMissionAssignment* BuildingDecisionPlan::find_mission_for(
    domain::ids::FirefighterId firefighter_id) const noexcept {
    for (const auto& m : mission_assignments) {
        if (m.firefighter_id == firefighter_id) {
            return &m;
        }
    }
    return nullptr;
}

bool BuildingDecisionPlan::operator==(const BuildingDecisionPlan& other) const noexcept {
    return building_id == other.building_id && generated_at == other.generated_at &&
           plan_sequence == other.plan_sequence && plan_revision == other.plan_revision &&
           overall_threat == other.overall_threat && replan_triggered == other.replan_triggered &&
           replan_reasons == other.replan_reasons && best_routes == other.best_routes &&
           safe_routes == other.safe_routes && blocked_routes == other.blocked_routes &&
           evacuation_plan == other.evacuation_plan &&
           isolation_directives == other.isolation_directives &&
           resource_allocations == other.resource_allocations &&
           unmet_shortfalls == other.unmet_shortfalls &&
           mission_assignments == other.mission_assignments &&
           replan_history == other.replan_history && summary == other.summary;
}

std::vector<std::uint8_t> AiDecisionBinaryCodec::serialize_plan(
    const BuildingDecisionPlan& plan) {
    std::vector<std::uint8_t> out;
    out.reserve(4096U);

    write_u32(out, kAiDecisionMagic);
    write_u8(out, static_cast<std::uint8_t>(kAiDecisionContractVersion.major));
    write_u8(out, static_cast<std::uint8_t>(kAiDecisionContractVersion.minor));

    write_u64(out, plan.building_id.value());
    write_u64(out, plan.generated_at.nanoseconds());
    write_u8(out, static_cast<std::uint8_t>(plan.generated_at.domain()));
    write_u64(out, plan.plan_sequence);
    write_u64(out, plan.plan_revision);
    write_u8(out, static_cast<std::uint8_t>(plan.overall_threat));
    write_u8(out, plan.replan_triggered ? 1U : 0U);

    write_u32(out, static_cast<std::uint32_t>(plan.replan_reasons.size()));
    for (auto rr : plan.replan_reasons) {
        write_u8(out, static_cast<std::uint8_t>(rr));
    }

    write_u32(out, static_cast<std::uint32_t>(plan.best_routes.size()));
    for (const auto& r : plan.best_routes) {
        write_route(out, r);
    }

    write_u32(out, static_cast<std::uint32_t>(plan.safe_routes.size()));
    for (const auto& r : plan.safe_routes) {
        write_route(out, r);
    }

    write_u32(out, static_cast<std::uint32_t>(plan.blocked_routes.size()));
    for (const auto& b : plan.blocked_routes) {
        write_u64(out, b.edge_id);
        write_u64(out, b.from_node);
        write_u64(out, b.to_node);
        write_u64(out, b.from_room_id.value());
        write_u64(out, b.to_room_id.value());
        write_u64(out, b.via_infra_id);
        write_u8(out, static_cast<std::uint8_t>(b.block_cause));
        write_f64(out, b.hazard_score);
        write_u8(out, b.predicted_fire_arrival_s.has_value() ? 1U : 0U);
        write_f64(out, b.predicted_fire_arrival_s.value_or(0.0));
        write_u8(out, b.reopen_unlikely ? 1U : 0U);
        write_str(out, b.summary);
    }

    write_u32(out, static_cast<std::uint32_t>(plan.evacuation_plan.size()));
    for (const auto& ev : plan.evacuation_plan) {
        write_u64(out, ev.room_id.value());
        write_u64(out, ev.floor_id.value());
        write_u64(out, ev.zone_id.value());
        write_u32(out, ev.occupant_count);
        write_u32(out, ev.vulnerable_count);
        write_u32(out, ev.trapped_count);
        write_u64(out, ev.recommended_exit_id.value());
        write_route(out, ev.best_route);
        write_route(out, ev.safe_route);
        write_u8(out, ev.requires_assisted_rescue ? 1U : 0U);
        write_f64(out, ev.urgency_score);
        write_str(out, ev.directive_text);
    }

    write_u32(out, static_cast<std::uint32_t>(plan.isolation_directives.size()));
    for (const auto& iso : plan.isolation_directives) {
        write_u64(out, iso.directive_id);
        write_u8(out, static_cast<std::uint8_t>(iso.actuator_kind));
        write_u64(out, iso.target_room_id.value());
        write_u64(out, iso.target_zone_id.value());
        write_u64(out, iso.target_infra_id);
        write_u64(out, iso.edge_id);
        write_u8(out, iso.isolate_now ? 1U : 0U);
        write_u8(out, static_cast<std::uint8_t>(iso.priority));
        write_f64(out, iso.expected_spread_reduction);
        write_str(out, iso.reason);
    }

    write_u32(out, static_cast<std::uint32_t>(plan.resource_allocations.size()));
    for (const auto& ra : plan.resource_allocations) {
        write_u64(out, ra.allocation_id);
        write_u8(out, static_cast<std::uint8_t>(ra.resource_kind));
        write_str(out, ra.assigned_unit_label);
        write_u64(out, ra.target_floor_id.value());
        write_u64(out, ra.target_zone_id.value());
        write_u64(out, ra.target_room_id.value());
        write_u32(out, ra.units_allocated);
        write_u8(out, static_cast<std::uint8_t>(ra.priority));
        write_str(out, ra.mission_summary);
    }

    write_u32(out, static_cast<std::uint32_t>(plan.unmet_shortfalls.size()));
    for (const auto& req : plan.unmet_shortfalls) {
        write_u8(out, static_cast<std::uint8_t>(req.kind));
        write_u32(out, req.units_needed);
        write_u64(out, req.target_floor_id.value());
        write_u64(out, req.target_zone_id.value());
        write_u64(out, req.target_room_id.value());
        write_u8(out, static_cast<std::uint8_t>(req.priority));
        write_str(out, req.rationale);
    }

    write_u32(out, static_cast<std::uint32_t>(plan.mission_assignments.size()));
    for (const auto& m : plan.mission_assignments) {
        write_u64(out, m.mission_id);
        write_u64(out, m.firefighter_id.value());
        write_str(out, m.callsign);
        write_u8(out, static_cast<std::uint8_t>(m.kind));
        write_u8(out, static_cast<std::uint8_t>(m.status));
        write_u8(out, static_cast<std::uint8_t>(m.priority));
        write_u64(out, m.target_room_id.value());
        write_u64(out, m.target_exit_id.value());
        write_route(out, m.assigned_route);
        write_route(out, m.withdrawal_route);
        write_f64(out, m.estimated_scba_margin_s);
        write_u8(out, m.replanned ? 1U : 0U);
        write_str(out, m.rationale);
    }

    write_u32(out, static_cast<std::uint32_t>(plan.replan_history.size()));
    for (const auto& rp : plan.replan_history) {
        write_u64(out, rp.replan_sequence);
        write_u64(out, rp.triggered_at.nanoseconds());
        write_u8(out, static_cast<std::uint8_t>(rp.triggered_at.domain()));
        write_u8(out, static_cast<std::uint8_t>(rp.reason));
        write_u64(out, rp.previous_plan_revision);
        write_u64(out, rp.new_plan_revision);
        write_u32(out, static_cast<std::uint32_t>(rp.affected_rooms.size()));
        for (const auto& rid : rp.affected_rooms) {
            write_u64(out, rid.value());
        }
        write_u32(out, static_cast<std::uint32_t>(rp.affected_firefighters.size()));
        for (const auto& fid : rp.affected_firefighters) {
            write_u64(out, fid.value());
        }
        write_str(out, rp.summary);
    }

    write_str(out, plan.summary);

    const std::uint64_t cksum = fnv1a_64(out.data(), out.size());
    write_u64(out, cksum);
    return out;
}

core::Result<BuildingDecisionPlan> AiDecisionBinaryCodec::deserialize_plan(
    const std::vector<std::uint8_t>& bytes) {
    if (bytes.size() < 16U) {
        return core::Status::failure(core::ErrorCode::InvalidArgument, "AI decision buffer too short");
    }
    const std::size_t payload_end = bytes.size() - 8U;
    std::uint64_t expected_ck = 0U;
    for (std::size_t i = payload_end; i < bytes.size(); ++i) {
        expected_ck = (expected_ck << 8U) | static_cast<std::uint64_t>(bytes[i]);
    }
    if (fnv1a_64(bytes.data(), payload_end) != expected_ck) {
        return core::Status::failure(core::ErrorCode::InvalidArgument, "AI decision checksum mismatch");
    }

    ByteReader rd(bytes);
    std::uint32_t magic = 0U;
    std::uint8_t maj = 0U;
    std::uint8_t minv = 0U;
    if (!rd.read_u32(magic) || magic != kAiDecisionMagic || !rd.read_u8(maj) ||
        !rd.read_u8(minv)) {
        return core::Status::failure(core::ErrorCode::InvalidArgument, "Invalid AI decision codec header");
    }

    BuildingDecisionPlan plan;
    std::uint64_t bid = 0U;
    std::uint64_t ts_ns = 0U;
    std::uint8_t ts_dom = 0U;
    std::uint8_t tl = 0U;
    std::uint8_t rt = 0U;
    if (!rd.read_u64(bid) || !rd.read_u64(ts_ns) || !rd.read_u8(ts_dom) ||
        !rd.read_u64(plan.plan_sequence) || !rd.read_u64(plan.plan_revision) ||
        !rd.read_u8(tl) || !rd.read_u8(rt)) {
        return core::Status::failure(core::ErrorCode::InvalidArgument, "Truncated AI decision metadata");
    }
    plan.building_id = domain::ids::BuildingId{bid};
    plan.generated_at = time::Timestamp{ts_ns, static_cast<time::ClockDomain>(ts_dom)};
    plan.overall_threat = static_cast<ThreatLevel>(tl);
    plan.replan_triggered = (rt != 0U);

    std::uint32_t rr_cnt = 0U;
    if (!rd.read_u32(rr_cnt) || rr_cnt > 128U) {
        return core::Status::failure(core::ErrorCode::InvalidArgument, "Invalid replan reasons count");
    }
    plan.replan_reasons.resize(rr_cnt);
    for (std::uint32_t i = 0U; i < rr_cnt; ++i) {
        std::uint8_t v = 0U;
        if (!rd.read_u8(v)) {
            return core::Status::failure(core::ErrorCode::InvalidArgument, "Truncated replan reason");
        }
        plan.replan_reasons[i] = static_cast<ReplanTriggerReason>(v);
    }

    auto read_routes = [&](std::vector<RouteRecommendation>& dst) -> bool {
        std::uint32_t n = 0U;
        if (!rd.read_u32(n) || n > 16384U) {
            return false;
        }
        dst.resize(n);
        for (std::uint32_t i = 0U; i < n; ++i) {
            if (!read_route(rd, dst[i])) {
                return false;
            }
        }
        return true;
    };

    if (!read_routes(plan.best_routes) || !read_routes(plan.safe_routes)) {
        return core::Status::failure(core::ErrorCode::InvalidArgument, "Failed to decode AI decision routes");
    }

    std::uint32_t bc = 0U;
    if (!rd.read_u32(bc) || bc > 32768U) {
        return core::Status::failure(core::ErrorCode::InvalidArgument, "Invalid blocked routes count");
    }
    plan.blocked_routes.resize(bc);
    for (std::uint32_t i = 0U; i < bc; ++i) {
        auto& b = plan.blocked_routes[i];
        std::uint64_t fr = 0U;
        std::uint64_t tr = 0U;
        std::uint8_t cause = 0U;
        std::uint8_t has_fa = 0U;
        double fa = 0.0;
        std::uint8_t unl = 0U;
        if (!rd.read_u64(b.edge_id) || !rd.read_u64(b.from_node) || !rd.read_u64(b.to_node) ||
            !rd.read_u64(fr) || !rd.read_u64(tr) || !rd.read_u64(b.via_infra_id) ||
            !rd.read_u8(cause) || !rd.read_f64(b.hazard_score) || !rd.read_u8(has_fa) ||
            !rd.read_f64(fa) || !rd.read_u8(unl) || !rd.read_str(b.summary)) {
            return core::Status::failure(core::ErrorCode::InvalidArgument, "Truncated blocked route entry");
        }
        b.from_room_id = domain::ids::RoomId{fr};
        b.to_room_id = domain::ids::RoomId{tr};
        b.block_cause = static_cast<RouteBlockCause>(cause);
        if (has_fa != 0U) {
            b.predicted_fire_arrival_s = fa;
        }
        b.reopen_unlikely = (unl != 0U);
    }

    std::uint32_t ec = 0U;
    if (!rd.read_u32(ec) || ec > 16384U) {
        return core::Status::failure(core::ErrorCode::InvalidArgument, "Invalid evacuation count");
    }
    plan.evacuation_plan.resize(ec);
    for (std::uint32_t i = 0U; i < ec; ++i) {
        auto& ev = plan.evacuation_plan[i];
        std::uint64_t rid = 0U;
        std::uint64_t fid = 0U;
        std::uint64_t zid = 0U;
        std::uint64_t eid = 0U;
        std::uint8_t resq = 0U;
        if (!rd.read_u64(rid) || !rd.read_u64(fid) || !rd.read_u64(zid) ||
            !rd.read_u32(ev.occupant_count) || !rd.read_u32(ev.vulnerable_count) ||
            !rd.read_u32(ev.trapped_count) || !rd.read_u64(eid) ||
            !read_route(rd, ev.best_route) || !read_route(rd, ev.safe_route) ||
            !rd.read_u8(resq) || !rd.read_f64(ev.urgency_score) ||
            !rd.read_str(ev.directive_text)) {
            return core::Status::failure(core::ErrorCode::InvalidArgument, "Truncated evacuation entry");
        }
        ev.room_id = domain::ids::RoomId{rid};
        ev.floor_id = domain::ids::FloorId{fid};
        ev.zone_id = domain::ids::ZoneId{zid};
        ev.recommended_exit_id = domain::ids::ExitId{eid};
        ev.requires_assisted_rescue = (resq != 0U);
    }

    std::uint32_t ic = 0U;
    if (!rd.read_u32(ic) || ic > 16384U) {
        return core::Status::failure(core::ErrorCode::InvalidArgument, "Invalid isolation count");
    }
    plan.isolation_directives.resize(ic);
    for (std::uint32_t i = 0U; i < ic; ++i) {
        auto& iso = plan.isolation_directives[i];
        std::uint8_t ak = 0U;
        std::uint64_t rid = 0U;
        std::uint64_t zid = 0U;
        std::uint8_t inow = 0U;
        std::uint8_t prio = 0U;
        if (!rd.read_u64(iso.directive_id) || !rd.read_u8(ak) || !rd.read_u64(rid) ||
            !rd.read_u64(zid) || !rd.read_u64(iso.target_infra_id) || !rd.read_u64(iso.edge_id) ||
            !rd.read_u8(inow) || !rd.read_u8(prio) ||
            !rd.read_f64(iso.expected_spread_reduction) || !rd.read_str(iso.reason)) {
            return core::Status::failure(core::ErrorCode::InvalidArgument, "Truncated isolation entry");
        }
        iso.actuator_kind = static_cast<IsolationActuatorKind>(ak);
        iso.target_room_id = domain::ids::RoomId{rid};
        iso.target_zone_id = domain::ids::ZoneId{zid};
        iso.isolate_now = (inow != 0U);
        iso.priority = static_cast<TacticalPriorityTier>(prio);
    }

    std::uint32_t ac = 0U;
    if (!rd.read_u32(ac) || ac > 4096U) {
        return core::Status::failure(core::ErrorCode::InvalidArgument, "Invalid allocation count");
    }
    plan.resource_allocations.resize(ac);
    for (std::uint32_t i = 0U; i < ac; ++i) {
        auto& ra = plan.resource_allocations[i];
        std::uint8_t rk = 0U;
        std::uint64_t fid = 0U;
        std::uint64_t zid = 0U;
        std::uint64_t rid = 0U;
        std::uint8_t prio = 0U;
        if (!rd.read_u64(ra.allocation_id) || !rd.read_u8(rk) ||
            !rd.read_str(ra.assigned_unit_label) || !rd.read_u64(fid) || !rd.read_u64(zid) ||
            !rd.read_u64(rid) || !rd.read_u32(ra.units_allocated) || !rd.read_u8(prio) ||
            !rd.read_str(ra.mission_summary)) {
            return core::Status::failure(core::ErrorCode::InvalidArgument, "Truncated resource allocation entry");
        }
        ra.resource_kind = static_cast<EmergencyResourceKind>(rk);
        ra.target_floor_id = domain::ids::FloorId{fid};
        ra.target_zone_id = domain::ids::ZoneId{zid};
        ra.target_room_id = domain::ids::RoomId{rid};
        ra.priority = static_cast<TacticalPriorityTier>(prio);
    }

    std::uint32_t uc = 0U;
    if (!rd.read_u32(uc) || uc > 4096U) {
        return core::Status::failure(core::ErrorCode::InvalidArgument, "Invalid shortfall count");
    }
    plan.unmet_shortfalls.resize(uc);
    for (std::uint32_t i = 0U; i < uc; ++i) {
        auto& req = plan.unmet_shortfalls[i];
        std::uint8_t rk = 0U;
        std::uint64_t fid = 0U;
        std::uint64_t zid = 0U;
        std::uint64_t rid = 0U;
        std::uint8_t prio = 0U;
        if (!rd.read_u8(rk) || !rd.read_u32(req.units_needed) || !rd.read_u64(fid) ||
            !rd.read_u64(zid) || !rd.read_u64(rid) || !rd.read_u8(prio) ||
            !rd.read_str(req.rationale)) {
            return core::Status::failure(core::ErrorCode::InvalidArgument, "Truncated shortfall entry");
        }
        req.kind = static_cast<EmergencyResourceKind>(rk);
        req.target_floor_id = domain::ids::FloorId{fid};
        req.target_zone_id = domain::ids::ZoneId{zid};
        req.target_room_id = domain::ids::RoomId{rid};
        req.priority = static_cast<TacticalPriorityTier>(prio);
    }

    std::uint32_t mc = 0U;
    if (!rd.read_u32(mc) || mc > 4096U) {
        return core::Status::failure(core::ErrorCode::InvalidArgument, "Invalid mission count");
    }
    plan.mission_assignments.resize(mc);
    for (std::uint32_t i = 0U; i < mc; ++i) {
        auto& m = plan.mission_assignments[i];
        std::uint64_t ffid = 0U;
        std::uint8_t mk = 0U;
        std::uint8_t ms = 0U;
        std::uint8_t prio = 0U;
        std::uint64_t rid = 0U;
        std::uint64_t eid = 0U;
        std::uint8_t rep = 0U;
        if (!rd.read_u64(m.mission_id) || !rd.read_u64(ffid) || !rd.read_str(m.callsign) ||
            !rd.read_u8(mk) || !rd.read_u8(ms) || !rd.read_u8(prio) || !rd.read_u64(rid) ||
            !rd.read_u64(eid) || !read_route(rd, m.assigned_route) ||
            !read_route(rd, m.withdrawal_route) || !rd.read_f64(m.estimated_scba_margin_s) ||
            !rd.read_u8(rep) || !rd.read_str(m.rationale)) {
            return core::Status::failure(core::ErrorCode::InvalidArgument, "Truncated mission entry");
        }
        m.firefighter_id = domain::ids::FirefighterId{ffid};
        m.kind = static_cast<MissionOrderKind>(mk);
        m.status = static_cast<MissionOrderStatus>(ms);
        m.priority = static_cast<TacticalPriorityTier>(prio);
        m.target_room_id = domain::ids::RoomId{rid};
        m.target_exit_id = domain::ids::ExitId{eid};
        m.replanned = (rep != 0U);
    }

    std::uint32_t rph = 0U;
    if (!rd.read_u32(rph) || rph > 1024U) {
        return core::Status::failure(core::ErrorCode::InvalidArgument, "Invalid replan history count");
    }
    plan.replan_history.resize(rph);
    for (std::uint32_t i = 0U; i < rph; ++i) {
        auto& rp = plan.replan_history[i];
        std::uint64_t pts = 0U;
        std::uint8_t pdom = 0U;
        std::uint8_t rsn = 0U;
        std::uint32_t arc = 0U;
        std::uint32_t afc = 0U;
        if (!rd.read_u64(rp.replan_sequence) || !rd.read_u64(pts) || !rd.read_u8(pdom) ||
            !rd.read_u8(rsn) || !rd.read_u64(rp.previous_plan_revision) ||
            !rd.read_u64(rp.new_plan_revision) || !rd.read_u32(arc) || arc > 4096U) {
            return core::Status::failure(core::ErrorCode::InvalidArgument, "Truncated replan event");
        }
        rp.triggered_at = time::Timestamp{pts, static_cast<time::ClockDomain>(pdom)};
        rp.reason = static_cast<ReplanTriggerReason>(rsn);
        rp.affected_rooms.resize(arc);
        for (std::uint32_t j = 0U; j < arc; ++j) {
            std::uint64_t v = 0U;
            if (!rd.read_u64(v)) {
                return core::Status::failure(core::ErrorCode::InvalidArgument, "Truncated replan affected room");
            }
            rp.affected_rooms[j] = domain::ids::RoomId{v};
        }
        if (!rd.read_u32(afc) || afc > 4096U) {
            return core::Status::failure(core::ErrorCode::InvalidArgument, "Invalid replan firefighters count");
        }
        rp.affected_firefighters.resize(afc);
        for (std::uint32_t j = 0U; j < afc; ++j) {
            std::uint64_t v = 0U;
            if (!rd.read_u64(v)) {
                return core::Status::failure(core::ErrorCode::InvalidArgument, "Truncated replan affected firefighter");
            }
            rp.affected_firefighters[j] = domain::ids::FirefighterId{v};
        }
        if (!rd.read_str(rp.summary)) {
            return core::Status::failure(core::ErrorCode::InvalidArgument, "Truncated replan summary");
        }
    }

    if (!rd.read_str(plan.summary) || rd.pos() != payload_end) {
        return core::Status::failure(core::ErrorCode::InvalidArgument, "AI decision trailing payload mismatch");
    }

    return plan;
}

std::string AiDecisionBinaryCodec::to_json(const BuildingDecisionPlan& plan) {
    std::ostringstream os;
    os << "{\"building_id\":" << plan.building_id.value()
       << ",\"plan_sequence\":" << plan.plan_sequence
       << ",\"plan_revision\":" << plan.plan_revision
       << ",\"overall_threat\":\"" << to_string(plan.overall_threat) << "\""
       << ",\"replan_triggered\":" << (plan.replan_triggered ? "true" : "false")
       << ",\"best_routes_count\":" << plan.best_routes.size()
       << ",\"safe_routes_count\":" << plan.safe_routes.size()
       << ",\"blocked_routes_count\":" << plan.blocked_routes.size()
       << ",\"evacuation_plan_count\":" << plan.evacuation_plan.size()
       << ",\"isolation_directives_count\":" << plan.isolation_directives.size()
       << ",\"mission_assignments_count\":" << plan.mission_assignments.size()
       << ",\"summary\":\"" << json_escape(plan.summary) << "\"}";
    return os.str();
}

} // namespace firevision::sensors
