// ch_graph.hpp - the finished hierarchy for queries
// edges are split by rank: upward (u -> x, rank[x] > rank[u]) for the forward search and
// backward (stored reversed) for the backward search, so both only go up
// file format: CH_GRAPH 1 / n m / n node lines (osm_id lat lon rank) / m edge lines (from to weight via)
#ifndef CH_CH_GRAPH_HPP
#define CH_CH_GRAPH_HPP

#include <string>
#include <vector>

#include "ch/contraction.hpp"
#include "ch/graph.hpp"

namespace ch {

class CHGraph {
public:
    CHGraph() = default;
    CHGraph(const Graph& augmented, const std::vector<int>& node_rank);
    explicit CHGraph(const ContractionResult& result);

    int num_nodes() const;
    int rank(int v) const;
    const std::vector<Edge>& upward_edges(int u) const;  // rank[x] > rank[u]
    const std::vector<Edge>& backward_edges(int x) const;  // stored reversed, .to = u
    const Graph& augmented_graph() const;
    long long num_upward_edges() const;
    long long num_backward_edges() const;

    void save(const std::string& path) const;
    static CHGraph load(const std::string& path);

    // -1 if not found
    int find_node_by_osm_id(long long osm_id) const;

private:
    void check_node(int v, const char* caller) const;

    Graph augmented_;
    std::vector<int> rank_;
    std::vector<std::vector<Edge>> upward_;
    std::vector<std::vector<Edge>> backward_;
    long long num_upward_edges_ = 0;
    long long num_backward_edges_ = 0;
};

}  // namespace ch

#endif  // CH_CH_GRAPH_HPP