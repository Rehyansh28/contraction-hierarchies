// test_contraction.cpp - tests for the contraction code
// expected values are worked out by hand on the tiny graph
// usage: test_contraction [path/to/data/samples]
#include <string>
#include <vector>

#include "ch/contraction.hpp"
#include "ch/graph.hpp"
#include "ch/io.hpp"
#include "ch/node_ordering.hpp"
#include "random_graphs.hpp"
#include "test_helpers.hpp"

namespace {

const int A = 0, B = 1, C = 2, D = 3, E = 4, F = 5, G = 6, H = 7, I = 8, J = 9;
const std::string kNames = "ABCDEFGHIJ";

std::string data_dir = "data/samples";

ch::Graph load_tiny_graph() {
    return ch::load_graph_csv(data_dir + "/tiny_nodes.csv", data_dir + "/tiny_edges.csv");
}

struct ExpectedShortcut {
    int from;
    int to;
    ch::Weight weight;
};

// true if actual has exactly these edges, any order
bool same_shortcuts(const std::vector<ch::Shortcut>& actual, const std::vector<ExpectedShortcut>& expected, int via) {
    if (actual.size() != expected.size()) return false;
    for (const ExpectedShortcut& e : expected) {
        bool found = false;
        for (const ch::Shortcut& s : actual) {
            if (s.from == e.from && s.to == e.to && s.weight == e.weight && s.via == via) found = true;
        }
        if (!found) return false;
    }
    return true;
}

ch::Weight edge_weight(const std::vector<ch::Edge>& edges, int to) {
    for (const ch::Edge& edge : edges) {
        if (edge.to == to) return edge.weight;
    }
    return -1;  // not found
}


void test_working_graph_construction() {
    test::section("ContractionGraph: in/out lists of the tiny graph");
    ch::Graph graph = load_tiny_graph();
    ch::ContractionGraph work(graph);

    test::check_equal(work.num_nodes(), 10, "10 nodes");
    test::check_equal(static_cast<long long>(work.in_edges(E).size()), 4, "E has 4 incoming edges");
    test::check(edge_weight(work.in_edges(E), A) == 1300 && edge_weight(work.in_edges(E), B) == 570 &&
                    edge_weight(work.in_edges(E), D) == 530 && edge_weight(work.in_edges(E), H) == 600,
                "E's incoming edges are A(1300), B(570), D(530), H(600)");
    test::check_equal(static_cast<long long>(work.out_edges(E).size()), 4, "E has 4 outgoing edges");
    test::check(work.in_edges(J).size() == 1 && work.out_edges(J).empty(), "J: 1 incoming (from I), 0 outgoing");
    test::check(!work.is_contracted(A) && work.contracted_neighbours(A) == 0, "nothing contracted yet");

    // built by hand with a self-loop and parallel edges
    ch::Graph messy;
    for (int i = 0; i < 2; i++) messy.add_node(i, 0.0, 0.0);
    messy.add_edge(0, 0, 5);
    messy.add_edge(0, 1, 9);
    messy.add_edge(0, 1, 4);
    ch::ContractionGraph clean(messy);
    test::check(clean.out_edges(0).size() == 1 && clean.out_edges(0)[0].weight == 4,
                "self-loop dropped, parallel edges merged keeping weight 4");
}

std::string heap_name(ch::HeapType heap_type) {
    return heap_type == ch::HeapType::Binary ? "binary" : "Fibonacci";
}

void test_witness_search(ch::HeapType heap_type) {
    test::section("WitnessSearch (" + heap_name(heap_type) + " heap): excluded node, limits, reuse");
    ch::Graph graph = load_tiny_graph();
    ch::ContractionGraph work(graph);
    ch::WitnessSearch search(work.num_nodes(), heap_type);
    test::check(search.heap_type() == heap_type, "the search uses the requested heap");

    search.run(work, B, C, ch::kInfinity, 1000);
    test::check_equal(search.distance(F), 1075, "B ~> F avoiding C is B->E->F = 1075");
    test::check(search.distance(C) == ch::kInfinity, "the excluded node C is never reached");

    search.run(work, A, B, ch::kInfinity, 1000);
    test::check_equal(search.distance(E), 1110, "A ~> E avoiding B is A->D->E = 1110");

    // limit 600: A and D settled, next key 1110 > 600
    search.run(work, A, B, 600, 1000);
    test::check_equal(search.settled_count(), 2, "distance limit 600 stops after settling A and D");
    test::check_equal(search.distance(E), 1110, "E's tentative distance 1110 is still a real path A->D->E");

    // heap ops counted by hand: push A, push D, push E, pop A, pop D,
    // decrease_key E, push G, stop at 1110
    ch::WitnessSearch counted(work.num_nodes(), heap_type);
    counted.run(work, A, B, 600, 1000);
    const ch::HeapOperationCounts& counts = counted.operation_counts();
    test::check(counts.searches == 1 && counts.push == 4 && counts.pop_min == 2 && counts.decrease_key == 1,
                "operation counts of that search: 1 search, 4 push, 2 pop_min, 1 decrease_key (hand count)");

    // settled limit 1: only A
    search.run(work, A, B, ch::kInfinity, 1);
    test::check_equal(search.settled_count(), 1, "max_settled = 1 settles only the source");
    test::check(search.distance(D) == 580 && search.distance(E) == 1300 && search.distance(G) == ch::kInfinity,
                "after 1 settle: D = 580, E = 1300 (direct edge), G unreached");

    search.run(work, A, B, ch::kInfinity, 0);
    test::check(search.distance(A) == ch::kInfinity, "max_settled = 0 means no search at all");

    // run from J, nothing from earlier runs should be left
    search.run(work, A, -1, ch::kInfinity, 1000);
    search.run(work, J, -1, ch::kInfinity, 1000);
    test::check(search.distance(J) == 0 && search.distance(D) == ch::kInfinity && search.distance(A) == ch::kInfinity,
                "second run (from sink J) starts clean: only J is reached");
}

void test_find_shortcuts_all_nodes(ch::HeapType heap_type) {
    test::section("find_shortcuts (" + heap_name(heap_type) + " witness heap): every node vs hand computation");
    ch::Graph graph = load_tiny_graph();
    ch::ContractionGraph work(graph);
    ch::WitnessSearch search(work.num_nodes(), heap_type);
    ch::ContractionOptions options;
    options.witness_heap = heap_type;

    std::vector<std::vector<ExpectedShortcut>> expected(10);
    expected[A] = {};  // equal witness B->E->D
    expected[B] = {{A, C, 1030}, {A, E, 1090}, {E, A, 1090}, {E, C, 1080}};
    expected[C] = {{B, F, 1070}};  // witness B->E->F is 5 too long
    expected[D] = {{A, G, 1145}, {E, G, 1095}};
    expected[E] = {{A, I, 2060}, {B, I, 1330}, {D, B, 1100}, {D, F, 1035},
                   {D, I, 1290}, {H, B, 1170}, {H, D, 1130}, {H, F, 1105}};
    expected[F] = {{C, I, 1130}};
    expected[G] = {{D, H, 1080}};
    expected[H] = {{G, E, 1115}, {G, I, 1040}, {I, E, 1125}};
    expected[I] = {{E, H, 1285}, {E, J, 1520}, {F, H, 1095}, {F, J, 1330}, {H, J, 1285}};
    expected[J] = {};  // sink

    for (int v = 0; v < 10; v++) {
        std::vector<ch::Shortcut> actual = ch::find_shortcuts(work, v, search, options);
        test::check(same_shortcuts(actual, expected[v], v),
                    std::string("node ") + kNames[v] + ": " + std::to_string(expected[v].size()) +
                        " shortcut(s), exactly as computed by hand");
    }
}

void test_edge_differences() {
    test::section("edge_difference and priority: every node vs hand computation");
    ch::Graph graph = load_tiny_graph();
    ch::ContractionGraph work(graph);
    ch::WitnessSearch search(work.num_nodes());
    ch::ContractionOptions options;

    // shortcuts - (in-degree + out-degree)
    const int expected[10] = {0 - 4, 4 - 5, 1 - 3, 2 - 4, 8 - 8, 1 - 4, 1 - 2, 3 - 4, 5 - 5, 0 - 1};
    for (int v = 0; v < 10; v++) {
        test::check_equal(ch::edge_difference(work, v, search, options), expected[v],
                          std::string("edge difference of ") + kNames[v]);
    }
    test::check_equal(ch::contraction_priority(work, A, search, options), -4,
                      "priority of A = edge difference (no contracted neighbours yet)");

    ch::ContractionOptions doubled;
    doubled.edge_difference_weight = 2;
    test::check_equal(ch::contraction_priority(work, C, search, doubled), -4,
                      "with edge_difference_weight = 2, priority of C = 2 * (-2)");
}

void test_contract_updates_graph() {
    test::section("contract(): shortcuts inserted and node removed");
    ch::Graph graph = load_tiny_graph();
    ch::ContractionGraph work(graph);
    ch::WitnessSearch search(work.num_nodes());
    ch::ContractionOptions options;

    work.contract(C, ch::find_shortcuts(work, C, search, options));
    test::check(work.is_contracted(C), "C is contracted");
    test::check(work.in_edges(C).empty() && work.out_edges(C).empty(), "C has no edges left");
    test::check_equal(edge_weight(work.out_edges(B), F), 1070, "shortcut B -> F (1070) inserted");
    test::check_equal(edge_weight(work.in_edges(F), B), 1070, "... and mirrored in F's incoming list");
    test::check_equal(edge_weight(work.out_edges(B), C), -1, "B -> C removed");
    test::check_equal(edge_weight(work.in_edges(F), C), -1, "C -> F removed");
    test::check_equal(work.contracted_neighbours(B), 1, "B has 1 contracted neighbour");
    test::check_equal(work.contracted_neighbours(F), 1, "F counted once although C <-> F has two edges");

    int via = -1;
    for (const ch::Edge& edge : work.out_edges(B)) {
        if (edge.to == F) via = edge.via;
    }
    test::check_equal(via, C, "shortcut B -> F stores via = C");

    // cheaper shortcut replaces an edge: A -> E goes from 1300 to 1090
    ch::ContractionGraph work2(graph);
    work2.contract(B, ch::find_shortcuts(work2, B, search, options));
    test::check_equal(edge_weight(work2.out_edges(A), E), 1090, "A -> E lowered from 1300 to 1090 (via B)");
    test::check_equal(edge_weight(work2.in_edges(E), A), 1090, "... in E's incoming list too");
    test::check_equal(static_cast<long long>(work2.out_edges(A).size()), 3,
                      "A still has one edge per neighbour: D, E, and new shortcut to C");
}

void test_two_way_street_needs_no_shortcut() {
    test::section("u <-> v <-> x: no self-loop shortcuts");
    ch::Graph path;
    for (int i = 0; i < 3; i++) path.add_node(i, 0.0, 0.0);
    path.add_edge(0, 1, 2);
    path.add_edge(1, 0, 2);
    path.add_edge(1, 2, 3);
    path.add_edge(2, 1, 3);
    ch::ContractionGraph work(path);
    ch::WitnessSearch search(3);
    std::vector<ch::Shortcut> shortcuts = ch::find_shortcuts(work, 1, search, ch::ContractionOptions());
    test::check_equal(static_cast<long long>(shortcuts.size()), 2,
                      "contracting the middle of 0 <-> 1 <-> 2 adds only 0->2 and 2->0 (no 0->0, 2->2)");
}

void test_full_hierarchy() {
    test::section("build_contraction_hierarchy on the tiny graph");
    ch::Graph graph = load_tiny_graph();
    ch::ContractionResult result = ch::build_contraction_hierarchy(graph);

    bool permutation = result.order.size() == 10;
    std::vector<bool> seen(10, false);
    for (int v : result.order) {
        if (v < 0 || v >= 10 || seen[v]) permutation = false;
        else seen[v] = true;
    }
    test::check(permutation, "order contains every node exactly once");

    bool rank_ok = true;
    for (int i = 0; i < 10 && permutation; i++) {
        if (result.rank[result.order[i]] != i) rank_ok = false;
    }
    test::check(rank_ok, "rank[order[i]] == i");
    test::check_equal(result.order[0], A, "A (priority -4, the unique minimum) is contracted first");

    std::string order_text;
    for (int v : result.order) order_text += kNames[v];
    std::cout << "  (info: contraction order " << order_text << ", " << result.shortcuts.size()
              << " shortcuts created, augmented graph has " << result.augmented_graph.num_edges() << " edges)\n";

    // via != -1 means shortcut
    int bad_rank = 0;
    int bad_unpack = 0;
    int shortcut_edges = 0;
    for (int u = 0; u < 10; u++) {
        for (const ch::Edge& edge : result.augmented_graph.out_edges(u)) {
            if (edge.via == -1) continue;
            shortcut_edges++;
            if (!(result.rank[edge.via] < result.rank[u] && result.rank[edge.via] < result.rank[edge.to])) {
                bad_rank++;
            }
            // unpack and add up the original edge weights
            std::vector<int> path = ch::unpack_edge(result.augmented_graph, u, edge.to);
            ch::Weight total = 0;
            bool only_original_edges = path.front() == u && path.back() == edge.to;
            for (size_t k = 0; k + 1 < path.size(); k++) {
                int position = graph.find_edge(path[k], path[k + 1]);
                if (position == -1) {
                    only_original_edges = false;
                    break;
                }
                total += graph.out_edges(path[k])[position].weight;
            }
            if (!only_original_edges || total != edge.weight) bad_unpack++;
        }
    }
    test::check(shortcut_edges > 0, "the augmented graph contains shortcut edges");
    test::check_equal(bad_rank, 0, "shortcuts whose via is NOT lower-ranked than both endpoints");
    test::check_equal(bad_unpack, 0, "shortcuts that do not unpack to original edges of exactly their weight");

    bool keeps_originals = true;
    for (int u = 0; u < 10; u++) {
        for (const ch::Edge& edge : graph.out_edges(u)) {
            int position = result.augmented_graph.find_edge(u, edge.to);
            if (position == -1 || result.augmented_graph.out_edges(u)[position].weight > edge.weight) {
                keeps_originals = false;
            }
        }
    }
    test::check(keeps_originals, "every original edge is in the augmented graph (same or lower weight)");
}

void test_both_witness_heaps_build_the_same_hierarchy() {
    test::section("Binary vs Fibonacci witness heap: identical hierarchies (budget never reached)");
    ch::Graph graph = load_tiny_graph();
    ch::ContractionOptions binary;
    ch::ContractionOptions fibonacci;
    fibonacci.witness_heap = ch::HeapType::Fibonacci;
    ch::ContractionResult a = ch::build_contraction_hierarchy(graph, binary);
    ch::ContractionResult b = ch::build_contraction_hierarchy(graph, fibonacci);
    test::check(a.order == b.order, "tiny graph: same contraction order");
    test::check(a.shortcuts.size() == b.shortcuts.size(), "tiny graph: same number of shortcuts");

    // big budget, so the heap shouldn't matter
    int different = 0;
    for (int g = 0; g < 8; g++) {
        ch::Graph grid = test::make_random_grid_road_graph(10 + g, 12, 600u + g);
        ch::ContractionOptions big_binary;
        big_binary.max_settled_nodes = grid.num_nodes() + 1;
        ch::ContractionOptions big_fibonacci = big_binary;
        big_fibonacci.witness_heap = ch::HeapType::Fibonacci;
        ch::ContractionResult x = ch::build_contraction_hierarchy(grid, big_binary);
        ch::ContractionResult y = ch::build_contraction_hierarchy(grid, big_fibonacci);
        if (x.order != y.order || x.shortcuts.size() != y.shortcuts.size()) different++;
    }
    test::check_equal(different, 0, "of 8 random road grids: hierarchies that differ between the heaps");
}

void test_errors_and_trivial_graphs() {
    test::section("Errors and trivial graphs");
    ch::Graph graph = load_tiny_graph();
    ch::ContractionGraph work(graph);
    ch::WitnessSearch search(10);
    ch::ContractionOptions options;

    work.contract(J, {});
    test::check_throws([&]() { work.contract(J, {}); }, "contracting a node twice throws");
    test::check_throws([&]() { ch::find_shortcuts(work, J, search, options); }, "find_shortcuts on a contracted node throws");
    test::check_throws([&]() { ch::edge_difference(work, J, search, options); }, "edge_difference on a contracted node throws");

    ch::Shortcut bad;
    bad.from = A;
    bad.to = J;  // J already contracted
    bad.weight = 1;
    bad.via = B;
    test::check_throws([&]() { work.contract(B, {bad}); }, "shortcut to a contracted node throws");
    test::check(!work.is_contracted(B), "... and B was left untouched");

    test::check_throws([&]() { ch::contract_in_order(graph, {0, 1, 2}); }, "order of the wrong size throws");
    test::check_throws([&]() { ch::contract_in_order(graph, {0, 0, 2, 3, 4, 5, 6, 7, 8, 9}); }, "order with a repeated node throws");
    test::check_throws([&]() { ch::contract_in_order(graph, {0, 1, 2, 3, 4, 5, 6, 7, 8, 10}); }, "order with an invalid node throws");

    ch::ContractionResult tiny_result = ch::build_contraction_hierarchy(graph);
    test::check_throws([&]() { ch::unpack_edge(tiny_result.augmented_graph, J, A); }, "unpacking a missing edge throws");

    ch::Graph empty;
    ch::ContractionResult empty_result = ch::build_contraction_hierarchy(empty);
    test::check(empty_result.order.empty() && empty_result.shortcuts.empty(), "empty graph: nothing to do");

    ch::Graph single;
    single.add_node(1, 0.0, 0.0);
    ch::ContractionResult single_result = ch::build_contraction_hierarchy(single);
    test::check(single_result.order.size() == 1 && single_result.rank[0] == 0 && single_result.shortcuts.empty(),
                "single node: rank 0, no shortcuts");

    ch::Graph no_edges;
    for (int i = 0; i < 3; i++) no_edges.add_node(i, 0.0, 0.0);
    ch::ContractionResult no_edge_result = ch::build_contraction_hierarchy(no_edges);
    test::check(no_edge_result.order.size() == 3 && no_edge_result.shortcuts.empty(),
                "3 nodes without edges: all ranked, no shortcuts");
}

}  // namespace

int main(int argc, char* argv[]) {
    if (argc > 1) {
        data_dir = argv[1];
    }
    try {
        test_working_graph_construction();
        test_witness_search(ch::HeapType::Binary);
        test_witness_search(ch::HeapType::Fibonacci);
        test_find_shortcuts_all_nodes(ch::HeapType::Binary);
        test_find_shortcuts_all_nodes(ch::HeapType::Fibonacci);
        test_edge_differences();
        test_contract_updates_graph();
        test_two_way_street_needs_no_shortcut();
        test_full_hierarchy();
        test_both_witness_heaps_build_the_same_hierarchy();
        test_errors_and_trivial_graphs();
    } catch (const std::exception& error) {
        test::check(false, std::string("unexpected exception: ") + error.what());
    }
    return test::finish("test_contraction");
}