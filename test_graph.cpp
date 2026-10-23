// Unit tests for the Graph class and CSV loader.
// Checks loading, node/edge data, ID mapping, neighbour lists, API validation,
// A* weight conditions, malformed input, and common graph edge cases.

#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

#include "ch/astar.hpp"
#include "ch/graph.hpp"
#include "ch/io.hpp"
#include "test_helpers.hpp"

namespace {

// Node indices of the tiny graph. The loader numbers nodes in file order, and
// tiny_nodes.csv lists A..J in this order (see docs/phase1_explanation.md).
const int A = 0, B = 1, C = 2, D = 3, E = 4, F = 5, G = 6, H = 7, I = 8, J = 9;

struct ExpectedEdge {
    int to;
    long long weight;
};

std::string data_dir = "data/samples";

std::string sample_path(const std::string& file_name) {
    return data_dir + "/" + file_name;
}

// Writes `contents` to a file in the system temp folder and returns its path.
std::string write_temp_file(const std::string& file_name, const std::string& contents) {
    std::filesystem::path folder = std::filesystem::temp_directory_path() / "ch_phase1_tests";
    std::filesystem::create_directories(folder);
    std::filesystem::path full_path = folder / file_name;
    std::ofstream out(full_path, std::ios::binary);  // exact bytes ("\r\n" stays "\r\n") on every platform
    out << contents;
    return full_path.string();
}

const std::string kNodesHeader = "id,lat,lon\n";
const std::string kEdgesHeader = "from,to,weight\n";
const std::string kThreeNodes = kNodesHeader + "100,10.0,20.0\n200,10.1,20.0\n300,10.2,20.0\n";

// ---------------------------------------------------------------------------

void test_tiny_graph_counts() {
    test::section("Tiny graph: node and edge counts");
    ch::LoadReport report;
    ch::Graph graph = ch::load_graph_csv(sample_path("tiny_nodes.csv"), sample_path("tiny_edges.csv"), report);

    test::check_equal(graph.num_nodes(), 10, "number of nodes");
    test::check_equal(graph.num_edges(), 20, "number of edges");
    test::check_equal(report.edge_rows_read, 20, "edge rows read from file");
    test::check_equal(report.self_loops_skipped, 0, "no self-loops in the sample");
    test::check_equal(report.parallel_edges_merged, 0, "no parallel edges in the sample");
}

void test_tiny_graph_id_remapping() {
    test::section("Tiny graph: OSM ids remapped to 0..n-1 in file order");
    ch::Graph graph = ch::load_graph_csv(sample_path("tiny_nodes.csv"), sample_path("tiny_edges.csv"));

    const long long expected_osm_ids[10] = {6100000001LL, 6100000047LL, 6100000102LL, 6200000013LL,
                                            6200000058LL, 6200000099LL, 6300000005LL, 6300000071LL,
                                            6300000140LL, 6400000002LL};
    for (int i = 0; i < 10; i++) {
        test::check_equal(graph.node(i).osm_id, expected_osm_ids[i],
                          "node " + std::to_string(i) + " keeps its original OSM id");
    }
    test::check(expected_osm_ids[0] > 4294967295LL, "sample OSM ids do not fit in 32 bits (needs long long)");
    test::check(graph.node(A).lat == 26.480 && graph.node(A).lon == 73.100, "node A coordinates");
    test::check(graph.node(J).lat == 26.465 && graph.node(J).lon == 73.115, "node J coordinates");
}

void test_tiny_graph_neighbour_lists() {
    test::section("Tiny graph: every neighbour list matches exactly");
    ch::Graph graph = ch::load_graph_csv(sample_path("tiny_nodes.csv"), sample_path("tiny_edges.csv"));

    // Expected outgoing edges of each node, in the order they appear in tiny_edges.csv.
    std::vector<std::vector<ExpectedEdge>> expected(10);
    expected[A] = {{B, 520}, {D, 580}, {E, 1300}};
    expected[B] = {{A, 520}, {C, 510}, {E, 570}};
    expected[C] = {{F, 560}};
    expected[D] = {{E, 530}, {G, 565}};
    expected[E] = {{B, 570}, {D, 530}, {F, 505}, {I, 760}};
    expected[F] = {{C, 700}, {I, 570}};
    expected[G] = {{H, 515}};
    expected[H] = {{E, 600}, {I, 525}};
    expected[I] = {{H, 525}, {J, 760}};
    expected[J] = {};  // J is a sink: no outgoing edges

    const std::string names = "ABCDEFGHIJ";
    for (int u = 0; u < 10; u++) {
        const std::vector<ch::Edge>& actual = graph.out_edges(u);
        std::string label = std::string("node ") + names[u];

        bool sizes_match = actual.size() == expected[u].size();
        test::check(sizes_match, label + " has " + std::to_string(expected[u].size()) + " outgoing edges");
        if (!sizes_match) {
            continue;
        }

        bool all_match = true;
        for (size_t k = 0; k < actual.size(); k++) {
            if (actual[k].to != expected[u][k].to || actual[k].weight != expected[u][k].weight ||
                actual[k].via != -1) {
                all_match = false;
            }
        }
        test::check(all_match, label + " neighbours, weights and via=-1 are correct");
    }
}

void test_find_edge_is_directed() {
    test::section("Tiny graph: edges are directed");
    ch::Graph graph = ch::load_graph_csv(sample_path("tiny_nodes.csv"), sample_path("tiny_edges.csv"));

    test::check(graph.find_edge(A, D) != -1, "A -> D exists");
    test::check(graph.find_edge(D, A) == -1, "D -> A does not exist (one-way street)");
    test::check(graph.find_edge(C, F) != -1 && graph.find_edge(F, C) != -1, "C <-> F exists both ways");
    int c_to_f = graph.find_edge(C, F);
    int f_to_c = graph.find_edge(F, C);
    test::check(graph.out_edges(C)[c_to_f].weight == 560 && graph.out_edges(F)[f_to_c].weight == 700,
                "C -> F and F -> C have different weights (560 vs 700)");
    test::check(graph.find_edge(J, A) == -1, "sink J has no edge to A");
}

void test_expected_distances_file() {
    test::section("Expected distances file: format and node ids");
    ch::Graph graph = ch::load_graph_csv(sample_path("tiny_nodes.csv"), sample_path("tiny_edges.csv"));
    std::vector<ch::ExpectedDistance> rows = ch::load_expected_distances(sample_path("tiny_expected_distances.csv"));

    test::check_equal(static_cast<long long>(rows.size()), 8, "number of expected-distance rows");

    bool all_ids_known = true;
    for (const ch::ExpectedDistance& row : rows) {
        bool source_found = false;
        bool target_found = false;
        for (int v = 0; v < graph.num_nodes(); v++) {
            if (graph.node(v).osm_id == row.source_osm_id) source_found = true;
            if (graph.node(v).osm_id == row.target_osm_id) target_found = true;
        }
        if (!source_found || !target_found) {
            all_ids_known = false;
        }
    }
    test::check(all_ids_known, "every source/target id exists in tiny_nodes.csv");

    bool has_zero = false;
    bool has_unreachable = false;
    for (const ch::ExpectedDistance& row : rows) {
        if (row.source_osm_id == row.target_osm_id && row.distance == 0) has_zero = true;
        if (row.distance == -1) has_unreachable = true;
    }
    test::check(has_zero, "includes a source == target pair with distance 0");
    test::check(has_unreachable, "includes an unreachable pair (distance -1)");
}

void test_sample_weights_are_admissible_for_astar() {
    test::section("Sample data: every weight >= haversine distance (needed by A* in Phase 2)");
    ch::Graph graph = ch::load_graph_csv(sample_path("tiny_nodes.csv"), sample_path("tiny_edges.csv"));

    int violations = 0;
    for (int u = 0; u < graph.num_nodes(); u++) {
        for (const ch::Edge& edge : graph.out_edges(u)) {
            double straight_line = ch::haversine_metres(graph.node(u).lat, graph.node(u).lon,
                                                    graph.node(edge.to).lat, graph.node(edge.to).lon);
            if (static_cast<double>(edge.weight) < straight_line) {
                violations++;
            }
        }
    }
    test::check_equal(violations, 0, "edges whose weight is below the straight-line distance");
}

void test_empty_graph() {
    test::section("Loader: header-only files give an empty graph");
    std::string nodes = write_temp_file("empty_nodes.csv", kNodesHeader);
    std::string edges = write_temp_file("empty_edges.csv", kEdgesHeader);
    ch::Graph graph = ch::load_graph_csv(nodes, edges);

    test::check_equal(graph.num_nodes(), 0, "empty graph has 0 nodes");
    test::check_equal(graph.num_edges(), 0, "empty graph has 0 edges");
    test::check_throws([&]() { graph.out_edges(0); }, "out_edges(0) on an empty graph throws");
}

void test_nodes_without_edges() {
    test::section("Loader: nodes but no edges");
    std::string nodes = write_temp_file("isolated_nodes.csv", kThreeNodes);
    std::string edges = write_temp_file("isolated_edges.csv", kEdgesHeader);
    ch::Graph graph = ch::load_graph_csv(nodes, edges);

    test::check_equal(graph.num_nodes(), 3, "3 isolated nodes loaded");
    test::check_equal(graph.num_edges(), 0, "no edges");
    test::check(graph.out_edges(1).empty(), "isolated node has an empty neighbour list");
}

void test_self_loops_and_parallel_edges() {
    test::section("Loader: self-loops skipped, parallel edges merged (smallest weight kept)");
    std::string nodes = write_temp_file("dup_nodes.csv", kThreeNodes);
    std::string edges = write_temp_file("dup_edges.csv", kEdgesHeader +
                                                             "100,200,700\n"
                                                             "100,100,50\n"   // self-loop
                                                             "100,200,500\n"  // parallel, cheaper
                                                             "\n"             // blank line
                                                             "100,200,600\n"  // parallel, not cheaper
                                                             "200,300,40\r\n");  // Windows line ending
    ch::LoadReport report;
    ch::Graph graph = ch::load_graph_csv(nodes, edges, report);

    test::check_equal(report.edge_rows_read, 5, "5 edge rows read (blank line ignored)");
    test::check_equal(report.self_loops_skipped, 1, "1 self-loop skipped");
    test::check_equal(report.parallel_edges_merged, 2, "2 parallel rows merged");
    test::check_equal(graph.num_edges(), 2, "graph stores 2 edges");
    test::check_equal(static_cast<long long>(graph.out_edges(0).size()), 1, "node 0 has a single edge to node 1");
    test::check_equal(graph.out_edges(0)[0].weight, 500, "the cheapest parallel weight is kept");
    test::check(graph.find_edge(0, 0) == -1, "no self-loop stored");
    test::check_equal(graph.out_edges(1)[0].weight, 40, "CRLF line parsed correctly");
}

void test_bad_input_is_rejected() {
    test::section("Loader: malformed input throws a clear error");
    std::string good_nodes = write_temp_file("good_nodes.csv", kThreeNodes);
    std::string good_edges = write_temp_file("good_edges.csv", kEdgesHeader + "100,200,5\n");

    test::check_throws([&]() { ch::load_graph_csv("no/such/file.csv", good_edges); }, "missing nodes file");

    std::string empty_file = write_temp_file("completely_empty.csv", "");
    test::check_throws([&]() { ch::load_graph_csv(empty_file, good_edges); }, "completely empty nodes file");

    std::string wrong_header = write_temp_file("wrong_header.csv", "from,to,weight\n100,200,5\n");
    test::check_throws([&]() { ch::load_graph_csv(wrong_header, good_edges); },
                       "nodes and edges files swapped (wrong header)");

    std::string dup_node = write_temp_file("dup_node.csv", kThreeNodes + "200,11.0,21.0\n");
    test::check_throws([&]() { ch::load_graph_csv(dup_node, good_edges); }, "duplicate node id");

    std::string bad_lat = write_temp_file("bad_lat.csv", kNodesHeader + "100,95.0,20.0\n");
    test::check_throws([&]() { ch::load_graph_csv(bad_lat, good_edges); }, "latitude outside [-90, 90]");

    std::string short_row = write_temp_file("short_row.csv", kNodesHeader + "100,10.0\n");
    test::check_throws([&]() { ch::load_graph_csv(short_row, good_edges); }, "row with missing column");

    std::string unknown_node = write_temp_file("unknown_node.csv", kEdgesHeader + "100,999,5\n");
    test::check_throws([&]() { ch::load_graph_csv(good_nodes, unknown_node); }, "edge to an unknown node id");

    std::string negative = write_temp_file("negative.csv", kEdgesHeader + "100,200,-5\n");
    test::check_throws([&]() { ch::load_graph_csv(good_nodes, negative); }, "negative weight");

    std::string decimal = write_temp_file("decimal.csv", kEdgesHeader + "100,200,5.5\n");
    test::check_throws([&]() { ch::load_graph_csv(good_nodes, decimal); }, "non-integer weight");

    std::string text_weight = write_temp_file("text_weight.csv", kEdgesHeader + "100,200,abc\n");
    test::check_throws([&]() { ch::load_graph_csv(good_nodes, text_weight); }, "non-numeric weight");
}

void test_graph_api_directly() {
    test::section("Graph API: built in code, without CSV files");
    ch::Graph graph;
    test::check_equal(graph.num_nodes(), 0, "new graph is empty");

    int only = graph.add_node(42, 1.0, 2.0);
    test::check_equal(only, 0, "first node gets index 0");
    test::check(graph.out_edges(only).empty(), "single node has no edges");
    test::check(graph.has_node(0) && !graph.has_node(1) && !graph.has_node(-1), "has_node bounds");

    int second = graph.add_node(7, 1.0, 2.1);
    test::check_equal(second, 1, "second node gets index 1");

    test::check_throws([&]() { graph.add_edge(0, 5, 10); }, "add_edge to non-existent node throws");
    test::check_throws([&]() { graph.add_edge(-1, 0, 10); }, "add_edge from negative id throws");
    test::check_throws([&]() { graph.add_edge(0, 1, -3); }, "add_edge with negative weight throws");
    test::check_throws([&]() { graph.node(2); }, "node(2) out of range throws");
    test::check_equal(graph.num_edges(), 0, "failed add_edge calls did not change the graph");

    graph.add_edge(0, 1, 10);
    test::check(graph.add_edge_keep_min(0, 1, 4), "add_edge_keep_min lowers 10 -> 4 and returns true");
    test::check(!graph.add_edge_keep_min(0, 1, 9), "add_edge_keep_min ignores a heavier edge");
    test::check_equal(graph.out_edges(0)[0].weight, 4, "weight is now 4");
    test::check_equal(graph.num_edges(), 1, "still exactly one edge");

    int third = graph.add_node(8, 1.0, 2.2);
    graph.add_edge(1, 0, 3, third);  // shortcut-style edge 1 -> 0 that skips node 2 (used from Phase 3)
    test::check_equal(graph.out_edges(1)[0].via, third, "via field is stored");
}

// ---- Phase 2 additions -------------------------------------------------------

void test_expected_distances_bad_input() {
    test::section("Expected-distances loader: malformed files throw (Phase 2)");
    std::string below_minus_one = write_temp_file("bad_expected.csv", "source,target,distance\n1,2,-2\n");
    test::check_throws([&]() { ch::load_expected_distances(below_minus_one); },
                       "distance -2 is rejected (only -1 means unreachable)");

    std::string wrong_header = write_temp_file("bad_expected_header.csv", "from,to,weight\n1,2,5\n");
    test::check_throws([&]() { ch::load_expected_distances(wrong_header); },
                       "edges file passed as expected-distances file is rejected");
}

void test_infinity_constant() {
    test::section("kInfinity (Phase 2)");
    ch::Graph graph = ch::load_graph_csv(sample_path("tiny_nodes.csv"), sample_path("tiny_edges.csv"));
    ch::Weight total_weight = 0;
    for (int u = 0; u < graph.num_nodes(); u++) {
        for (const ch::Edge& edge : graph.out_edges(u)) {
            total_weight += edge.weight;
        }
    }
    test::check(ch::kInfinity > total_weight, "kInfinity is larger than the sum of all sample weights");
    test::check(ch::kInfinity + ch::kInfinity > ch::kInfinity,
                "kInfinity + kInfinity does not overflow (kInfinity = max / 4)");
}

}  // namespace

int main(int argc, char* argv[]) {
    if (argc > 1) {
        data_dir = argv[1];
    }
    std::cout << "Using sample data from: " << data_dir << "\n";

    try {
        test_tiny_graph_counts();
        test_tiny_graph_id_remapping();
        test_tiny_graph_neighbour_lists();
        test_find_edge_is_directed();
        test_expected_distances_file();
        test_sample_weights_are_admissible_for_astar();
        test_empty_graph();
        test_nodes_without_edges();
        test_self_loops_and_parallel_edges();
        test_bad_input_is_rejected();
        test_graph_api_directly();
        test_expected_distances_bad_input();
        test_infinity_constant();
    } catch (const std::exception& error) {
        test::check(false, std::string("unexpected exception: ") + error.what());
    }

    return test::finish("test_graph");
}
