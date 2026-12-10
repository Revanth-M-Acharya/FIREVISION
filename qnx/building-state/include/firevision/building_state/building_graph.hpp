#ifndef FIREVISION_BUILDING_STATE_BUILDING_GRAPH_HPP
#define FIREVISION_BUILDING_STATE_BUILDING_GRAPH_HPP

#include <cstdint>
#include <map>
#include <string>
#include <tuple>
#include <vector>

#include "firevision/building_state/floor_model.hpp"
#include "firevision/building_state/infrastructure_model.hpp"
#include "firevision/building_state/room_model.hpp"
#include "firevision/core/status.hpp"
#include "firevision/domain/ids/ids.hpp"
#include "firevision/graph/graph.hpp"
#include "firevision/units/units.hpp"

namespace firevision::building_state {

enum class StaticEdgeKind : std::uint8_t {
    CorridorLink = 1U,
    DoorPortal = 2U,
    StairTransition = 3U,
    ElevatorTransition = 4U,
    ExitPortal = 5U
};

struct BuildingGraphNode {
    SpaceRef space{};
    domain::ids::FloorId floor_id{};
    std::string label{};
};

struct BuildingGraphEdge {
    StaticEdgeKind kind{StaticEdgeKind::CorridorLink};
    units::Distance length{};
    units::Distance clear_width{};
    std::uint64_t via_infra_id{0U};
};

using StaticTopologyGraph = graph::DirectedGraph<BuildingGraphNode, BuildingGraphEdge>;

/**
 * @brief Stable topological representation of static building spaces and infrastructure (Phase 2.1.6).
 * @note Uses firevision::graph::DirectedGraph directly. Contains no pathfinding or routing logic.
 */
class BuildingGraph {
public:
    using NodeKey = std::tuple<std::uint8_t, std::uint64_t, std::uint64_t>; // (SpaceKind, id, floor_id)

    BuildingGraph() = default;
    BuildingGraph(const BuildingGraph& other);
    BuildingGraph(BuildingGraph&& other) noexcept = default;
    BuildingGraph& operator=(const BuildingGraph& other);
    BuildingGraph& operator=(BuildingGraph&& other) noexcept = default;
    ~BuildingGraph() = default;

    [[nodiscard]] core::Result<graph::NodeId> find_node(
        SpaceRef space, domain::ids::FloorId floor_id) const;

    [[nodiscard]] const StaticTopologyGraph& graph() const noexcept;
    [[nodiscard]] std::size_t node_count() const noexcept;
    [[nodiscard]] std::size_t edge_count() const noexcept;
    [[nodiscard]] const std::vector<BuildingGraphNode>& node_records() const noexcept;

private:
    friend class BuildingGraphBuilder;

    StaticTopologyGraph graph_;
    std::map<NodeKey, graph::NodeId> key_to_node_;
    std::vector<BuildingGraphNode> nodes_;
};

/**
 * @brief Deterministically constructs a BuildingGraph from validated static collections.
 */
class BuildingGraphBuilder {
public:
    [[nodiscard]] static core::Result<BuildingGraph> build(
        const FloorCollection& floors,
        const RoomCollection& rooms,
        const InfrastructureCollection& infra);
};

/**
 * @brief Deterministic serializer implementing shared/graph::GraphSerializer.
 */
class BuildingGraphSerializer final
    : public graph::GraphSerializer<BuildingGraphNode, BuildingGraphEdge> {
public:
    [[nodiscard]] std::string serialize(
        const graph::Graph<BuildingGraphNode, BuildingGraphEdge>& g) const override;

    [[nodiscard]] std::string serialize_building_graph(const BuildingGraph& bg) const;
};

} // namespace firevision::building_state

#endif // FIREVISION_BUILDING_STATE_BUILDING_GRAPH_HPP
