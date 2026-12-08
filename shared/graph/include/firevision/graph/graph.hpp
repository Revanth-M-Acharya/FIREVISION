#ifndef FIREVISION_GRAPH_GRAPH_HPP
#define FIREVISION_GRAPH_GRAPH_HPP

#include <cstddef>
#include <cstdint>
#include <map>
#include <string>
#include <vector>

namespace firevision::graph {

struct NodeId {
    std::uint64_t value{0U};

    [[nodiscard]] constexpr bool operator==(const NodeId& other) const noexcept { return value == other.value; }
    [[nodiscard]] constexpr bool operator!=(const NodeId& other) const noexcept { return value != other.value; }
    [[nodiscard]] constexpr bool operator<(const NodeId& other) const noexcept { return value < other.value; }
};

struct EdgeId {
    std::uint64_t value{0U};

    [[nodiscard]] constexpr bool operator==(const EdgeId& other) const noexcept { return value == other.value; }
    [[nodiscard]] constexpr bool operator!=(const EdgeId& other) const noexcept { return value != other.value; }
    [[nodiscard]] constexpr bool operator<(const EdgeId& other) const noexcept { return value < other.value; }
};

template <typename NodePayload = std::uint64_t>
struct GraphNode {
    NodeId id{};
    NodePayload payload{};
};

template <typename EdgeWeight = double>
struct GraphEdge {
    EdgeId id{};
    NodeId from{};
    NodeId to{};
    EdgeWeight weight{};
};

/**
 * @brief Generic adjacency list representation (no search/routing algorithms).
 */
template <typename EdgeWeight = double>
class AdjacencyList {
public:
    void add_edge(const GraphEdge<EdgeWeight>& edge) {
        outgoing_[edge.from].push_back(edge);
    }

    [[nodiscard]] const std::vector<GraphEdge<EdgeWeight>>& neighbors(NodeId node) const {
        static const std::vector<GraphEdge<EdgeWeight>> kEmpty{};
        const auto it = outgoing_.find(node);
        return (it != outgoing_.end()) ? it->second : kEmpty;
    }

    [[nodiscard]] std::size_t node_count() const noexcept {
        return outgoing_.size();
    }

private:
    std::map<NodeId, std::vector<GraphEdge<EdgeWeight>>> outgoing_;
};

/**
 * @brief Base abstract graph interface.
 */
template <typename NodePayload = std::uint64_t, typename EdgeWeight = double>
class Graph {
public:
    virtual ~Graph() = default;

    virtual bool add_node(const GraphNode<NodePayload>& node) = 0;
    virtual bool add_edge(const GraphEdge<EdgeWeight>& edge) = 0;
    [[nodiscard]] virtual std::size_t node_count() const noexcept = 0;
    [[nodiscard]] virtual std::size_t edge_count() const noexcept = 0;
    [[nodiscard]] virtual const std::vector<GraphEdge<EdgeWeight>>& edges_from(NodeId id) const = 0;
};

/**
 * @brief Directed graph structure.
 */
template <typename NodePayload = std::uint64_t, typename EdgeWeight = double>
class DirectedGraph : public Graph<NodePayload, EdgeWeight> {
public:
    bool add_node(const GraphNode<NodePayload>& node) override {
        nodes_[node.id] = node;
        return true;
    }

    bool add_edge(const GraphEdge<EdgeWeight>& edge) override {
        adjacency_.add_edge(edge);
        ++edge_count_;
        return true;
    }

    [[nodiscard]] std::size_t node_count() const noexcept override { return nodes_.size(); }
    [[nodiscard]] std::size_t edge_count() const noexcept override { return edge_count_; }
    [[nodiscard]] const std::vector<GraphEdge<EdgeWeight>>& edges_from(NodeId id) const override {
        return adjacency_.neighbors(id);
    }

private:
    std::map<NodeId, GraphNode<NodePayload>> nodes_;
    AdjacencyList<EdgeWeight> adjacency_;
    std::size_t edge_count_{0U};
};

/**
 * @brief Undirected graph structure (stores symmetric edges).
 */
template <typename NodePayload = std::uint64_t, typename EdgeWeight = double>
class UndirectedGraph : public Graph<NodePayload, EdgeWeight> {
public:
    bool add_node(const GraphNode<NodePayload>& node) override {
        nodes_[node.id] = node;
        return true;
    }

    bool add_edge(const GraphEdge<EdgeWeight>& edge) override {
        adjacency_.add_edge(edge);
        if (edge.from != edge.to) {
            GraphEdge<EdgeWeight> reverse{edge.id, edge.to, edge.from, edge.weight};
            adjacency_.add_edge(reverse);
        }
        ++edge_count_;
        return true;
    }

    [[nodiscard]] std::size_t node_count() const noexcept override { return nodes_.size(); }
    [[nodiscard]] std::size_t edge_count() const noexcept override { return edge_count_; }
    [[nodiscard]] const std::vector<GraphEdge<EdgeWeight>>& edges_from(NodeId id) const override {
        return adjacency_.neighbors(id);
    }

private:
    std::map<NodeId, GraphNode<NodePayload>> nodes_;
    AdjacencyList<EdgeWeight> adjacency_;
    std::size_t edge_count_{0U};
};

template <typename NodePayload = std::uint64_t, typename EdgeWeight = double>
using WeightedGraph = DirectedGraph<NodePayload, EdgeWeight>;

/**
 * @brief Builder interface for constructing graphs deterministically.
 */
template <typename NodePayload = std::uint64_t, typename EdgeWeight = double>
class GraphBuilder {
public:
    virtual ~GraphBuilder() = default;
    virtual GraphBuilder& with_node(const GraphNode<NodePayload>& node) = 0;
    virtual GraphBuilder& with_edge(const GraphEdge<EdgeWeight>& edge) = 0;
};

/**
 * @brief Serializer interface for graph structures.
 */
template <typename NodePayload = std::uint64_t, typename EdgeWeight = double>
class GraphSerializer {
public:
    virtual ~GraphSerializer() = default;
    [[nodiscard]] virtual std::string serialize(
        const Graph<NodePayload, EdgeWeight>& g) const = 0;
};

} // namespace firevision::graph

#endif // FIREVISION_GRAPH_GRAPH_HPP
