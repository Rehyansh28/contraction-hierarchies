// Tests A* and the Haversine heuristic for correctness.
// Covers known Haversine values, admissibility/consistency, both heaps,
// comparison with Dijkstra, random graphs, and common edge cases.

#include <cmath>
#include <string>
#include <vector>

#include "ch/astar.hpp"
#include "ch/dijkstra.hpp"
#include "ch/graph.hpp"
#include "ch/io.hpp"
#include "random_graphs.hpp"
#include "test_helpers.hpp"

namespace {

const int A = 0, B = 1, E = 4, I = 8, J = 9;

std::string data_dir = "data/samples";

ch::Graph load_tiny_graph() {
    return ch::load_graph_csv(data_dir + "/tiny_nodes.csv", data_dir + "/tiny_edges.csv");
}

std::string heap_name(ch::HeapType heap_type) {
    return heap_type == ch::HeapType::Binary ? "BinaryHeap" : "FibonacciHeap";
}

int index_of_osm_id(const ch::Graph& graph, long long osm_id) {
    for (int v = 0; v < graph.num_nodes(); v++) {
        if (graph.node(v).osm_id == osm_id) return v;
    }
    return -1;
}


void test_haversine() {
    test::section("haversine_metres");
    test::check(ch::haversine_metres(26.48, 73.10, 26.48, 73.10) == 0.0, "same point gives 0");

    double one_degree = ch::kEarthRadiusMetres * ch::kPi / 180.0;  // about 111194.93 m
    double measured = ch::haversine_metres(10.0, 20.0, 11.0, 20.0);
    test::check(std::fabs(measured - one_degree) < 1e-6, "1 degree of latitude = R * pi / 180 (about 111194.93 m)");

    double forward = ch::haversine_metres(26.480, 73.100, 26.470, 73.110);
    double backward = ch::haversine_metres(26.470, 73.110, 26.480, 73.100);
    test::check(std::fabs(forward - backward) < 1e-9, "symmetric: d(p, q) == d(q, p)");

    double a_to_b = ch::haversine_metres(26.480, 73.100, 26.480, 73.105);
    test::check(std::fabs(a_to_b - 497.6) < 0.1, "A -> B is about 497.6 m (Phase 1 table)");
}

void test_heuristic_admissible_and_consistent() {
    test::section("Heuristic on the tiny graph, for every target");
    ch::Graph graph = load_tiny_graph();
    int n = graph.num_nodes();
    int inconsistent_edges = 0;
    int overestimates = 0;
    int nonzero_at_target = 0;

    for (int target = 0; target < n; target++) {
        if (ch::astar_heuristic(graph, target, target) != 0) nonzero_at_target++;

        // Consistency: h(u) <= w(u, v) + h(v) for every edge u -> v.
        for (int u = 0; u < n; u++) {
            for (const ch::Edge& edge : graph.out_edges(u)) {
                if (ch::astar_heuristic(graph, u, target) >
                    edge.weight + ch::astar_heuristic(graph, edge.to, target)) {
                    inconsistent_edges++;
                }
            }
        }
        // Admissibility: h(v) <= true distance v -> target (whenever reachable).
        for (int v = 0; v < n; v++) {
            ch::Weight true_distance = ch::dijkstra(graph, v, target).distance[target];
            if (true_distance != ch::kInfinity && ch::astar_heuristic(graph, v, target) > true_distance) {
                overestimates++;
            }
        }
    }
    test::check_equal(nonzero_at_target, 0, "targets where h(target) != 0");
    test::check_equal(inconsistent_edges, 0, "(edge, target) combinations violating h(u) <= w + h(v)");
    test::check_equal(overestimates, 0, "(node, target) pairs where h overestimates the true distance");
}

void test_expected_distances_file(ch::HeapType heap_type) {
    test::section(heap_name(heap_type) + ": A* on hand-computed tiny_expected_distances.csv");
    ch::Graph graph = load_tiny_graph();
    std::vector<ch::ExpectedDistance> rows = ch::load_expected_distances(data_dir + "/tiny_expected_distances.csv");

    for (const ch::ExpectedDistance& row : rows) {
        int s = index_of_osm_id(graph, row.source_osm_id);
        int t = index_of_osm_id(graph, row.target_osm_id);
        ch::Weight expected = (row.distance == -1) ? ch::kInfinity : row.distance;
        ch::Weight got = ch::astar(graph, s, t, heap_type).distance[t];

        std::string label = std::to_string(row.source_osm_id) + " -> " + std::to_string(row.target_osm_id) +
                            " (expected " + (row.distance == -1 ? std::string("unreachable") : std::to_string(row.distance)) + ")";
        test::check(got == expected, label);
    }
}

void test_matches_dijkstra_on_tiny_graph(ch::HeapType heap_type) {
    test::section(heap_name(heap_type) + ": A* == Dijkstra for all 100 pairs of the tiny graph");
    ch::Graph graph = load_tiny_graph();
    int mismatches = 0;
    long long astar_settled = 0;
    long long dijkstra_settled = 0;

    for (int s = 0; s < graph.num_nodes(); s++) {
        for (int t = 0; t < graph.num_nodes(); t++) {
            ch::ShortestPathResult a = ch::astar(graph, s, t, heap_type);
            ch::ShortestPathResult d = ch::dijkstra(graph, s, t, heap_type);
            if (a.distance[t] != d.distance[t]) mismatches++;
            astar_settled += a.nodes_settled;
            dijkstra_settled += d.nodes_settled;
        }
    }
    test::check_equal(mismatches, 0, "pairs where A* and Dijkstra disagree");
    std::cout << "  (info, not asserted: total nodes settled over 100 queries - A*: " << astar_settled
              << ", Dijkstra with early stop: " << dijkstra_settled << ")\n";

    std::vector<int> path = ch::extract_path(ch::astar(graph, A, J, heap_type), J);
    test::check(path == std::vector<int>({A, B, E, I, J}), "A* finds the A -> J path A, B, E, I, J");
}

void test_edge_cases(ch::HeapType heap_type) {
    test::section(heap_name(heap_type) + ": edge cases");
    ch::Graph graph = load_tiny_graph();

    ch::ShortestPathResult from_sink = ch::astar(graph, J, A, heap_type);
    test::check(from_sink.distance[A] == ch::kInfinity, "J -> A unreachable gives kInfinity");
    test::check(ch::extract_path(from_sink, A).empty(), "J -> A path is empty");

    ch::ShortestPathResult same = ch::astar(graph, B, B, heap_type);
    test::check(same.distance[B] == 0 && same.nodes_settled == 1, "B -> B: distance 0, 1 node settled");

    test::check_throws([&]() { ch::astar(graph, -1, A, heap_type); }, "invalid source throws");
    test::check_throws([&]() { ch::astar(graph, A, 10, heap_type); }, "invalid target throws");
    test::check_throws([&]() { ch::astar(graph, A, -1, heap_type); }, "target -1 is not allowed for A*");

    // All nodes at the same place: h = 0 everywhere, so A* behaves like Dijkstra.
    ch::Graph same_place;
    for (int i = 0; i < 3; i++) same_place.add_node(i, 5.0, 5.0);
    same_place.add_edge(0, 1, 4);
    same_place.add_edge(1, 2, 4);
    same_place.add_edge(0, 2, 10);
    test::check_equal(ch::astar(same_place, 0, 2, heap_type).distance[2], 8, "identical coordinates (h = 0) still correct");
}

void test_random_geometric_graphs() {
    test::section("40 random geometric graphs: A* (both heaps) vs Dijkstra, every pair");
    int pairs_checked = 0;
    int mismatches = 0;
    int unreachable_pairs = 0;
    long long astar_settled = 0;
    long long dijkstra_settled = 0;

    for (int g = 0; g < 40; g++) {
        int n = 1 + (g * 3) % 60;
        int m = (g % 4 == 0) ? n : 3 * n;
        ch::Graph graph = test::make_random_geometric_graph(n, m, 5000u + g, 2000);

        for (int s = 0; s < n; s++) {
            ch::ShortestPathResult reference = ch::dijkstra(graph, s);
            for (int t = 0; t < n; t++) {
                pairs_checked++;
                if (reference.distance[t] == ch::kInfinity) unreachable_pairs++;
                ch::ShortestPathResult binary = ch::astar(graph, s, t, ch::HeapType::Binary);
                ch::ShortestPathResult fibonacci = ch::astar(graph, s, t, ch::HeapType::Fibonacci);
                if (binary.distance[t] != reference.distance[t] ||
                    fibonacci.distance[t] != reference.distance[t]) {
                    mismatches++;
                }
                astar_settled += binary.nodes_settled;
                dijkstra_settled += ch::dijkstra(graph, s, t).nodes_settled;
            }
        }
    }
    std::cout << "  (checked " << pairs_checked << " pairs, of which " << unreachable_pairs << " unreachable)\n";
    test::check_equal(mismatches, 0, "pairs where A* disagrees with Dijkstra");
    std::cout << "  (info, not asserted: total nodes settled - A*: " << astar_settled
              << ", Dijkstra with early stop: " << dijkstra_settled << ")\n";
}

}  // namespace

int main(int argc, char* argv[]) {
    if (argc > 1) {
        data_dir = argv[1];
    }
    try {
        test_haversine();
        test_heuristic_admissible_and_consistent();
        const ch::HeapType heaps[2] = {ch::HeapType::Binary, ch::HeapType::Fibonacci};
        for (ch::HeapType heap_type : heaps) {
            test_expected_distances_file(heap_type);
            test_matches_dijkstra_on_tiny_graph(heap_type);
            test_edge_cases(heap_type);
        }
        test_random_geometric_graphs();
    } catch (const std::exception& error) {
        test::check(false, std::string("unexpected exception: ") + error.what());
    }
    return test::finish("test_astar");
}
