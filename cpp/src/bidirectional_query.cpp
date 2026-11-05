// bidirectional_query.cpp - CH query, then unpack the shortcuts
// run(s, t): reset, df[s] = 0, db[t] = 0, settle the side with the smaller key while key < best
#include "ch/bidirectional_query.hpp"

#include <stdexcept>
#include <string>

#include "ch/contraction.hpp"

namespace ch {

CHQuery::CHQuery(const CHGraph& graph)
    : graph_(graph), forward_heap_(graph.num_nodes()), backward_heap_(graph.num_nodes()) {
    int n = graph.num_nodes();
    forward_distance_.assign(n, kInfinity);
    backward_distance_.assign(n, kInfinity);
    forward_parent_.assign(n, -1);
    backward_parent_.assign(n, -1);
}

void CHQuery::reset() {
    for (int v : touched_) {
        forward_distance_[v] = kInfinity;
        backward_distance_[v] = kInfinity;
        forward_parent_[v] = -1;
        backward_parent_[v] = -1;
    }
    touched_.clear();
    forward_heap_.clear();
    backward_heap_.clear();
}

void CHQuery::settle_one(bool forward, Weight& best, int& meeting_node, int& settled) {
    BinaryHeap& heap = forward ? forward_heap_ : backward_heap_;
    std::vector<Weight>& distance = forward ? forward_distance_ : backward_distance_;
    std::vector<int>& parent = forward ? forward_parent_ : backward_parent_;
    const std::vector<Weight>& other_distance = forward ? backward_distance_ : forward_distance_;

    int u = heap.pop_min();
    settled++;

    const std::vector<Edge>& edges = forward ? graph_.upward_edges(u) : graph_.backward_edges(u);
    for (const Edge& edge : edges) {
        int x = edge.to;  // higher rank
        Weight candidate = distance[u] + edge.weight;
        if (candidate < distance[x]) {
            if (forward_distance_[x] == kInfinity && backward_distance_[x] == kInfinity) {
                touched_.push_back(x);  // first touch
            }
            distance[x] = candidate;
            parent[x] = u;
            if (heap.contains(x)) {
                heap.decrease_key(x, candidate);
            } else {
                heap.push(x, candidate);
            }
            // both sides reached x, so s ~> x ~> t is a real path
            if (other_distance[x] != kInfinity && candidate + other_distance[x] < best) {
                best = candidate + other_distance[x];
                meeting_node = x;
            }
        }
    }
}

CHQueryResult CHQuery::run(int source, int target, bool want_route) {
    if (source < 0 || source >= graph_.num_nodes()) {
        throw std::out_of_range("CHQuery: source " + std::to_string(source) + " is not a node");
    }
    if (target < 0 || target >= graph_.num_nodes()) {
        throw std::out_of_range("CHQuery: target " + std::to_string(target) + " is not a node");
    }
    reset();

    CHQueryResult result;
    Weight best = kInfinity;
    int meeting_node = -1;

    forward_distance_[source] = 0;
    backward_distance_[target] = 0;
    touched_.push_back(source);
    touched_.push_back(target);
    forward_heap_.push(source, 0);
    backward_heap_.push(target, 0);
    if (source == target) {
        best = 0;
        meeting_node = source;
    }

    while (true) {
        bool forward_active = !forward_heap_.empty() && forward_heap_.min_key() < best;
        bool backward_active = !backward_heap_.empty() && backward_heap_.min_key() < best;
        if (!forward_active && !backward_active) {
            break;  // can't beat best anymore
        }
        // settle the side with the smaller key
        bool go_forward = forward_active &&
                          (!backward_active || forward_heap_.min_key() <= backward_heap_.min_key());
        settle_one(go_forward, best, meeting_node, result.nodes_settled);
    }

    result.distance = best;
    result.meeting_node = meeting_node;
    if (want_route && best != kInfinity) {
        result.route = build_route(source, target, meeting_node);
    }
    return result;
}

std::vector<int> CHQuery::build_route(int source, int target, int meeting_node) const {
    // path in the augmented graph: source ... meeting_node ... target
    std::vector<int> up_part;  // meeting_node back to source, reversed later
    for (int v = meeting_node; v != -1; v = forward_parent_[v]) {
        up_part.push_back(v);
        if (v == source) break;
    }
    std::vector<int> hierarchy_path;
    for (int k = static_cast<int>(up_part.size()) - 1; k >= 0; k--) {
        hierarchy_path.push_back(up_part[k]);
    }
    for (int v = meeting_node; v != target;) {
        v = backward_parent_[v];
        hierarchy_path.push_back(v);
    }

    // unpack every edge into original roads
    std::vector<int> route;
    route.push_back(hierarchy_path[0]);
    for (size_t k = 0; k + 1 < hierarchy_path.size(); k++) {
        std::vector<int> piece = unpack_edge(graph_.augmented_graph(), hierarchy_path[k], hierarchy_path[k + 1]);
        for (size_t j = 1; j < piece.size(); j++) {
            route.push_back(piece[j]);
        }
    }
    return route;
}

}  // namespace ch