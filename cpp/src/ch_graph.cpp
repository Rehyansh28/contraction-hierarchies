// ch_graph.cpp - upward/backward lists, save/load
#include "ch/ch_graph.hpp"

#include <fstream>
#include <iomanip>
#include <stdexcept>
#include <string>

namespace ch {

CHGraph::CHGraph(const Graph& augmented, const std::vector<int>& node_rank)
    : augmented_(augmented), rank_(node_rank) {
    int n = augmented_.num_nodes();
    if (static_cast<int>(rank_.size()) != n) {
        throw std::invalid_argument("CHGraph: rank has " + std::to_string(rank_.size()) +
                                    " entries but the graph has " + std::to_string(n) + " nodes");
    }
    std::vector<bool> rank_used(n, false);
    for (int v = 0; v < n; v++) {
        if (rank_[v] < 0 || rank_[v] >= n || rank_used[rank_[v]]) {
            throw std::invalid_argument("CHGraph: rank must be a permutation of 0..n-1");
        }
        rank_used[rank_[v]] = true;
    }

    upward_.assign(n, std::vector<Edge>());
    backward_.assign(n, std::vector<Edge>());
    for (int u = 0; u < n; u++) {
        for (const Edge& edge : augmented_.out_edges(u)) {
            int x = edge.to;
            if (rank_[x] > rank_[u]) {
                upward_[u].push_back(edge);  // goes up
                num_upward_edges_++;
            } else {
                backward_[x].push_back(Edge(u, edge.weight, edge.via));  // reversed
                num_backward_edges_++;
            }
        }
    }
}

CHGraph::CHGraph(const ContractionResult& result) : CHGraph(result.augmented_graph, result.rank) {}

int CHGraph::num_nodes() const {
    return augmented_.num_nodes();
}

int CHGraph::rank(int v) const {
    check_node(v, "rank");
    return rank_[v];
}

const std::vector<Edge>& CHGraph::upward_edges(int u) const {
    check_node(u, "upward_edges");
    return upward_[u];
}

const std::vector<Edge>& CHGraph::backward_edges(int x) const {
    check_node(x, "backward_edges");
    return backward_[x];
}

const Graph& CHGraph::augmented_graph() const {
    return augmented_;
}

long long CHGraph::num_upward_edges() const {
    return num_upward_edges_;
}

long long CHGraph::num_backward_edges() const {
    return num_backward_edges_;
}

void CHGraph::save(const std::string& path) const {
    // binary mode so Windows doesn't write \r\n
    std::ofstream out(path, std::ios::binary);
    if (!out.is_open()) {
        throw std::runtime_error("CHGraph::save: cannot open " + path + " for writing");
    }
    out << "CH_GRAPH 1\n";
    out << num_nodes() << " " << augmented_.num_edges() << "\n";
    out << std::setprecision(10);  // enough digits for lat/lon
    for (int v = 0; v < num_nodes(); v++) {
        const Node& node = augmented_.node(v);
        out << node.osm_id << " " << node.lat << " " << node.lon << " " << rank_[v] << "\n";
    }
    for (int u = 0; u < num_nodes(); u++) {
        for (const Edge& edge : augmented_.out_edges(u)) {
            out << u << " " << edge.to << " " << edge.weight << " " << edge.via << "\n";
        }
    }
    if (!out) {
        throw std::runtime_error("CHGraph::save: error while writing " + path);
    }
}

CHGraph CHGraph::load(const std::string& path) {
    std::ifstream in(path);
    if (!in.is_open()) {
        throw std::runtime_error("CHGraph::load: cannot open " + path);
    }
    std::string magic;
    int version = 0;
    in >> magic >> version;
    if (magic != "CH_GRAPH" || version != 1) {
        throw std::runtime_error("CHGraph::load: " + path + " is not a CH_GRAPH version 1 file");
    }
    long long node_count = -1;
    long long edge_count = -1;
    in >> node_count >> edge_count;
    if (!in || node_count < 0 || edge_count < 0) {
        throw std::runtime_error("CHGraph::load: bad node/edge counts in " + path);
    }

    Graph augmented;
    std::vector<int> ranks(static_cast<size_t>(node_count), -1);
    for (long long v = 0; v < node_count; v++) {
        long long osm_id = 0;
        double lat = 0.0;
        double lon = 0.0;
        in >> osm_id >> lat >> lon >> ranks[static_cast<size_t>(v)];
        if (!in) {
            throw std::runtime_error("CHGraph::load: truncated node list in " + path);
        }
        augmented.add_node(osm_id, lat, lon);
    }
    for (long long e = 0; e < edge_count; e++) {
        int from = 0;
        int to = 0;
        Weight weight = 0;
        int via = 0;
        in >> from >> to >> weight >> via;
        if (!in) {
            throw std::runtime_error("CHGraph::load: truncated edge list in " + path);
        }
        if (!augmented.has_node(from) || !augmented.has_node(to) || (via != -1 && !augmented.has_node(via))) {
            throw std::runtime_error("CHGraph::load: edge " + std::to_string(e) + " uses an invalid node in " + path);
        }
        augmented.add_edge_keep_min(from, to, weight, via);
    }
    return CHGraph(augmented, ranks);  // ranks get checked
}

int CHGraph::find_node_by_osm_id(long long osm_id) const {
    for (int v = 0; v < num_nodes(); v++) {
        if (augmented_.node(v).osm_id == osm_id) {
            return v;
        }
    }
    return -1;
}

void CHGraph::check_node(int v, const char* caller) const {
    if (v < 0 || v >= num_nodes()) {
        throw std::out_of_range(std::string("CHGraph::") + caller + ": node " + std::to_string(v) +
                                " is out of range");
    }
}

}  // namespace ch