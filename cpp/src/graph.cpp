// graph.cpp
#include "ch/graph.hpp"

#include <stdexcept>
#include <string>

namespace ch {

int Graph::add_node(long long osm_id, double lat, double lon) {
    int new_id = static_cast<int>(nodes_.size());

    Node new_node;
    new_node.osm_id = osm_id;
    new_node.lat = lat;
    new_node.lon = lon;

    nodes_.push_back(new_node);
    adjacency_.push_back(std::vector<Edge>());  // empty list for this node
    return new_id;
}

void Graph::add_edge(int from, int to, Weight weight, int via) {
    check_node(from, "add_edge (from)");
    check_node(to, "add_edge (to)");
    if (weight < 0) {
        throw std::invalid_argument("add_edge: negative weight " + std::to_string(weight) +
                                    " is not allowed (Dijkstra needs weights >= 0)");
    }
    adjacency_[from].push_back(Edge(to, weight, via));
    num_edges_++;
}

// just loops over the edges of 'from', O(deg)
int Graph::find_edge(int from, int to) const {
    check_node(from, "find_edge (from)");
    const std::vector<Edge>& edges = adjacency_[from];
    for (int i = 0; i < static_cast<int>(edges.size()); i++) {
        if (edges[i].to == to) {
            return i;
        }
    }
    return -1;
}

bool Graph::add_edge_keep_min(int from, int to, Weight weight, int via) {
    int position = find_edge(from, to);
    if (position == -1) {
        add_edge(from, to, weight, via);
        return true;
    }

    if (weight < 0) {
        throw std::invalid_argument("add_edge_keep_min: negative weight is not allowed");
    }

    Edge& existing = adjacency_[from][position];
    if (weight < existing.weight) {
        existing.weight = weight;
        existing.via = via;
        return true;
    }
    return false;  // old edge was already smaller
}

int Graph::num_nodes() const {
    return static_cast<int>(nodes_.size());
}

long long Graph::num_edges() const {
    return num_edges_;
}

bool Graph::has_node(int id) const {
    return id >= 0 && id < num_nodes();
}

const Node& Graph::node(int id) const {
    check_node(id, "node");
    return nodes_[id];
}

const std::vector<Edge>& Graph::out_edges(int id) const {
    check_node(id, "out_edges");
    return adjacency_[id];
}

void Graph::check_node(int id, const char* caller) const {
    if (!has_node(id)) {
        throw std::out_of_range(std::string(caller) + ": node id " + std::to_string(id) +
                                " is out of range (graph has " + std::to_string(num_nodes()) +
                                " nodes)");
    }
}

}  // namespace ch