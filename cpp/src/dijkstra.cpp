// Dijkstra's shortest-path algorithm implemented for both heap types.
// Uses dist[] and parent[] arrays, with the heap storing the current minimum distance.
// Binary heap: O((V + E) log V), Fibonacci heap: O(E + V log V) amortised; space O(V).

#include "ch/dijkstra.hpp"

#include <stdexcept>
#include <string>

#include "ch/binary_heap.hpp"
#include "ch/fibonacci_heap.hpp"

namespace ch {

namespace {

void check_query_nodes(const Graph& graph, int source, int target, const char* algorithm) {
    if (!graph.has_node(source)) {
        throw std::out_of_range(std::string(algorithm) + ": source " + std::to_string(source) +
                                " is not a node of the graph");
    }
    if (target != -1 && !graph.has_node(target)) {
        throw std::out_of_range(std::string(algorithm) + ": target " + std::to_string(target) +
                                " is not a node of the graph");
    }
}

template <typename Heap>
ShortestPathResult run_dijkstra(const Graph& graph, int source, int target) {
    int n = graph.num_nodes();

    ShortestPathResult result;
    result.source = source;
    result.distance.assign(n, kInfinity);
    result.parent.assign(n, -1);
    std::vector<bool> settled(n, false);

    Heap heap(n);
    result.distance[source] = 0;
    heap.push(source, 0);

    while (!heap.empty()) {
        int u = heap.pop_min();
        settled[u] = true;
        result.nodes_settled++;

        if (u == target) {
            break;  // target's distance is final; no need to explore further
        }

        for (const Edge& edge : graph.out_edges(u)) {
            int v = edge.to;
            if (settled[v]) {
                continue;  // v's distance is already final
            }
            Weight candidate = result.distance[u] + edge.weight;
            if (candidate < result.distance[v]) {
                result.distance[v] = candidate;
                result.parent[v] = u;
                if (heap.contains(v)) {
                    heap.decrease_key(v, candidate);
                } else {
                    heap.push(v, candidate);
                }
            }
        }
    }
    return result;
}

}  // namespace

ShortestPathResult dijkstra(const Graph& graph, int source, int target, HeapType heap_type) {
    check_query_nodes(graph, source, target, "dijkstra");
    if (heap_type == HeapType::Fibonacci) {
        return run_dijkstra<FibonacciHeap>(graph, source, target);
    }
    return run_dijkstra<BinaryHeap>(graph, source, target);
}

std::vector<int> extract_path(const ShortestPathResult& result, int target) {
    std::vector<int> path;
    if (target < 0 || target >= static_cast<int>(result.distance.size()) ||
        result.distance[target] >= kInfinity) {
        return path;  // not reached: no path
    }

    // Walk backwards from target to source using parent links ...
    for (int v = target; v != -1; v = result.parent[v]) {
        path.push_back(v);
    }
    // ... then reverse in place so the path goes source -> target.
    int left = 0;
    int right = static_cast<int>(path.size()) - 1;
    while (left < right) {
        int temp = path[left];
        path[left] = path[right];
        path[right] = temp;
        left++;
        right--;
    }
    return path;
}

}  // namespace ch
