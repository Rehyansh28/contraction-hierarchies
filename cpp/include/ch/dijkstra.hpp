// Dijkstra's shortest-path algorithm with optional early stopping at a target.
// Implemented for both BinaryHeap and FibonacciHeap through one common interface.
// Binary heap: O((V + E) log V), Fibonacci heap: O(E + V log V) amortised; space O(V).

#ifndef CH_DIJKSTRA_HPP
#define CH_DIJKSTRA_HPP

#include <vector>

#include "ch/graph.hpp"

namespace ch {

enum class HeapType { Binary, Fibonacci };

struct ShortestPathResult {
    int source = -1;
    std::vector<Weight> distance;  // distance[v] from source; kInfinity = not reached
    std::vector<int> parent;       // node before v on the shortest path; -1 for source / unreached
    int nodes_settled = 0;         // number of pop_min calls: a machine-independent measure of work
};

// Shortest paths from `source`. If target != -1, stops as soon as target is settled.
ShortestPathResult dijkstra(const Graph& graph, int source, int target = -1,
                            HeapType heap_type = HeapType::Binary);

// Nodes on the shortest path source -> ... -> target, or {} if target was not reached.
std::vector<int> extract_path(const ShortestPathResult& result, int target);

}  // namespace ch

#endif  // CH_DIJKSTRA_HPP
