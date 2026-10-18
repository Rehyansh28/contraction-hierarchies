// graph.hpp - graph class (adjacency list)
// nodes are 0..n-1, adjacency_[u] = edges going out of u
#ifndef CH_GRAPH_HPP
#define CH_GRAPH_HPP

#include <limits>
#include <vector>

namespace ch {

// weights in metres
using Weight = long long;

// max/4 so adding two distances doesn't overflow
constexpr Weight kInfinity = std::numeric_limits<Weight>::max() / 4;

struct Node {
    long long osm_id = 0;  // id from OSM
    double lat = 0.0;
    double lon = 0.0;
};

struct Edge {
    int to = -1;
    Weight weight = 0;
    int via = -1;  // -1 = normal road, else the node a shortcut skips

    Edge() = default;
    Edge(int to_node, Weight edge_weight, int via_node = -1)
        : to(to_node), weight(edge_weight), via(via_node) {}
};

class Graph {
public:
    Graph() = default;

    // returns index of the new node
    int add_node(long long osm_id, double lat, double lon);

    // no duplicate check, throws if ids are bad or weight < 0
    void add_edge(int from, int to, Weight weight, int via = -1);

    // adds edge or lowers weight if it already exists
    // true if something changed
    bool add_edge_keep_min(int from, int to, Weight weight, int via = -1);

    // position in out_edges(from), -1 if missing
    int find_edge(int from, int to) const;

    int num_nodes() const;
    long long num_edges() const;
    bool has_node(int id) const;

    const Node& node(int id) const;
    const std::vector<Edge>& out_edges(int id) const;

private:
    void check_node(int id, const char* caller) const;

    std::vector<Node> nodes_;
    std::vector<std::vector<Edge>> adjacency_;
    long long num_edges_ = 0;
};

}  // namespace ch

#endif  // CH_GRAPH_HPP