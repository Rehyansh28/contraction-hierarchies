// Tests Dijkstra with both heap implementations for correctness.
// Covers hand-computed results, paths, early stopping, edge cases,
// and random graphs by comparing against an independent Bellman–Ford reference.

#include <string>
#include <vector>

#include "ch/dijkstra.hpp"
#include "ch/graph.hpp"
#include "ch/io.hpp"
#include "random_graphs.hpp"
#include "test_helpers.hpp"

namespace {

const int A = 0, B = 1, C = 2, D = 3, E = 4, F = 5, G = 6, H = 7, I = 8, J = 9;

std::string data_dir = "data/samples";

ch::Graph load_tiny_graph() {
    return ch::load_graph_csv(data_dir + "/tiny_nodes.csv", data_dir + "/tiny_edges.csv");
}

std::string heap_name(ch::HeapType heap_type) {
    return heap_type == ch::HeapType::Binary ? "BinaryHeap" : "FibonacciHeap";
}

// Index of the node with this OSM id (linear scan; fine for test graphs).
int index_of_osm_id(const ch::Graph& graph, long long osm_id) {
    for (int v = 0; v < graph.num_nodes(); v++) {
        if (graph.node(v).osm_id == osm_id) return v;
    }
    return -1;
}

// Sum of edge weights along a path, or -1 if some consecutive pair has no edge.
long long path_weight(const ch::Graph& graph, const std::vector<int>& path) {
    long long total = 0;
    for (size_t k = 0; k + 1 < path.size(); k++) {
        int position = graph.find_edge(path[k], path[k + 1]);
        if (position == -1) return -1;
        total += graph.out_edges(path[k])[position].weight;
    }
    return total;
}

// Reference single-source shortest paths: Bellman–Ford.
std::vector<ch::Weight> bellman_ford(const ch::Graph& graph, int source) {
    int n = graph.num_nodes();
    std::vector<ch::Weight> dist(n, ch::kInfinity);
    dist[source] = 0;
    for (int round = 0; round < n - 1; round++) {
        bool changed = false;
        for (int u = 0; u < n; u++) {
            if (dist[u] == ch::kInfinity) continue;
            for (const ch::Edge& edge : graph.out_edges(u)) {
                if (dist[u] + edge.weight < dist[edge.to]) {
                    dist[edge.to] = dist[u] + edge.weight;
                    changed = true;
                }
            }
        }
        if (!changed) break;
    }
    return dist;
}

// ---------------------------------------------------------------------------

void test_distances_from_a(ch::HeapType heap_type) {
    test::section(heap_name(heap_type) + ": all distances from A match the hand trace");
    ch::Graph graph = load_tiny_graph();
    ch::ShortestPathResult result = ch::dijkstra(graph, A, -1, heap_type);

    const ch::Weight expected[10] = {0, 520, 1030, 580, 1090, 1590, 1145, 1660, 1850, 2610};
    const std::string names = "ABCDEFGHIJ";
    for (int v = 0; v < 10; v++) {
        test::check_equal(result.distance[v], expected[v], std::string("dist(A, ") + names[v] + ")");
    }
    test::check_equal(result.nodes_settled, 10, "every node is reachable from A, so all 10 are settled");
}

void test_expected_distances_file(ch::HeapType heap_type) {
    test::section(heap_name(heap_type) + ": hand-computed tiny_expected_distances.csv");
    ch::Graph graph = load_tiny_graph();
    std::vector<ch::ExpectedDistance> rows = ch::load_expected_distances(data_dir + "/tiny_expected_distances.csv");

    for (const ch::ExpectedDistance& row : rows) {
        int s = index_of_osm_id(graph, row.source_osm_id);
        int t = index_of_osm_id(graph, row.target_osm_id);
        ch::Weight expected = (row.distance == -1) ? ch::kInfinity : row.distance;

        ch::Weight full_run = ch::dijkstra(graph, s, -1, heap_type).distance[t];
        ch::Weight early_stop = ch::dijkstra(graph, s, t, heap_type).distance[t];

        std::string label = std::to_string(row.source_osm_id) + " -> " + std::to_string(row.target_osm_id) +
                            " (expected " + (row.distance == -1 ? std::string("unreachable") : std::to_string(row.distance)) + ")";
        test::check(full_run == expected && early_stop == expected, label);
    }
}

void test_paths(ch::HeapType heap_type) {
    test::section(heap_name(heap_type) + ": shortest paths (node sequences)");
    ch::Graph graph = load_tiny_graph();

    std::vector<int> a_to_j = ch::extract_path(ch::dijkstra(graph, A, J, heap_type), J);
    test::check(a_to_j == std::vector<int>({A, B, E, I, J}), "A -> J path is A, B, E, I, J");
    test::check_equal(path_weight(graph, a_to_j), 2610, "A -> J path weight");

    std::vector<int> c_to_g = ch::extract_path(ch::dijkstra(graph, C, G, heap_type), G);
    test::check(c_to_g == std::vector<int>({C, F, I, H, E, D, G}), "C -> G path is C, F, I, H, E, D, G");
    test::check_equal(path_weight(graph, c_to_g), 3350, "C -> G path weight");

    std::vector<int> a_to_a = ch::extract_path(ch::dijkstra(graph, A, A, heap_type), A);
    test::check(a_to_a == std::vector<int>({A}), "A -> A path is just A");

    ch::ShortestPathResult from_j = ch::dijkstra(graph, J, A, heap_type);
    test::check(from_j.distance[A] == ch::kInfinity, "J -> A distance is kInfinity (unreachable)");
    test::check(ch::extract_path(from_j, A).empty(), "J -> A path is empty");
    test::check_equal(from_j.nodes_settled, 1, "from sink J only J itself is settled");
}

void test_early_stop(ch::HeapType heap_type) {
    test::section(heap_name(heap_type) + ": early stop at the target");
    ch::Graph graph = load_tiny_graph();
    ch::ShortestPathResult result = ch::dijkstra(graph, A, E, heap_type);
    test::check_equal(result.distance[E], 1090, "dist(A, E)");
    // Hand trace: A(0), B(520), D(580), C(1030), E(1090) are popped, then we stop.
    test::check_equal(result.nodes_settled, 5, "exactly 5 nodes settled (A, B, D, C, E)");
}

void test_heaps_agree_on_all_pairs() {
    test::section("Both heaps give identical distances for all 100 pairs");
    ch::Graph graph = load_tiny_graph();
    int differences = 0;
    for (int s = 0; s < graph.num_nodes(); s++) {
        ch::ShortestPathResult binary = ch::dijkstra(graph, s, -1, ch::HeapType::Binary);
        ch::ShortestPathResult fibonacci = ch::dijkstra(graph, s, -1, ch::HeapType::Fibonacci);
        for (int t = 0; t < graph.num_nodes(); t++) {
            if (binary.distance[t] != fibonacci.distance[t]) differences++;
        }
    }
    test::check_equal(differences, 0, "pairs where BinaryHeap and FibonacciHeap disagree");
}

void test_edge_cases(ch::HeapType heap_type) {
    test::section(heap_name(heap_type) + ": edge cases");
    ch::Graph tiny = load_tiny_graph();
    test::check_throws([&]() { ch::dijkstra(tiny, -1, -1, heap_type); }, "negative source throws");
    test::check_throws([&]() { ch::dijkstra(tiny, 10, -1, heap_type); }, "source == n throws");
    test::check_throws([&]() { ch::dijkstra(tiny, A, 42, heap_type); }, "invalid target throws");

    ch::Graph empty;
    test::check_throws([&]() { ch::dijkstra(empty, 0, -1, heap_type); }, "any query on an empty graph throws");

    ch::Graph single;
    single.add_node(1, 0.0, 0.0);
    ch::ShortestPathResult one = ch::dijkstra(single, 0, -1, heap_type);
    test::check(one.distance[0] == 0 && one.nodes_settled == 1, "single-node graph: dist 0, 1 settled");

    // 0 -> 1 -> 2 with zero weights beats the direct edge 0 -> 2 of weight 5.
    ch::Graph zeros;
    for (int i = 0; i < 3; i++) zeros.add_node(i, 0.0, 0.0);
    zeros.add_edge(0, 2, 5);
    zeros.add_edge(0, 1, 0);
    zeros.add_edge(1, 2, 0);
    ch::ShortestPathResult z = ch::dijkstra(zeros, 0, -1, heap_type);
    test::check_equal(z.distance[2], 0, "zero-weight path 0 -> 1 -> 2 beats the direct edge");
    test::check(ch::extract_path(z, 2) == std::vector<int>({0, 1, 2}), "zero-weight path is 0, 1, 2");
}

void test_random_graphs_against_bellman_ford() {
    test::section("60 random graphs: Dijkstra (both heaps) vs Bellman-Ford, every source");
    int pairs_checked = 0;
    int distance_mismatches = 0;
    int bad_paths = 0;
    int unreachable_pairs = 0;

    for (int g = 0; g < 60; g++) {
        int n = 1 + (g % 40);             // sizes 1..40, so n = 1 is included
        int m = (g % 3 == 0) ? n : 4 * n;  // some sparse graphs (many unreachable pairs)
        ch::Graph graph = test::make_random_graph(n, m, 1000u + g, 100);

        for (int s = 0; s < n; s++) {
            std::vector<ch::Weight> reference = bellman_ford(graph, s);
            ch::ShortestPathResult binary = ch::dijkstra(graph, s, -1, ch::HeapType::Binary);
            ch::ShortestPathResult fibonacci = ch::dijkstra(graph, s, -1, ch::HeapType::Fibonacci);

            for (int t = 0; t < n; t++) {
                pairs_checked++;
                if (reference[t] == ch::kInfinity) unreachable_pairs++;
                if (binary.distance[t] != reference[t] || fibonacci.distance[t] != reference[t]) {
                    distance_mismatches++;
                }
                // The extracted path must really exist and have exactly the reported length.
                if (reference[t] != ch::kInfinity) {
                    std::vector<int> path = ch::extract_path(binary, t);
                    if (path.empty() || path.front() != s || path.back() != t ||
                        path_weight(graph, path) != reference[t]) {
                        bad_paths++;
                    }
                }
            }
        }
    }
    std::cout << "  (checked " << pairs_checked << " pairs, of which " << unreachable_pairs
              << " unreachable)\n";
    test::check_equal(distance_mismatches, 0, "pairs where Dijkstra disagrees with Bellman-Ford");
    test::check_equal(bad_paths, 0, "extracted paths that are invalid or have the wrong weight");
}

}  // namespace

int main(int argc, char* argv[]) {
    if (argc > 1) {
        data_dir = argv[1];
    }
    try {
        const ch::HeapType heaps[2] = {ch::HeapType::Binary, ch::HeapType::Fibonacci};
        for (ch::HeapType heap_type : heaps) {
            test_distances_from_a(heap_type);
            test_expected_distances_file(heap_type);
            test_paths(heap_type);
            test_early_stop(heap_type);
            test_edge_cases(heap_type);
        }
        test_heaps_agree_on_all_pairs();
        test_random_graphs_against_bellman_ford();
    } catch (const std::exception& error) {
        test::check(false, std::string("unexpected exception: ") + error.what());
    }
    return test::finish("test_dijkstra");
}
