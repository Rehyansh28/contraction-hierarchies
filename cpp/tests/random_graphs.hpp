// Random graph generators used for testing Dijkstra, A*, and CH.
// Includes basic random, geometric, and grid-like road graphs with fixed seeds.
// Grid generation is O(rows·cols); other graphs are O(n + m·d) time and O(n + m) space.

#ifndef CH_TEST_RANDOM_GRAPHS_HPP
#define CH_TEST_RANDOM_GRAPHS_HPP

#include <cmath>
#include <random>

#include "ch/astar.hpp"
#include "ch/graph.hpp"

namespace test {

inline ch::Graph make_random_graph(int num_nodes, int num_edges, unsigned seed, int max_weight) {
    std::mt19937 generator(seed);
    std::uniform_int_distribution<int> pick_node(0, num_nodes - 1);
    std::uniform_int_distribution<int> pick_weight(0, max_weight);

    ch::Graph graph;
    for (int i = 0; i < num_nodes; i++) {
        graph.add_node(1000 + i, 0.0, 0.0);
    }
    for (int k = 0; k < num_edges; k++) {
        int from = pick_node(generator);
        int to = pick_node(generator);
        int weight = pick_weight(generator);
        if (from != to) {
            graph.add_edge_keep_min(from, to, weight);
        }
    }
    return graph;
}

inline ch::Graph make_random_geometric_graph(int num_nodes, int num_edges, unsigned seed, int max_extra) {
    std::mt19937 generator(seed);
    std::uniform_int_distribution<int> pick_node(0, num_nodes - 1);
    std::uniform_int_distribution<int> pick_extra(0, max_extra);
    std::uniform_real_distribution<double> pick_offset(0.0, 0.1);  // 0.1 degree ≈ 11 km

    ch::Graph graph;
    for (int i = 0; i < num_nodes; i++) {
        graph.add_node(1000 + i, 26.40 + pick_offset(generator), 73.00 + pick_offset(generator));
    }
    for (int k = 0; k < num_edges; k++) {
        int from = pick_node(generator);
        int to = pick_node(generator);
        int extra = pick_extra(generator);
        if (from == to) {
            continue;
        }
        const ch::Node& a = graph.node(from);
        const ch::Node& b = graph.node(to);
        double straight_line = ch::haversine_metres(a.lat, a.lon, b.lat, b.lon);
        ch::Weight weight = static_cast<ch::Weight>(std::ceil(straight_line)) + extra;
        graph.add_edge_keep_min(from, to, weight);
    }
    return graph;
}

// rows x cols grid; each street segment is two-way (70%), one-way in a random
// direction (20%) or missing (10%). Weight = ceil(haversine) + random extra.
inline ch::Graph make_random_grid_road_graph(int rows, int cols, unsigned seed) {
    std::mt19937 generator(seed);
    std::uniform_int_distribution<int> pick_percent(0, 99);
    std::uniform_int_distribution<int> pick_extra(0, 60);

    ch::Graph graph;
    for (int r = 0; r < rows; r++) {
        for (int c = 0; c < cols; c++) {
            graph.add_node(1000 + r * cols + c, 26.40 + r * 0.001, 73.00 + c * 0.001);
        }
    }
    for (int r = 0; r < rows; r++) {
        for (int c = 0; c < cols; c++) {
            int v = r * cols + c;
            int neighbours[2] = {c + 1 < cols ? v + 1 : -1, r + 1 < rows ? v + cols : -1};
            for (int x : neighbours) {
                if (x == -1) continue;
                int kind = pick_percent(generator);
                if (kind < 10) continue;  // missing street
                const ch::Node& a = graph.node(v);
                const ch::Node& b = graph.node(x);
                ch::Weight base = static_cast<ch::Weight>(std::ceil(ch::haversine_metres(a.lat, a.lon, b.lat, b.lon)));
                ch::Weight weight = base + pick_extra(generator);
                if (kind < 80) {  // two-way
                    graph.add_edge_keep_min(v, x, weight);
                    graph.add_edge_keep_min(x, v, weight);
                } else if (kind < 90) {
                    graph.add_edge_keep_min(v, x, weight);  // one-way
                } else {
                    graph.add_edge_keep_min(x, v, weight);  // one-way, other direction
                }
            }
        }
    }
    return graph;
}

}  // namespace test

#endif  // CH_TEST_RANDOM_GRAPHS_HPP
