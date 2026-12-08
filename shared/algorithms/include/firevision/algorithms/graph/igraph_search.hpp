#ifndef FIREVISION_ALGORITHMS_GRAPH_IGRAPH_SEARCH_HPP
#define FIREVISION_ALGORITHMS_GRAPH_IGRAPH_SEARCH_HPP

#include <vector>

#include "firevision/graph/graph.hpp"

namespace firevision::algorithms::graph_alg {

class IGraphSearch {
public:
    virtual ~IGraphSearch() = default;
    [[nodiscard]] virtual std::vector<graph::NodeId> find_path(
        const graph::Graph<>& graph,
        graph::NodeId source,
        graph::NodeId target) const = 0;
};

} // namespace firevision::algorithms::graph_alg

#endif // FIREVISION_ALGORITHMS_GRAPH_IGRAPH_SEARCH_HPP
