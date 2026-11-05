// test_ch_query.cpp - CH distance must equal Dijkstra distance (tiny graph + many random graphs)
// also checks routes, save/load, Windows line endings, edge cases, Fibonacci witness heap
// usage: test_ch_query [path/to/data/samples]
#include <filesystem>
#include <fstream>
#include <iterator>
#include <random>
#include <string>
#include <vector>

#include "ch/bidirectional_query.hpp"
#include "ch/ch_graph.hpp"
#include "ch/contraction.hpp"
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

// true if route is a real path s -> t in the original graph with total weight = distance
bool route_is_valid(const ch::Graph& original, const std::vector<int>& route, int s, int t, ch::Weight distance) {
    if (route.empty() || route.front() != s || route.back() != t) return false;
    ch::Weight total = 0;
    for (size_t k = 0; k + 1 < route.size(); k++) {
        int position = original.find_edge(route[k], route[k + 1]);
        if (position == -1) return false;
        total += original.out_edges(route[k])[position].weight;
    }
    return total == distance;
}

struct PairStats {
    long long pairs = 0;
    long long distance_mismatches = 0;
    long long bad_routes = 0;
    long long unreachable = 0;
};

// compares CH and Dijkstra for the given pairs
void compare_pairs(const ch::Graph& graph, const ch::CHGraph& hierarchy, const std::vector<int>& sources,
                   const std::vector<int>& targets, PairStats& stats) {
    ch::CHQuery query(hierarchy);
    for (size_t k = 0; k < sources.size(); k++) {
        int s = sources[k];
        int t = targets[k];
        ch::Weight expected = ch::dijkstra(graph, s, t).distance[t];
        ch::CHQueryResult result = query.run(s, t);
        stats.pairs++;
        if (expected == ch::kInfinity) stats.unreachable++;
        if (result.distance != expected) {
            stats.distance_mismatches++;
        } else if (expected != ch::kInfinity && !route_is_valid(graph, result.route, s, t, expected)) {
            stats.bad_routes++;
        } else if (expected == ch::kInfinity && !result.route.empty()) {
            stats.bad_routes++;
        }
    }
}

void all_pairs(int n, std::vector<int>& sources, std::vector<int>& targets) {
    for (int s = 0; s < n; s++) {
        for (int t = 0; t < n; t++) {
            sources.push_back(s);
            targets.push_back(t);
        }
    }
}


void test_ch_graph_structure() {
    test::section("CHGraph: upward / backward split of the tiny hierarchy");
    ch::Graph graph = load_tiny_graph();
    ch::ContractionResult contraction = ch::build_contraction_hierarchy(graph);
    ch::CHGraph hierarchy(contraction);

    int wrong_direction = 0;
    for (int v = 0; v < hierarchy.num_nodes(); v++) {
        for (const ch::Edge& edge : hierarchy.upward_edges(v)) {
            if (hierarchy.rank(edge.to) <= hierarchy.rank(v)) wrong_direction++;
        }
        for (const ch::Edge& edge : hierarchy.backward_edges(v)) {
            if (hierarchy.rank(edge.to) <= hierarchy.rank(v)) wrong_direction++;
        }
    }
    test::check_equal(wrong_direction, 0, "edges in the upward/backward graphs that do NOT go to a higher rank");
    test::check_equal(hierarchy.num_upward_edges() + hierarchy.num_backward_edges(),
                      contraction.augmented_graph.num_edges(), "every augmented edge is in exactly one of the two graphs");

    test::check_throws([&]() { ch::CHGraph bad(graph, std::vector<int>(10, 0)); }, "rank that is not a permutation throws");
    test::check_throws([&]() { ch::CHGraph bad(graph, std::vector<int>(3, 0)); }, "rank of the wrong size throws");
}

void test_tiny_graph() {
    test::section("Tiny graph: CH query vs Dijkstra and hand-computed values");
    ch::Graph graph = load_tiny_graph();
    ch::CHGraph hierarchy(ch::build_contraction_hierarchy(graph));

    PairStats stats;
    std::vector<int> sources;
    std::vector<int> targets;
    all_pairs(10, sources, targets);
    compare_pairs(graph, hierarchy, sources, targets, stats);
    test::check_equal(stats.distance_mismatches, 0, "of 100 pairs: CH distance != Dijkstra distance");
    test::check_equal(stats.bad_routes, 0, "of 100 pairs: invalid route (not original edges / wrong total)");

    ch::CHQuery query(hierarchy);
    std::vector<ch::ExpectedDistance> rows = ch::load_expected_distances(data_dir + "/tiny_expected_distances.csv");
    int wrong = 0;
    for (const ch::ExpectedDistance& row : rows) {
        int s = hierarchy.find_node_by_osm_id(row.source_osm_id);
        int t = hierarchy.find_node_by_osm_id(row.target_osm_id);
        ch::Weight expected = row.distance == -1 ? ch::kInfinity : row.distance;
        if (query.run(s, t).distance != expected) wrong++;
    }
    test::check_equal(wrong, 0, "hand-computed expected distances that CH gets wrong");

    ch::CHQueryResult a_to_j = query.run(A, J);
    test::check_equal(a_to_j.distance, 2610, "A -> J distance");
    test::check(a_to_j.route == std::vector<int>({A, B, E, I, J}), "A -> J route unpacks to A, B, E, I, J");
    std::cout << "  (info: A -> J settled " << a_to_j.nodes_settled << " nodes in total, meeting at node "
              << a_to_j.meeting_node << ")\n";
}

void test_edge_cases() {
    test::section("Edge cases");
    ch::Graph graph = load_tiny_graph();
    ch::CHGraph hierarchy(ch::build_contraction_hierarchy(graph));
    ch::CHQuery query(hierarchy);

    ch::CHQueryResult same = query.run(B, B);
    test::check(same.distance == 0 && same.route == std::vector<int>({B}), "B -> B: distance 0, route {B}");

    ch::CHQueryResult unreachable = query.run(J, A);
    test::check(unreachable.distance == ch::kInfinity && unreachable.route.empty(), "J -> A: unreachable, empty route");

    test::check_throws([&]() { query.run(-1, A); }, "invalid source throws");
    test::check_throws([&]() { query.run(A, 10); }, "invalid target throws");

    ch::CHQueryResult no_route = query.run(A, J, false);
    test::check(no_route.distance == 2610 && no_route.route.empty(), "want_route = false: distance only");

    ch::Graph single;
    single.add_node(5, 0.0, 0.0);
    ch::CHGraph single_hierarchy(ch::build_contraction_hierarchy(single));
    ch::CHQuery single_query(single_hierarchy);
    test::check(single_query.run(0, 0).distance == 0, "single-node graph: 0 -> 0 is 0");
}

void test_save_and_load() {
    test::section("Save -> load round trip");
    ch::Graph graph = test::make_random_geometric_graph(200, 600, 31u, 300);
    ch::CHGraph original(ch::build_contraction_hierarchy(graph));

    std::filesystem::path folder = std::filesystem::temp_directory_path() / "ch_phase4_tests";
    std::filesystem::create_directories(folder);
    std::string path = (folder / "random200.ch").string();
    original.save(path);
    ch::CHGraph loaded = ch::CHGraph::load(path);

    test::check_equal(loaded.num_nodes(), 200, "loaded node count");
    test::check_equal(loaded.augmented_graph().num_edges(), original.augmented_graph().num_edges(), "loaded edge count");
    bool same_ranks = true;
    for (int v = 0; v < 200; v++) {
        if (loaded.rank(v) != original.rank(v)) same_ranks = false;
    }
    test::check(same_ranks, "loaded ranks identical");

    ch::CHQuery before(original);
    ch::CHQuery after(loaded);
    int differences = 0;
    for (int k = 0; k < 500; k++) {
        int s = (k * 37) % 200;
        int t = (k * 91 + 7) % 200;
        ch::CHQueryResult x = before.run(s, t);
        ch::CHQueryResult y = after.run(s, t);
        if (x.distance != y.distance || x.route != y.route) differences++;
    }
    test::check_equal(differences, 0, "of 500 queries: different answer after reloading");

    // read the saved file as raw bytes (no \r allowed)
    std::ifstream raw(path, std::ios::binary);
    std::string bytes((std::istreambuf_iterator<char>(raw)), std::istreambuf_iterator<char>());
    raw.close();
    bool has_carriage_return = bytes.find('\r') != std::string::npos;
    test::check(!bytes.empty() && !has_carriage_return, "saved .ch file uses '\\n' only (no '\\r' bytes on any platform)");

    // a copy with \r\n must load the same
    std::string crlf_bytes;
    for (char c : bytes) {
        if (c == '\n') crlf_bytes += '\r';
        crlf_bytes += c;
    }
    std::string crlf_path = (folder / "random200_crlf.ch").string();
    std::ofstream(crlf_path, std::ios::binary) << crlf_bytes;
    ch::CHGraph crlf_loaded = ch::CHGraph::load(crlf_path);
    ch::CHQuery crlf_query(crlf_loaded);
    int crlf_differences = 0;
    for (int k = 0; k < 500; k++) {
        int s = (k * 37) % 200;
        int t = (k * 91 + 7) % 200;
        if (before.run(s, t).distance != crlf_query.run(s, t).distance) crlf_differences++;
    }
    test::check_equal(crlf_differences, 0, "of 500 queries: different answer from a CRLF copy of the file");

    std::string bad_path = (folder / "corrupt.ch").string();
    std::ofstream(bad_path, std::ios::binary) << "CH_GRAPH 1\n3 1\n1 0 0 0\n";  // truncated
    test::check_throws([&]() { ch::CHGraph::load(bad_path); }, "truncated file throws");
    test::check_throws([&]() { ch::CHGraph::load((folder / "missing.ch").string()); }, "missing file throws");
}

void test_random_graphs() {
    test::section("RANDOM GRAPHS: CH distance == Dijkstra distance for every tested pair");
    PairStats small_stats;
    for (int g = 0; g < 150; g++) {
        int n = 1 + (g % 60);
        int m = (g % 4 == 0) ? n : 3 * n;  // every 4th graph is sparse
        ch::Graph graph = (g % 2 == 0) ? test::make_random_graph(n, m, 20000u + g, 100)
                                       : test::make_random_geometric_graph(n, m, 20000u + g, 800);
        ch::CHGraph hierarchy(ch::build_contraction_hierarchy(graph));
        std::vector<int> sources;
        std::vector<int> targets;
        all_pairs(n, sources, targets);
        compare_pairs(graph, hierarchy, sources, targets, small_stats);
    }
    std::cout << "  (150 small graphs: " << small_stats.pairs << " pairs, " << small_stats.unreachable << " unreachable)\n";
    test::check_equal(small_stats.distance_mismatches, 0, "small graphs: CH != Dijkstra");
    test::check_equal(small_stats.bad_routes, 0, "small graphs: invalid routes");

    PairStats large_stats;
    const int rows[7] = {30, 40, 50, 60, 70, 45, 0};
    const int cols[7] = {40, 40, 50, 60, 70, 90, 0};
    for (int g = 0; g < 7; g++) {
        ch::Graph graph = (g < 6) ? test::make_random_grid_road_graph(rows[g], cols[g], 30000u + g)
                                  : test::make_random_graph(600, 1800, 30000u + g, 1000);
        int n = graph.num_nodes();
        ch::CHGraph hierarchy(ch::build_contraction_hierarchy(graph));
        std::mt19937 generator(40000u + g);
        std::uniform_int_distribution<int> pick(0, n - 1);
        std::vector<int> sources;
        std::vector<int> targets;
        for (int k = 0; k < 400; k++) {
            sources.push_back(pick(generator));
            targets.push_back(pick(generator));
        }
        compare_pairs(graph, hierarchy, sources, targets, large_stats);
    }
    std::cout << "  (6 road-like grids with 1200-4900 nodes + 1 uniform random 600-node graph: " << large_stats.pairs << " random pairs, "
              << large_stats.unreachable << " unreachable)\n";
    test::check_equal(large_stats.distance_mismatches, 0, "larger graphs: CH != Dijkstra");
    test::check_equal(large_stats.bad_routes, 0, "larger graphs: invalid routes");

    PairStats weak_stats;
    for (int g = 0; g < 20; g++) {
        int n = 10 + 2 * g;
        ch::Graph graph = test::make_random_graph(n, 3 * n, 50000u + g, 100);
        ch::ContractionOptions weak;
        weak.max_settled_nodes = 2;  // weak witness search, more shortcuts
        ch::CHGraph hierarchy(ch::build_contraction_hierarchy(graph, weak));
        std::vector<int> sources;
        std::vector<int> targets;
        all_pairs(n, sources, targets);
        compare_pairs(graph, hierarchy, sources, targets, weak_stats);
    }
    std::cout << "  (20 graphs with witness budget 2: " << weak_stats.pairs << " pairs)\n";
    test::check_equal(weak_stats.distance_mismatches, 0, "weak witness search: CH != Dijkstra");
    test::check_equal(weak_stats.bad_routes, 0, "weak witness search: invalid routes");
}

void test_fibonacci_witness_heap() {
    test::section("Hierarchies built with the Fibonacci-heap witness search (Phase 4)");
    PairStats stats;
    for (int g = 0; g < 50; g++) {
        int n = 1 + (g % 50);
        ch::Graph graph = (g % 2 == 0) ? test::make_random_graph(n, 3 * n, 60000u + g, 100)
                                       : test::make_random_geometric_graph(n, 3 * n, 60000u + g, 800);
        ch::ContractionOptions options;
        options.witness_heap = ch::HeapType::Fibonacci;
        options.max_settled_nodes = (g % 5 == 0) ? 2 : 1000;  // every 5th has a tiny budget
        ch::CHGraph hierarchy(ch::build_contraction_hierarchy(graph, options));
        std::vector<int> sources;
        std::vector<int> targets;
        all_pairs(n, sources, targets);
        compare_pairs(graph, hierarchy, sources, targets, stats);
    }
    for (int g = 0; g < 2; g++) {
        ch::Graph graph = test::make_random_grid_road_graph(40 + 10 * g, 50, 61000u + g);
        ch::ContractionOptions options;
        options.witness_heap = ch::HeapType::Fibonacci;
        ch::CHGraph hierarchy(ch::build_contraction_hierarchy(graph, options));
        std::mt19937 generator(62000u + g);
        std::uniform_int_distribution<int> pick(0, graph.num_nodes() - 1);
        std::vector<int> sources;
        std::vector<int> targets;
        for (int k = 0; k < 400; k++) {
            sources.push_back(pick(generator));
            targets.push_back(pick(generator));
        }
        compare_pairs(graph, hierarchy, sources, targets, stats);
    }
    std::cout << "  (52 graphs: " << stats.pairs << " pairs, " << stats.unreachable << " unreachable)\n";
    test::check_equal(stats.distance_mismatches, 0, "Fibonacci witness heap: CH != Dijkstra");
    test::check_equal(stats.bad_routes, 0, "Fibonacci witness heap: invalid routes");
}

}  // namespace

int main(int argc, char* argv[]) {
    if (argc > 1) {
        data_dir = argv[1];
    }
    try {
        test_ch_graph_structure();
        test_tiny_graph();
        test_edge_cases();
        test_save_and_load();
        test_random_graphs();
        test_fibonacci_witness_heap();
    } catch (const std::exception& error) {
        test::check(false, std::string("unexpected exception: ") + error.what());
    }
    return test::finish("test_ch_query");
}