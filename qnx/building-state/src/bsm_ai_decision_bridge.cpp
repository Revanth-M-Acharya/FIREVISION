#include "firevision/building_state/bsm_ai_decision_bridge.hpp"

#include <cmath>
#include <map>
#include <set>
#include <utility>

namespace firevision::building_state {

namespace {

inline constexpr std::uint64_t kCorridorNodeBase = 0x1000000000000000ULL;
inline constexpr std::uint64_t kStairNodeBase = 0x2000000000000000ULL;
inline constexpr std::uint64_t kExitNodeBase = 0x3000000000000000ULL;

std::uint64_t space_to_node_id(SpaceRef ref) noexcept {
    switch (ref.kind) {
        case SpaceKind::Room: return ref.id;
        case SpaceKind::Corridor: return kCorridorNodeBase + ref.id;
        case SpaceKind::Staircase: return kStairNodeBase + ref.id;
        case SpaceKind::Exit: return kExitNodeBase + ref.id;
        default: return 0U;
    }
}

double floor_elevation(const StaticBuildingModel& m, domain::ids::FloorId fid) noexcept {
    for (const auto& f : m.floors.floors) {
        if (f.id == fid) {
            return f.elevation.value();
        }
    }
    return 0.0;
}

geometry::Point3D room_centroid(const RoomModel& r, double z) noexcept {
    if (r.boundary.vertices.empty()) {
        return geometry::Point3D{0.0, 0.0, z};
    }
    double sx = 0.0;
    double sy = 0.0;
    for (const auto& v : r.boundary.vertices) {
        sx += v.x;
        sy += v.y;
    }
    const double n = static_cast<double>(r.boundary.vertices.size());
    return geometry::Point3D{sx / n, sy / n, z};
}

double euclidean_dist(geometry::Point3D a, geometry::Point3D b) noexcept {
    const double dx = a.x - b.x;
    const double dy = a.y - b.y;
    const double dz = a.z - b.z;
    return std::max(1.0, std::sqrt(dx * dx + dy * dy + dz * dz));
}

bool has_door(const StaticBuildingModel& m, std::uint64_t infra_id) noexcept {
    for (const auto& d : m.infrastructure.doors) {
        if (d.id.value() == infra_id) {
            return true;
        }
    }
    return false;
}

} // namespace

BsmAiDecisionBridge::BsmAiDecisionBridge(WorldStateManager& world_manager,
                                         std::string bridge_id)
    : world_manager_(world_manager),
      bridge_id_(bridge_id.empty() ? "bsm-ai-decision-bridge" : std::move(bridge_id)) {}

std::size_t BsmAiDecisionBridge::seed_topology(sensors::AiDecisionEngine& engine) const {
    const auto& m = world_manager_.static_digital_model().model();
    std::map<std::uint64_t, geometry::Point3D> node_pos;
    std::size_t added_nodes = 0U;

    for (const auto& r : m.rooms.rooms) {
        const double z = floor_elevation(m, r.floor_id);
        const geometry::Point3D pos = room_centroid(r, z);
        sensors::DecisionGraphNode n;
        n.node_id = r.id.value();
        n.room_id = r.id;
        n.floor_id = r.floor_id;
        n.zone_id = r.zone_id;
        if (r.type == RoomType::Refuge) {
            n.kind = sensors::DecisionNodeKind::RefugeArea;
            n.is_refuge = true;
        } else if (r.type == RoomType::StairLanding) {
            n.kind = sensors::DecisionNodeKind::Stairwell;
        } else if (r.type == RoomType::Utility || r.type == RoomType::Mechanical) {
            n.kind = sensors::DecisionNodeKind::UtilityHub;
            n.has_isolation_actuator = true;
            n.actuator_kind = sensors::IsolationActuatorKind::ElectricalBreaker;
            n.infra_id = r.id.value();
        }
        n.position = pos;
        n.label = r.label;
        node_pos[n.node_id] = pos;
        engine.add_node(std::move(n));
        ++added_nodes;
    }

    for (const auto& corr : m.infrastructure.corridors) {
        const double z = floor_elevation(m, corr.floor_id);
        const geometry::Point3D mid{
            0.5 * (corr.centerline.start.x + corr.centerline.end.x),
            0.5 * (corr.centerline.start.y + corr.centerline.end.y),
            z};
        sensors::DecisionGraphNode n;
        n.node_id = kCorridorNodeBase + corr.id.value();
        n.floor_id = corr.floor_id;
        n.kind = sensors::DecisionNodeKind::Corridor;
        n.position = mid;
        n.label = corr.label;
        node_pos[n.node_id] = mid;
        engine.add_node(std::move(n));
        ++added_nodes;
    }

    for (const auto& st : m.infrastructure.staircases) {
        const domain::ids::FloorId base_floor =
            st.connected_floors.empty() ? domain::ids::FloorId{} : st.connected_floors.front();
        const geometry::Point3D pos{st.position.x, st.position.y, floor_elevation(m, base_floor)};
        sensors::DecisionGraphNode n;
        n.node_id = kStairNodeBase + st.id.value();
        n.floor_id = base_floor;
        n.kind = sensors::DecisionNodeKind::Stairwell;
        n.position = pos;
        n.label = st.label;
        node_pos[n.node_id] = pos;
        engine.add_node(std::move(n));
        ++added_nodes;
    }

    for (const auto& ex : m.infrastructure.exits) {
        const geometry::Point3D pos{ex.position.x, ex.position.y, floor_elevation(m, ex.floor_id)};
        sensors::DecisionGraphNode n;
        n.node_id = kExitNodeBase + ex.id.value();
        n.floor_id = ex.floor_id;
        n.exit_id = ex.id;
        n.kind = sensors::DecisionNodeKind::ExitExterior;
        n.position = pos;
        n.label = ex.label;
        n.is_exit = ex.leads_exterior;
        node_pos[n.node_id] = pos;
        engine.add_node(std::move(n));
        ++added_nodes;
    }

    std::uint64_t edge_seq = 1U;
    std::set<std::pair<std::uint64_t, std::uint64_t>> seen_pairs;

    auto push_edge = [&](std::uint64_t u,
                         std::uint64_t v,
                         std::uint64_t infra_id,
                         sensors::DecisionEdgeKind kind,
                         double clear_w,
                         bool stair,
                         bool fire_door) {
        if (u == 0U || v == 0U || u == v || node_pos.count(u) == 0U || node_pos.count(v) == 0U) {
            return;
        }
        const auto p = (u < v) ? std::make_pair(u, v) : std::make_pair(v, u);
        if (!seen_pairs.insert(p).second && infra_id == 0U) {
            return;
        }
        sensors::DecisionGraphEdge e;
        e.edge_id = edge_seq++;
        e.from_node = u;
        e.to_node = v;
        e.via_infra_id = infra_id;
        e.kind = kind;
        e.distance_m = euclidean_dist(node_pos.at(u), node_pos.at(v));
        e.clear_width_m = clear_w > 0.1 ? clear_w : 1.2;
        e.bidirectional = true;
        e.stair_transition = stair;
        e.fire_door_rated = fire_door;
        engine.add_edge(std::move(e));
    };

    for (const auto& d : m.infrastructure.doors) {
        const std::uint64_t u = space_to_node_id(d.space_a);
        const std::uint64_t v = space_to_node_id(d.space_b);
        push_edge(u,
                  v,
                  d.id.value(),
                  d.fire_rated ? sensors::DecisionEdgeKind::FireBarrierDoor
                               : sensors::DecisionEdgeKind::DoorPortal,
                  d.width.value(),
                  d.space_a.kind == SpaceKind::Staircase || d.space_b.kind == SpaceKind::Staircase,
                  d.fire_rated);
    }

    for (const auto& corr : m.infrastructure.corridors) {
        const std::uint64_t cnode = kCorridorNodeBase + corr.id.value();
        for (const auto& rid : corr.connected_rooms) {
            push_edge(cnode,
                      rid.value(),
                      corr.id.value(),
                      sensors::DecisionEdgeKind::CorridorLink,
                      corr.width.value(),
                      false,
                      false);
        }
    }

    for (const auto& ex : m.infrastructure.exits) {
        const std::uint64_t ex_node = kExitNodeBase + ex.id.value();
        const std::uint64_t src_node = space_to_node_id(ex.connected_space);
        push_edge(src_node,
                  ex_node,
                  ex.id.value(),
                  sensors::DecisionEdgeKind::ExitPortal,
                  ex.width.value(),
                  false,
                  false);
    }

    return added_nodes;
}

core::Status BsmAiDecisionBridge::on_decision_plan_updated(
    const sensors::BuildingDecisionPlan& plan) {
    const auto& static_m = world_manager_.static_digital_model().model();
    std::lock_guard<std::mutex> lock(mutex_);
    latest_plan_ = plan;

    std::set<std::uint64_t> blocked_doors;
    for (const auto& br : plan.blocked_routes) {
        if (br.via_infra_id == 0U || !has_door(static_m, br.via_infra_id)) {
            continue;
        }
        blocked_doors.insert(br.via_infra_id);
        DoorDynamicState ds;
        ds.door_id = DoorId{br.via_infra_id};
        ds.status = DoorDynamicStatus::Blocked;
        ds.meta.source_id = bridge_id_;
        ds.meta.provenance = ProvenanceKind::VerifiedFacilityMap;
        ds.meta.epistemic = EpistemicLabel::Inferred;
        ds.meta.confidence = 0.90;
        ds.meta.event_time = plan.generated_at;
        ds.meta.receive_time = plan.generated_at;
        ds.meta.evidence_id = next_seq_;

        const UpdateEnvelope env{bridge_id_, next_seq_++};
        if (world_manager_.apply_door_update(env, ds).ok()) {
            blocked_doors_reflected_.fetch_add(1U, std::memory_order_relaxed);
        } else {
            failed_count_.fetch_add(1U, std::memory_order_relaxed);
        }
    }

    for (const auto& iso : plan.isolation_directives) {
        if (iso.actuator_kind != sensors::IsolationActuatorKind::FireDoor ||
            iso.target_infra_id == 0U || blocked_doors.count(iso.target_infra_id) > 0U ||
            !has_door(static_m, iso.target_infra_id)) {
            continue;
        }
        DoorDynamicState ds;
        ds.door_id = DoorId{iso.target_infra_id};
        ds.status = DoorDynamicStatus::Closed;
        ds.meta.source_id = bridge_id_;
        ds.meta.provenance = ProvenanceKind::VerifiedFacilityMap;
        ds.meta.epistemic = EpistemicLabel::Inferred;
        ds.meta.confidence = 0.92;
        ds.meta.event_time = plan.generated_at;
        ds.meta.receive_time = plan.generated_at;
        ds.meta.evidence_id = next_seq_;

        const UpdateEnvelope env{bridge_id_, next_seq_++};
        if (world_manager_.apply_door_update(env, ds).ok()) {
            isolated_doors_reflected_.fetch_add(1U, std::memory_order_relaxed);
        } else {
            failed_count_.fetch_add(1U, std::memory_order_relaxed);
        }
    }

    synced_count_.fetch_add(1U, std::memory_order_relaxed);
    return core::Status::success();
}

std::optional<sensors::BuildingDecisionPlan> BsmAiDecisionBridge::latest_plan() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return latest_plan_;
}

std::uint64_t BsmAiDecisionBridge::synced_count() const noexcept {
    return synced_count_.load(std::memory_order_relaxed);
}

std::uint64_t BsmAiDecisionBridge::blocked_doors_reflected() const noexcept {
    return blocked_doors_reflected_.load(std::memory_order_relaxed);
}

std::uint64_t BsmAiDecisionBridge::isolated_doors_reflected() const noexcept {
    return isolated_doors_reflected_.load(std::memory_order_relaxed);
}

std::uint64_t BsmAiDecisionBridge::failed_count() const noexcept {
    return failed_count_.load(std::memory_order_relaxed);
}

} // namespace firevision::building_state
