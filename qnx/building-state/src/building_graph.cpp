#include "firevision/building_state/building_graph.hpp"

#include <algorithm>
#include <cmath>
#include <map>
#include <sstream>

#include "binary_codec_helpers.hpp"

namespace firevision::building_state {

namespace {

BuildingGraph::NodeKey make_node_key(SpaceRef space, domain::ids::FloorId floor_id) noexcept {
    // Rooms, Corridors, Exits exist on one floor; Exterior has floor_id=0;
    // Staircases and Elevators have one landing node per connected/served floor.
    const std::uint64_t f_val =
        (space.kind == SpaceKind::Exterior) ? 0U : floor_id.value();
    return std::make_tuple(static_cast<std::uint8_t>(space.kind), space.id, f_val);
}

double segment_length_3d(const geometry::LineSegment& seg) noexcept {
    const double dx = seg.end.x - seg.start.x;
    const double dy = seg.end.y - seg.start.y;
    const double dz = seg.end.z - seg.start.z;
    return std::sqrt(dx * dx + dy * dy + dz * dz);
}

} // namespace

BuildingGraph::BuildingGraph(const BuildingGraph& other)
    : graph_(other.graph_), key_to_node_(other.key_to_node_) {
    detail::copy_vector_bounded(nodes_, other.nodes_);
}

BuildingGraph& BuildingGraph::operator=(const BuildingGraph& other) {
    if (this == &other) {
        return *this;
    }
    BuildingGraph copy(other);
    *this = std::move(copy);
    return *this;
}

core::Result<graph::NodeId> BuildingGraph::find_node(SpaceRef space,
                                                     domain::ids::FloorId floor_id) const {
    const auto it = key_to_node_.find(make_node_key(space, floor_id));
    if (it == key_to_node_.end()) {
        return core::Status::failure(core::ErrorCode::NotFound, "Space node not found in BuildingGraph");
    }
    return it->second;
}

const StaticTopologyGraph& BuildingGraph::graph() const noexcept {
    return graph_;
}

std::size_t BuildingGraph::node_count() const noexcept {
    return graph_.node_count();
}

std::size_t BuildingGraph::edge_count() const noexcept {
    return graph_.edge_count();
}

const std::vector<BuildingGraphNode>& BuildingGraph::node_records() const noexcept {
    return nodes_;
}

core::Result<BuildingGraph> BuildingGraphBuilder::build(const FloorCollection& floors,
                                                        const RoomCollection& rooms,
                                                        const InfrastructureCollection& infra) {
    if (!floors.building_id.is_valid() || floors.building_id != rooms.building_id ||
        floors.building_id != infra.building_id) {
        return core::Status::failure(core::ErrorCode::InvalidArgument,
                                     "BuildingId mismatch across static collections");
    }

    BuildingGraph bg;
    std::uint64_t next_node_id = 1U;
    std::uint64_t next_edge_id = 1U;

    auto add_space_node = [&](SpaceRef space, domain::ids::FloorId floor_id,
                              const std::string& label) -> core::Result<graph::NodeId> {
        const auto key = make_node_key(space, floor_id);
        const auto existing = bg.key_to_node_.find(key);
        if (existing != bg.key_to_node_.end()) {
            return core::Status::failure(core::ErrorCode::AlreadyExists,
                                         "Duplicate node key in BuildingGraph: " + label);
        }
        const graph::NodeId nid{next_node_id++};
        BuildingGraphNode payload{space, floor_id, label};
        bg.graph_.add_node(graph::GraphNode<BuildingGraphNode>{nid, payload});
        bg.key_to_node_[key] = nid;
        bg.nodes_.push_back(std::move(payload));
        return nid;
    };

    auto add_directed_edge = [&](graph::NodeId from, graph::NodeId to,
                                 const BuildingGraphEdge& attr) {
        bg.graph_.add_edge(graph::GraphEdge<BuildingGraphEdge>{
            graph::EdgeId{next_edge_id++}, from, to, attr});
    };

    std::map<domain::ids::FloorId, const FloorModel*> floor_map;
    for (const auto& f : floors.floors) {
        floor_map[f.id] = &f;
    }

    // Sort copies by ID so graph node/edge IDs are 100% deterministic regardless of input order.
    std::vector<RoomModel> sorted_rooms = rooms.rooms;
    std::sort(sorted_rooms.begin(), sorted_rooms.end(),
              [](const RoomModel& a, const RoomModel& b) { return a.id < b.id; });
    for (const auto& r : sorted_rooms) {
        if (floor_map.count(r.floor_id) == 0U) {
            return core::Status::failure(core::ErrorCode::NotFound,
                                         "Room references unknown FloorId");
        }
        const auto res = add_space_node(SpaceRef{SpaceKind::Room, r.id.value()}, r.floor_id, r.label);
        if (!res.ok()) {
            return res.status();
        }
    }

    std::vector<CorridorModel> sorted_corridors = infra.corridors;
    std::sort(sorted_corridors.begin(), sorted_corridors.end(),
              [](const CorridorModel& a, const CorridorModel& b) { return a.id < b.id; });
    for (const auto& c : sorted_corridors) {
        if (floor_map.count(c.floor_id) == 0U) {
            return core::Status::failure(core::ErrorCode::NotFound,
                                         "Corridor references unknown FloorId");
        }
        const auto c_node_res =
            add_space_node(SpaceRef{SpaceKind::Corridor, c.id.value()}, c.floor_id, c.label);
        if (!c_node_res.ok()) {
            return c_node_res.status();
        }
        const units::Distance len(segment_length_3d(c.centerline));
        std::vector<domain::ids::RoomId> sorted_conn = c.connected_rooms;
        std::sort(sorted_conn.begin(), sorted_conn.end());
        for (const auto& rid : sorted_conn) {
            const auto r_node_res =
                bg.find_node(SpaceRef{SpaceKind::Room, rid.value()}, c.floor_id);
            if (!r_node_res.ok()) {
                return core::Status::failure(core::ErrorCode::NotFound,
                                             "Corridor references unknown RoomId on floor");
            }
            const BuildingGraphEdge edge_attr{StaticEdgeKind::CorridorLink, len, c.width,
                                              c.id.value()};
            add_directed_edge(c_node_res.value(), r_node_res.value(), edge_attr);
            add_directed_edge(r_node_res.value(), c_node_res.value(), edge_attr);
        }
    }

    auto build_vertical_connector = [&](SpaceKind kind, std::uint64_t infra_id,
                                        const std::string& label, units::Distance width,
                                        const std::vector<domain::ids::FloorId>& raw_floors,
                                        StaticEdgeKind edge_kind) -> core::Status {
        std::vector<const FloorModel*> ordered;
        ordered.reserve(raw_floors.size());
        for (const auto& fid : raw_floors) {
            const auto it = floor_map.find(fid);
            if (it == floor_map.end()) {
                return core::Status::failure(core::ErrorCode::NotFound,
                                             "Vertical connector references unknown FloorId");
            }
            ordered.push_back(it->second);
        }
        std::sort(ordered.begin(), ordered.end(),
                  [](const FloorModel* a, const FloorModel* b) {
                      return a->order_index < b->order_index;
                  });

        std::vector<graph::NodeId> landing_nodes;
        landing_nodes.reserve(ordered.size());
        for (const auto* fl : ordered) {
            const auto res =
                add_space_node(SpaceRef{kind, infra_id}, fl->id, label + "@" + fl->label);
            if (!res.ok()) {
                return res.status();
            }
            landing_nodes.push_back(res.value());
        }

        for (std::size_t i = 1U; i < landing_nodes.size(); ++i) {
            const double dz =
                std::abs(ordered[i]->elevation.value() - ordered[i - 1U]->elevation.value());
            const BuildingGraphEdge attr{edge_kind, units::Distance(dz), width, infra_id};
            add_directed_edge(landing_nodes[i - 1U], landing_nodes[i], attr);
            add_directed_edge(landing_nodes[i], landing_nodes[i - 1U], attr);
        }
        return core::Status::success();
    };

    std::vector<StaircaseModel> sorted_stairs = infra.staircases;
    std::sort(sorted_stairs.begin(), sorted_stairs.end(),
              [](const StaircaseModel& a, const StaircaseModel& b) { return a.id < b.id; });
    for (const auto& s : sorted_stairs) {
        const core::Status st =
            build_vertical_connector(SpaceKind::Staircase, s.id.value(), s.label, s.width,
                                     s.connected_floors, StaticEdgeKind::StairTransition);
        if (!st.ok()) {
            return st;
        }
    }

    std::vector<ElevatorModel> sorted_elevs = infra.elevators;
    std::sort(sorted_elevs.begin(), sorted_elevs.end(),
              [](const ElevatorModel& a, const ElevatorModel& b) { return a.id < b.id; });
    for (const auto& e : sorted_elevs) {
        const core::Status st =
            build_vertical_connector(SpaceKind::Elevator, e.id.value(), e.label, e.cab_size.width,
                                     e.served_floors, StaticEdgeKind::ElevatorTransition);
        if (!st.ok()) {
            return st;
        }
    }

    // Create single Exterior boundary node if any Exit leads exterior.
    bool has_exterior_exit = false;
    for (const auto& ex : infra.exits) {
        if (ex.leads_exterior) {
            has_exterior_exit = true;
            break;
        }
    }
    graph::NodeId exterior_node{};
    if (has_exterior_exit) {
        const auto ext_res =
            add_space_node(SpaceRef{SpaceKind::Exterior, 0U}, domain::ids::FloorId(0U), "Exterior");
        if (!ext_res.ok()) {
            return ext_res.status();
        }
        exterior_node = ext_res.value();
    }

    std::vector<ExitModel> sorted_exits = infra.exits;
    std::sort(sorted_exits.begin(), sorted_exits.end(),
              [](const ExitModel& a, const ExitModel& b) { return a.id < b.id; });
    for (const auto& ex : sorted_exits) {
        if (floor_map.count(ex.floor_id) == 0U) {
            return core::Status::failure(core::ErrorCode::NotFound,
                                         "Exit references unknown FloorId");
        }
        const auto ex_node_res =
            add_space_node(SpaceRef{SpaceKind::Exit, ex.id.value()}, ex.floor_id, ex.label);
        if (!ex_node_res.ok()) {
            return ex_node_res.status();
        }
        const auto conn_res = bg.find_node(ex.connected_space, ex.floor_id);
        if (!conn_res.ok()) {
            return core::Status::failure(core::ErrorCode::NotFound,
                                         "Exit connected_space not found on floor");
        }
        const BuildingGraphEdge in_attr{StaticEdgeKind::ExitPortal, units::Distance(0.0), ex.width,
                                        ex.id.value()};
        add_directed_edge(conn_res.value(), ex_node_res.value(), in_attr);
        add_directed_edge(ex_node_res.value(), conn_res.value(), in_attr);
        if (ex.leads_exterior) {
            // One-way directed egress to Exterior sink.
            add_directed_edge(ex_node_res.value(), exterior_node, in_attr);
        }
    }

    std::vector<DoorModel> sorted_doors = infra.doors;
    std::sort(sorted_doors.begin(), sorted_doors.end(),
              [](const DoorModel& a, const DoorModel& b) { return a.id < b.id; });
    for (const auto& d : sorted_doors) {
        if (d.space_a == d.space_b) {
            return core::Status::failure(core::ErrorCode::InvalidArgument,
                                         "Door cannot connect a space to itself");
        }
        const auto na = bg.find_node(d.space_a, d.floor_id);
        const auto nb = bg.find_node(d.space_b, d.floor_id);
        if (!na.ok() || !nb.ok()) {
            return core::Status::failure(core::ErrorCode::NotFound,
                                         "Door endpoint not found on floor");
        }
        const BuildingGraphEdge edge_attr{StaticEdgeKind::DoorPortal, units::Distance(0.0), d.width,
                                          d.id.value()};
        add_directed_edge(na.value(), nb.value(), edge_attr);
        add_directed_edge(nb.value(), na.value(), edge_attr);
    }

    return bg;
}

std::string BuildingGraphSerializer::serialize(
    const graph::Graph<BuildingGraphNode, BuildingGraphEdge>& g) const {
    std::ostringstream oss;
    oss << "BuildingGraph{nodes=" << g.node_count() << ",edges=" << g.edge_count() << '}';
    return oss.str();
}

std::string BuildingGraphSerializer::serialize_building_graph(const BuildingGraph& bg) const {
    return serialize(bg.graph());
}

} // namespace firevision::building_state
