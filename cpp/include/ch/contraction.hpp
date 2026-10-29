// contraction.hpp - witness search, shortcuts, contraction
// for u->v->x add a shortcut u->x only if no other path u~>x (without v) is as short
#ifndef CH_CONTRACTION_HPP
#define CH_CONTRACTION_HPP

#include <vector>

#include "ch/binary_heap.hpp"
#include "ch/dijkstra.hpp"  // HeapType
#include "ch/fibonacci_heap.hpp"
#include "ch/graph.hpp"

namespace ch {

struct Shortcut {
    int from = -1;
    int to = -1;
    Weight weight = 0;
    int via = -1;  // node the shortcut skips
};

// heap op counts, only for measuring
struct HeapOperationCounts {
    long long searches = 0;  // searches that ran
    long long push = 0;
    long long pop_min = 0;
    long long decrease_key = 0;
};

struct ContractionOptions {
    // witness search stops after this many settled nodes (smaller = faster, maybe more shortcuts)
    int max_settled_nodes = 1000;
    // priority = w1 * edge difference + w2 * contracted neighbours
    int edge_difference_weight = 1;
    int deleted_neighbours_weight = 1;
    // heap for the witness searches
    HeapType witness_heap = HeapType::Binary;
};

// graph of nodes not contracted yet
class ContractionGraph {
public:
    explicit ContractionGraph(const Graph& original);

    int num_nodes() const;
    bool is_contracted(int v) const;
    const std::vector<Edge>& out_edges(int v) const;  // v -> x
    const std::vector<Edge>& in_edges(int v) const;  // u -> v, stored with .to = u
    int contracted_neighbours(int v) const;

    // adds the shortcuts, removes v
    void contract(int v, const std::vector<Shortcut>& shortcuts);

    // remaining graph as a Graph (for tests)
    Graph remaining_graph() const;

private:
    void add_or_lower_edge(int from, int to, Weight weight, int via);
    static void remove_edge_to(std::vector<Edge>& edges, int node);
    void check_node(int v, const char* caller) const;

    std::vector<Node> nodes_;
    std::vector<std::vector<Edge>> out_;
    std::vector<std::vector<Edge>> in_;
    std::vector<bool> contracted_;
    std::vector<int> contracted_neighbours_;
    std::vector<int> neighbour_mark_;  // avoid counting twice
    int mark_stamp_ = 0;
};

// small dijkstra for witness paths
class WitnessSearch {
public:
    explicit WitnessSearch(int num_nodes, HeapType queue_type = HeapType::Binary);

    // dijkstra from source that skips 'excluded', stops at max_distance or max_settled
    void run(const ContractionGraph& graph, int source, int excluded, Weight max_distance,
             int max_settled);

    // distance found in the last search, kInfinity if not reached
    Weight distance(int v) const;
    int settled_count() const;
    HeapType heap_type() const;
    // totals
    const HeapOperationCounts& operation_counts() const;

private:
    HeapType heap_type_;
    BinaryHeap binary_heap_;  // only one of these two heaps is used
    FibonacciHeap fibonacci_heap_;
    std::vector<Weight> distance_;
    std::vector<int> touched_;  // touched nodes, only these get reset
    int settled_count_ = 0;
    HeapOperationCounts counts_;
};

// shortcuts needed if v is contracted now
std::vector<Shortcut> find_shortcuts(const ContractionGraph& graph, int v, WitnessSearch& search,
                                     const ContractionOptions& options);

struct ContractionResult {
    std::vector<int> order;  // order[i] = i-th contracted node
    std::vector<int> rank;  // rank[v] = place of v in order
    Graph augmented_graph;  // original edges + shortcuts
    std::vector<Shortcut> shortcuts;
    HeapOperationCounts witness_operations;  // heap ops of the witness searches
};

// contracts the nodes in this order
ContractionResult contract_in_order(const Graph& graph, const std::vector<int>& order,
                                    const ContractionOptions& options = ContractionOptions());

// full preprocessing, order from the edge difference priority
ContractionResult build_contraction_hierarchy(const Graph& graph,
                                              const ContractionOptions& options = ContractionOptions());

// turns an edge into the original road path
std::vector<int> unpack_edge(const Graph& augmented_graph, int from, int to);

}  // namespace ch

#endif  // CH_CONTRACTION_HPP