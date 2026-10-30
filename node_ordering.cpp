// node_ordering.cpp
#include "ch/node_ordering.hpp"

#include <stdexcept>
#include <string>
#include <vector>

namespace ch {

int edge_difference(const ContractionGraph& graph, int v, WitnessSearch& search,
                    const ContractionOptions& options) {
    if (graph.is_contracted(v)) {
        throw std::logic_error("edge_difference: node " + std::to_string(v) + " is already contracted");
    }
    std::vector<Shortcut> shortcuts = find_shortcuts(graph, v, search, options);
    int edges_added = static_cast<int>(shortcuts.size());
    int edges_removed = static_cast<int>(graph.in_edges(v).size() + graph.out_edges(v).size());
    return edges_added - edges_removed;
}

Weight contraction_priority(const ContractionGraph& graph, int v, WitnessSearch& search,
                            const ContractionOptions& options) {
    Weight difference = edge_difference(graph, v, search, options);
    Weight deleted_neighbours = graph.contracted_neighbours(v);
    return options.edge_difference_weight * difference +
           options.deleted_neighbours_weight * deleted_neighbours;
}

}  // namespace ch