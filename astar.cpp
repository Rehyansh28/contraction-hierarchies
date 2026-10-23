/* A* search using f(v) = g(v) + h(v), where h(v) is the Haversine distance to the target.
The heuristic is computed once and cached.
Uses the same heap interface as Dijkstra; complexity is unchanged.
*/

#include "ch/astar.hpp"

#include <cmath>
#include <stdexcept>
#include <string>
#include <vector>

#include "ch/binary_heap.hpp"
#include "ch/fibonacci_heap.hpp"

namespace ch {

double haversine_metres(double lat1, double lon1, double lat2, double lon2) {
    const double degrees_to_radians = kPi / 180.0;
    double phi1 = lat1 * degrees_to_radians;
    double phi2 = lat2 * degrees_to_radians;
    double delta_phi = (lat2 - lat1) * degrees_to_radians;
    double delta_lambda = (lon2 - lon1) * degrees_to_radians;

    double sin_half_dphi = std::sin(delta_phi / 2.0);
    double sin_half_dlambda = std::sin(delta_lambda / 2.0);
    double a = sin_half_dphi * sin_half_dphi +
               std::cos(phi1) * std::cos(phi2) * sin_half_dlambda * sin_half_dlambda;

    double root = std::sqrt(a);
    if (root > 1.0) {
        root = 1.0;  // guard against rounding just above 1
    }
    return 2.0 * kEarthRadiusMetres * std::asin(root);
}

Weight astar_heuristic(const Graph& graph, int v, int target) {
    const Node& from = graph.node(v);
    const Node& to = graph.node(target);
    double straight_line = haversine_metres(from.lat, from.lon, to.lat, to.lon);
    return static_cast<Weight>(std::floor(straight_line));  // round DOWN: never overestimate
}

namespace {

template <typename Heap>
ShortestPathResult run_astar(const Graph& graph, int source, int target) {
    int n = graph.num_nodes();

    ShortestPathResult result;
    result.source = source;
    result.distance.assign(n, kInfinity);  // g values
    result.parent.assign(n, -1);
    std::vector<bool> settled(n, false);
    std::vector<Weight> heuristic(n, -1);  // -1 = not computed yet

    Heap heap(n);
    heuristic[source] = astar_heuristic(graph, source, target);
    result.distance[source] = 0;
    heap.push(source, heuristic[source]);

    while (!heap.empty()) {
        int u = heap.pop_min();
        settled[u] = true;
        result.nodes_settled++;

        if (u == target) {
            break;
        }

        for (const Edge& edge : graph.out_edges(u)) {
            int v = edge.to;
            if (settled[v]) {
                continue;
            }
            Weight candidate = result.distance[u] + edge.weight;
            if (candidate < result.distance[v]) {
                result.distance[v] = candidate;
                result.parent[v] = u;

                if (heuristic[v] == -1) {
                    heuristic[v] = astar_heuristic(graph, v, target);
                }
                Weight priority = candidate + heuristic[v];  // f = g + h

                if (heap.contains(v)) {
                    heap.decrease_key(v, priority);
                } else {
                    heap.push(v, priority);
                }
            }
        }
    }
    return result;
}

}  // namespace

ShortestPathResult astar(const Graph& graph, int source, int target, HeapType heap_type) {
    if (!graph.has_node(source)) {
        throw std::out_of_range("astar: source " + std::to_string(source) + " is not a node of the graph");
    }
    if (!graph.has_node(target)) {
        throw std::out_of_range("astar: target " + std::to_string(target) + " is not a node of the graph");
    }
    if (heap_type == HeapType::Fibonacci) {
        return run_astar<FibonacciHeap>(graph, source, target);
    }
    return run_astar<BinaryHeap>(graph, source, target);
}

}  // namespace ch
