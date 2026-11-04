// contraction.cpp
// main loop: pop smallest priority, recheck it (lazy update), contract, update neighbours
#include "ch/contraction.hpp"

#include <stdexcept>
#include <string>

#include "ch/node_ordering.hpp"

namespace ch {


ContractionGraph::ContractionGraph(const Graph& original) {
    int n = original.num_nodes();
    nodes_.resize(n);
    out_.resize(n);
    in_.resize(n);
    contracted_.assign(n, false);
    contracted_neighbours_.assign(n, 0);
    neighbour_mark_.assign(n, 0);

    for (int u = 0; u < n; u++) {
        nodes_[u] = original.node(u);
        for (const Edge& edge : original.out_edges(u)) {
            if (edge.to != u) {  // skip self-loops
                add_or_lower_edge(u, edge.to, edge.weight, edge.via);
            }
        }
    }
}

int ContractionGraph::num_nodes() const {
    return static_cast<int>(out_.size());
}

bool ContractionGraph::is_contracted(int v) const {
    check_node(v, "is_contracted");
    return contracted_[v];
}

const std::vector<Edge>& ContractionGraph::out_edges(int v) const {
    check_node(v, "out_edges");
    return out_[v];
}

const std::vector<Edge>& ContractionGraph::in_edges(int v) const {
    check_node(v, "in_edges");
    return in_[v];
}

int ContractionGraph::contracted_neighbours(int v) const {
    check_node(v, "contracted_neighbours");
    return contracted_neighbours_[v];
}

void ContractionGraph::add_or_lower_edge(int from, int to, Weight weight, int via) {
    for (Edge& edge : out_[from]) {
        if (edge.to == to) {
            if (weight < edge.weight) {  // cheaper, update both copies
                edge.weight = weight;
                edge.via = via;
                for (Edge& mirror : in_[to]) {
                    if (mirror.to == from) {
                        mirror.weight = weight;
                        mirror.via = via;
                        break;
                    }
                }
            }
            return;  // already there
        }
    }
    out_[from].push_back(Edge(to, weight, via));
    in_[to].push_back(Edge(from, weight, via));
}

void ContractionGraph::remove_edge_to(std::vector<Edge>& edges, int node) {
    for (size_t i = 0; i < edges.size(); i++) {
        if (edges[i].to == node) {
            edges[i] = edges.back();  // order doesn't matter
            edges.pop_back();
            return;
        }
    }
}

void ContractionGraph::contract(int v, const std::vector<Shortcut>& shortcuts) {
    check_node(v, "contract");
    if (contracted_[v]) {
        throw std::logic_error("contract: node " + std::to_string(v) + " is already contracted");
    }

    // check all shortcuts first
    for (const Shortcut& shortcut : shortcuts) {
        check_node(shortcut.from, "contract (shortcut.from)");
        check_node(shortcut.to, "contract (shortcut.to)");
        if (shortcut.from == v || shortcut.to == v || shortcut.from == shortcut.to ||
            contracted_[shortcut.from] || contracted_[shortcut.to] || shortcut.weight < 0) {
            throw std::invalid_argument("contract: invalid shortcut " + std::to_string(shortcut.from) +
                                        " -> " + std::to_string(shortcut.to));
        }
    }
    // add them
    for (const Shortcut& shortcut : shortcuts) {
        add_or_lower_edge(shortcut.from, shortcut.to, shortcut.weight, shortcut.via);
    }

    // remove v and its edges
    mark_stamp_++;
    for (const Edge& incoming : in_[v]) {
        int u = incoming.to;
        remove_edge_to(out_[u], v);
        if (neighbour_mark_[u] != mark_stamp_) {
            neighbour_mark_[u] = mark_stamp_;
            contracted_neighbours_[u]++;
        }
    }
    for (const Edge& outgoing : out_[v]) {
        int x = outgoing.to;
        remove_edge_to(in_[x], v);
        if (neighbour_mark_[x] != mark_stamp_) {
            neighbour_mark_[x] = mark_stamp_;
            contracted_neighbours_[x]++;
        }
    }
    in_[v].clear();
    out_[v].clear();
    contracted_[v] = true;
}

Graph ContractionGraph::remaining_graph() const {
    Graph graph;
    for (const Node& node : nodes_) {
        graph.add_node(node.osm_id, node.lat, node.lon);
    }
    for (int u = 0; u < num_nodes(); u++) {
        for (const Edge& edge : out_[u]) {
            graph.add_edge(u, edge.to, edge.weight, edge.via);
        }
    }
    return graph;
}

void ContractionGraph::check_node(int v, const char* caller) const {
    if (v < 0 || v >= num_nodes()) {
        throw std::out_of_range(std::string("ContractionGraph::") + caller + ": node " + std::to_string(v) +
                                " is out of range");
    }
}


namespace {

// witness search for both heaps, returns number of settled nodes
template <typename Heap>
int run_witness_dijkstra(const ContractionGraph& graph, Heap& heap, std::vector<Weight>& distance,
                         std::vector<int>& touched, int source, int excluded, Weight max_distance,
                         int max_settled, HeapOperationCounts& counts) {
    int settled = 0;
    distance[source] = 0;
    touched.push_back(source);
    heap.push(source, 0);
    counts.push++;

    while (!heap.empty()) {
        if (heap.min_key() > max_distance) {
            break;  // the rest is too far to matter
        }
        if (settled >= max_settled) {
            break;  // budget over, only costs extra shortcuts
        }
        int u = heap.pop_min();
        counts.pop_min++;
        settled++;

        for (const Edge& edge : graph.out_edges(u)) {
            int x = edge.to;
            if (x == excluded) {
                continue;  // must not go through the contracted node
            }
            Weight candidate = distance[u] + edge.weight;
            if (candidate < distance[x]) {
                if (distance[x] == kInfinity) {
                    touched.push_back(x);
                }
                distance[x] = candidate;
                if (heap.contains(x)) {
                    heap.decrease_key(x, candidate);
                    counts.decrease_key++;
                } else {
                    heap.push(x, candidate);
                    counts.push++;
                }
            }
        }
    }
    return settled;
}

}  // namespace

WitnessSearch::WitnessSearch(int num_nodes, HeapType queue_type)
    : heap_type_(queue_type),
      binary_heap_(queue_type == HeapType::Binary ? num_nodes : 0),
      fibonacci_heap_(queue_type == HeapType::Fibonacci ? num_nodes : 0) {
    distance_.assign(static_cast<size_t>(num_nodes), kInfinity);
}

void WitnessSearch::run(const ContractionGraph& graph, int source, int excluded, Weight max_distance,
                        int max_settled) {
    // reset only what the last search touched
    for (int v : touched_) {
        distance_[v] = kInfinity;
    }
    touched_.clear();
    binary_heap_.clear();
    fibonacci_heap_.clear();
    settled_count_ = 0;

    if (max_settled <= 0) {
        return;  // nothing to search
    }
    counts_.searches++;
    if (heap_type_ == HeapType::Fibonacci) {
        settled_count_ = run_witness_dijkstra(graph, fibonacci_heap_, distance_, touched_, source, excluded,
                                              max_distance, max_settled, counts_);
    } else {
        settled_count_ = run_witness_dijkstra(graph, binary_heap_, distance_, touched_, source, excluded,
                                              max_distance, max_settled, counts_);
    }
}

Weight WitnessSearch::distance(int v) const {
    return distance_[v];
}

int WitnessSearch::settled_count() const {
    return settled_count_;
}

HeapType WitnessSearch::heap_type() const {
    return heap_type_;
}

const HeapOperationCounts& WitnessSearch::operation_counts() const {
    return counts_;
}


std::vector<Shortcut> find_shortcuts(const ContractionGraph& graph, int v, WitnessSearch& search,
                                     const ContractionOptions& options) {
    if (graph.is_contracted(v)) {
        throw std::logic_error("find_shortcuts: node " + std::to_string(v) + " is already contracted");
    }
    std::vector<Shortcut> shortcuts;
    const std::vector<Edge>& incoming = graph.in_edges(v);
    const std::vector<Edge>& outgoing = graph.out_edges(v);

    for (const Edge& in_edge : incoming) {
        int u = in_edge.to;  // source of the edge is in .to

        // max distance worth searching
        Weight longest_out = -1;
        for (const Edge& out_edge : outgoing) {
            if (out_edge.to != u && out_edge.weight > longest_out) {
                longest_out = out_edge.weight;
            }
        }
        if (longest_out < 0) {
            continue;  // only neighbour is u
        }

        search.run(graph, u, v, in_edge.weight + longest_out, options.max_settled_nodes);

        for (const Edge& out_edge : outgoing) {
            int x = out_edge.to;
            if (x == u) {
                continue;  // would be a self-loop
            }
            Weight through_v = in_edge.weight + out_edge.weight;
            if (search.distance(x) > through_v) {  // no witness found
                Shortcut shortcut;
                shortcut.from = u;
                shortcut.to = x;
                shortcut.weight = through_v;
                shortcut.via = v;
                shortcuts.push_back(shortcut);
            }
        }
    }
    return shortcuts;
}

namespace {

// original edges (no self-loops, parallels merged) + shortcuts, cheapest per pair
Graph build_augmented_graph(const Graph& original, const std::vector<Shortcut>& shortcuts) {
    Graph augmented;
    for (int v = 0; v < original.num_nodes(); v++) {
        const Node& node = original.node(v);
        augmented.add_node(node.osm_id, node.lat, node.lon);
    }
    for (int u = 0; u < original.num_nodes(); u++) {
        for (const Edge& edge : original.out_edges(u)) {
            if (edge.to != u) {
                augmented.add_edge_keep_min(u, edge.to, edge.weight, edge.via);
            }
        }
    }
    for (const Shortcut& shortcut : shortcuts) {
        augmented.add_edge_keep_min(shortcut.from, shortcut.to, shortcut.weight, shortcut.via);
    }
    return augmented;
}

void record_contraction(ContractionResult& result, int v, const std::vector<Shortcut>& shortcuts) {
    result.rank[v] = static_cast<int>(result.order.size());
    result.order.push_back(v);
    for (const Shortcut& shortcut : shortcuts) {
        result.shortcuts.push_back(shortcut);
    }
}

}  // namespace

ContractionResult contract_in_order(const Graph& graph, const std::vector<int>& order,
                                    const ContractionOptions& options) {
    int n = graph.num_nodes();
    if (static_cast<int>(order.size()) != n) {
        throw std::invalid_argument("contract_in_order: order has " + std::to_string(order.size()) +
                                    " entries but the graph has " + std::to_string(n) + " nodes");
    }
    std::vector<bool> seen(n, false);
    for (int v : order) {
        if (v < 0 || v >= n || seen[v]) {
            throw std::invalid_argument("contract_in_order: order must list every node exactly once");
        }
        seen[v] = true;
    }

    ContractionGraph work(graph);
    WitnessSearch search(n, options.witness_heap);
    ContractionResult result;
    result.rank.assign(n, -1);

    for (int v : order) {
        std::vector<Shortcut> shortcuts = find_shortcuts(work, v, search, options);
        work.contract(v, shortcuts);
        record_contraction(result, v, shortcuts);
    }
    result.augmented_graph = build_augmented_graph(graph, result.shortcuts);
    result.witness_operations = search.operation_counts();
    return result;
}

ContractionResult build_contraction_hierarchy(const Graph& graph, const ContractionOptions& options) {
    int n = graph.num_nodes();
    ContractionGraph work(graph);
    WitnessSearch search(n, options.witness_heap);
    ContractionResult result;
    result.rank.assign(n, -1);

    // every node starts in the queue, binary heap since priorities can go up
    BinaryHeap queue(n);
    for (int v = 0; v < n; v++) {
        queue.push(v, contraction_priority(work, v, search, options));
    }

    std::vector<int> neighbours;
    std::vector<int> neighbour_seen(n, -1);  // neighbour_seen[u] == v means u is already counted

    while (!queue.empty()) {
        int v = queue.pop_min();

        // lazy update: recompute, if v isn't the best anymore push it back
        Weight current_priority = contraction_priority(work, v, search, options);
        if (!queue.empty() && current_priority > queue.min_key()) {
            queue.push(v, current_priority);
            continue;
        }

        // save neighbours before the edges are removed
        neighbours.clear();
        for (const Edge& edge : work.in_edges(v)) {
            if (neighbour_seen[edge.to] != v) {
                neighbour_seen[edge.to] = v;
                neighbours.push_back(edge.to);
            }
        }
        for (const Edge& edge : work.out_edges(v)) {
            if (neighbour_seen[edge.to] != v) {
                neighbour_seen[edge.to] = v;
                neighbours.push_back(edge.to);
            }
        }

        std::vector<Shortcut> shortcuts = find_shortcuts(work, v, search, options);
        work.contract(v, shortcuts);
        record_contraction(result, v, shortcuts);

        // neighbours' priorities changed
        for (int u : neighbours) {
            queue.update_key(u, contraction_priority(work, u, search, options));
        }
    }

    result.augmented_graph = build_augmented_graph(graph, result.shortcuts);
    result.witness_operations = search.operation_counts();
    return result;
}

std::vector<int> unpack_edge(const Graph& augmented_graph, int from, int to) {
    int position = augmented_graph.find_edge(from, to);
    if (position == -1) {
        throw std::invalid_argument("unpack_edge: no edge " + std::to_string(from) + " -> " + std::to_string(to));
    }
    int via = augmented_graph.out_edges(from)[position].via;
    if (via == -1) {
        return std::vector<int>({from, to});  // original road
    }
    if (via == from || via == to) {
        throw std::logic_error("unpack_edge: shortcut cannot go via its own endpoint");
    }

    // (from -> via) + (via -> to), each can be a shortcut again
    std::vector<int> path = unpack_edge(augmented_graph, from, via);
    std::vector<int> second_half = unpack_edge(augmented_graph, via, to);
    for (size_t k = 1; k < second_half.size(); k++) {  // skip via, already added
        path.push_back(second_half[k]);
    }
    return path;
}

}  // namespace ch