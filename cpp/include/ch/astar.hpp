// A* search using a Haversine-based heuristic.
// Uses f(v) = g(v) + h(v) to guide the search toward the target.
// The heuristic is admissible and consistent; worst-case complexity matches Dijkstra.

#ifndef CH_ASTAR_HPP
#define CH_ASTAR_HPP

#include "ch/dijkstra.hpp"
#include "ch/graph.hpp"

namespace ch {

// Mean Earth radius used everywhere in this project (metres).
constexpr double kEarthRadiusMetres = 6371000.0;

// Pi, defined here because M_PI is not part of standard C++ (MSVC does not
// provide it by default). Same digits as the literal used before.
constexpr double kPi = 3.14159265358979323846;

// Great-circle distance in metres between two (latitude, longitude) points in degrees.
double haversine_metres(double lat1, double lon1, double lat2, double lon2);

// The A* heuristic: floor of the haversine distance from node v to node target.
Weight astar_heuristic(const Graph& graph, int v, int target);

// Shortest path from source to target using A*.
ShortestPathResult astar(const Graph& graph, int source, int target,
                         HeapType heap_type = HeapType::Binary);

}  // namespace ch

#endif  // CH_ASTAR_HPP
