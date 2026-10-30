// test_shortcut_preservation.cpp - contracting a node must not change the distances
// between the nodes that are left (compared with Dijkstra on the original graph)
// usage: test_shortcut_preservation [path/to/data/samples]
#include <random>
#include <string>
#include <vector>

#include "ch/contraction.hpp"
#include "ch/dijkstra.hpp"
#include "ch/graph.hpp"
#include "ch/io.hpp"
#include "random_graphs.hpp"
#include "test_helpers.hpp"

namespace {

const int B = 1, C = 2, F = 5;

std::string data_dir = "data/samples";

ch::Graph load_tiny_graph() {
    return ch::load_graph_csv(data_dir + "/tiny_nodes.csv", data_dir + "/tiny_edges.csv");
}

std::vector<std::vector<ch::Weight>> all_pairs_dijkstra(const ch::Graph& graph) {
    std::vector<std::vector<ch::Weight>> table;
    for (int s = 0; s < graph.num_nodes(); s++) {
        table.push_back(ch::dijkstra(graph, s).distance);
    }
    return table;
}

struct InvariantReport {
    long long pairs_checked = 0;
    long long mismatches = 0;
    long long shortcuts = 0;
};

// contracts 'order' node by node, after each step compares distances with the original
InvariantReport check_invariant(const ch::Graph& graph, const std::vector<int>& order,
                                const ch::ContractionOptions& options) {
    InvariantReport report;
    int n = graph.num_nodes();
    std::vector<std::vector<ch::Weight>> original = all_pairs_dijkstra(graph);

    ch::ContractionGraph work(graph);
    ch::WitnessSearch search(n, options.witness_heap);
    for (int v : order) {
        std::vector<ch::Shortcut> shortcuts = ch::find_shortcuts(work, v, search, options);
        report.shortcuts += static_cast<long long>(shortcuts.size());
        work.contract(v, shortcuts);

        ch::Graph remaining = work.remaining_graph();
        for (int s = 0; s < n; s++) {
            if (work.is_contracted(s)) continue;
            std::vector<ch::Weight> now = ch::dijkstra(remaining, s).distance;
            for (int t = 0; t < n; t++) {
                if (work.is_contracted(t)) continue;
                report.pairs_checked++;
                if (now[t] != original[s][t]) report.mismatches++;
            }
        }
    }
    return report;
}

std::vector<int> identity_order(int n) {
    std::vector<int> order;
    for (int i = 0; i < n; i++) order.push_back(i);
    return order;
}

// Fisher-Yates shuffle
std::vector<int> random_order(int n, unsigned seed) {
    std::vector<int> order = identity_order(n);
    std::mt19937 generator(seed);
    for (int i = n - 1; i > 0; i--) {
        std::uniform_int_distribution<int> pick(0, i);
        int j = pick(generator);
        int temp = order[i];
        order[i] = order[j];
        order[j] = temp;
    }
    return order;
}

long long count_augmented_mismatches(const ch::Graph& original, const ch::Graph& augmented) {
    std::vector<std::vector<ch::Weight>> before = all_pairs_dijkstra(original);
    std::vector<std::vector<ch::Weight>> after = all_pairs_dijkstra(augmented);
    long long mismatches = 0;
    for (int s = 0; s < original.num_nodes(); s++) {
        for (int t = 0; t < original.num_nodes(); t++) {
            if (before[s][t] != after[s][t]) mismatches++;
        }
    }
    return mismatches;
}


void test_tiny_graph_heuristic_order() {
    test::section("Tiny graph, heuristic order: distances unchanged after EVERY contraction");
    ch::Graph graph = load_tiny_graph();
    ch::ContractionResult hierarchy = ch::build_contraction_hierarchy(graph);
    InvariantReport report = check_invariant(graph, hierarchy.order, ch::ContractionOptions());
    std::cout << "  (checked " << report.pairs_checked << " (step, source, target) combinations, "
              << report.shortcuts << " shortcuts)\n";
    test::check(report.pairs_checked > 0, "some pairs were checked");
    test::check_equal(report.mismatches, 0, "uncontracted pairs whose distance changed");
}

void test_tiny_graph_any_order() {
    test::section("Tiny graph, 22 other orders: ANY order preserves distances");
    ch::Graph graph = load_tiny_graph();

    std::vector<std::vector<int>> orders;
    orders.push_back(identity_order(10));
    std::vector<int> reverse;
    for (int i = 9; i >= 0; i--) reverse.push_back(i);
    orders.push_back(reverse);
    for (unsigned seed = 1; seed <= 20; seed++) {
        orders.push_back(random_order(10, seed));
    }

    long long mismatches = 0;
    long long fewest = -1;
    long long most = -1;
    for (const std::vector<int>& order : orders) {
        InvariantReport report = check_invariant(graph, order, ch::ContractionOptions());
        mismatches += report.mismatches;
        if (fewest == -1 || report.shortcuts < fewest) fewest = report.shortcuts;
        if (most == -1 || report.shortcuts > most) most = report.shortcuts;
    }
    test::check_equal(mismatches, 0, "distance changes over all 22 orders");
    std::cout << "  (info: shortcuts created ranged from " << fewest << " to " << most
              << " depending on the order)\n";
}

void test_weak_witness_search() {
    test::section("Tiny graph, weakened witness search: more shortcuts, same distances");
    ch::Graph graph = load_tiny_graph();
    ch::ContractionResult hierarchy = ch::build_contraction_hierarchy(graph);

    const int limits[2] = {1, 0};
    for (int limit : limits) {
        ch::ContractionOptions weak;
        weak.max_settled_nodes = limit;
        InvariantReport report = check_invariant(graph, hierarchy.order, weak);
        test::check_equal(report.mismatches, 0,
                          "max_settled_nodes = " + std::to_string(limit) + ": distance changes (" +
                              std::to_string(report.shortcuts) + " shortcuts)");
    }
}

void test_missing_shortcut_is_detected() {
    test::section("Negative control: removing C WITHOUT its shortcut breaks B -> F");
    ch::Graph graph = load_tiny_graph();

    ch::ContractionGraph with_shortcut(graph);
    ch::WitnessSearch search(10);
    with_shortcut.contract(C, ch::find_shortcuts(with_shortcut, C, search, ch::ContractionOptions()));
    ch::Weight correct = ch::dijkstra(with_shortcut.remaining_graph(), B).distance[F];

    ch::ContractionGraph without_shortcut(graph);
    without_shortcut.contract(C, {});  // leave out B -> F on purpose
    ch::Weight broken = ch::dijkstra(without_shortcut.remaining_graph(), B).distance[F];

    test::check_equal(correct, 1070, "with the shortcut, dist(B, F) stays 1070");
    test::check_equal(broken, 1075, "without it, dist(B, F) wrongly becomes 1075 (B->E->F)");
}

void test_final_augmented_graph() {
    test::section("Final augmented graph (original + all shortcuts)");
    ch::Graph graph = load_tiny_graph();
    ch::ContractionResult hierarchy = ch::build_contraction_hierarchy(graph);
    test::check_equal(count_augmented_mismatches(graph, hierarchy.augmented_graph), 0,
                      "all 100 pairs: augmented-graph distance differs from original");

    std::vector<ch::ExpectedDistance> rows = ch::load_expected_distances(data_dir + "/tiny_expected_distances.csv");
    int wrong = 0;
    for (const ch::ExpectedDistance& row : rows) {
        int s = -1;
        int t = -1;
        for (int v = 0; v < graph.num_nodes(); v++) {
            if (graph.node(v).osm_id == row.source_osm_id) s = v;
            if (graph.node(v).osm_id == row.target_osm_id) t = v;
        }
        ch::Weight expected = row.distance == -1 ? ch::kInfinity : row.distance;
        if (ch::dijkstra(hierarchy.augmented_graph, s).distance[t] != expected) wrong++;
    }
    test::check_equal(wrong, 0, "hand-computed expected distances that differ on the augmented graph");
}

void test_random_graphs() {
    test::section("Random graphs: step-by-step invariant");
    long long pairs = 0;
    long long mismatches = 0;
    long long augmented_mismatches = 0;

    // 40 graphs, heuristic order
    for (int g = 0; g < 40; g++) {
        int n = 1 + (g % 30);
        int m = (g % 3 == 0) ? n : 3 * n;
        ch::Graph graph = (g % 2 == 0) ? test::make_random_graph(n, m, 7000u + g, 50)
                                       : test::make_random_geometric_graph(n, m, 7000u + g, 500);
        ch::ContractionResult hierarchy = ch::build_contraction_hierarchy(graph);
        InvariantReport report = check_invariant(graph, hierarchy.order, ch::ContractionOptions());
        pairs += report.pairs_checked;
        mismatches += report.mismatches;
        augmented_mismatches += count_augmented_mismatches(graph, hierarchy.augmented_graph);
    }
    // 20 graphs, random order, small budget
    for (int g = 0; g < 20; g++) {
        int n = 5 + g;
        ch::Graph graph = test::make_random_graph(n, 3 * n, 9000u + g, 50);
        ch::ContractionOptions small_budget;
        small_budget.max_settled_nodes = 3;
        InvariantReport report = check_invariant(graph, random_order(n, 100u + g), small_budget);
        pairs += report.pairs_checked;
        mismatches += report.mismatches;
    }
    std::cout << "  (checked " << pairs << " (step, source, target) combinations over 60 graphs)\n";
    test::check_equal(mismatches, 0, "uncontracted pairs whose distance changed during contraction");
    test::check_equal(augmented_mismatches, 0, "pairs whose distance differs in the final augmented graphs");
}

void test_fibonacci_witness_heap() {
    test::section("Fibonacci-heap witness search (Phase 4): step-by-step invariant");
    ch::ContractionOptions fibonacci;
    fibonacci.witness_heap = ch::HeapType::Fibonacci;

    ch::Graph tiny = load_tiny_graph();
    ch::ContractionResult tiny_hierarchy = ch::build_contraction_hierarchy(tiny, fibonacci);
    InvariantReport tiny_report = check_invariant(tiny, tiny_hierarchy.order, fibonacci);
    test::check_equal(tiny_report.mismatches, 0, "tiny graph: distance changes");
    test::check_equal(count_augmented_mismatches(tiny, tiny_hierarchy.augmented_graph), 0,
                      "tiny graph: final augmented-graph mismatches");

    long long pairs = 0;
    long long mismatches = 0;
    for (int g = 0; g < 30; g++) {
        int n = 2 + g;
        ch::Graph graph = (g % 2 == 0) ? test::make_random_graph(n, 3 * n, 11000u + g, 50)
                                       : test::make_random_geometric_graph(n, 3 * n, 11000u + g, 500);
        ch::ContractionOptions options = fibonacci;
        options.max_settled_nodes = (g % 3 == 0) ? 3 : 1000;  // some with a tiny budget
        ch::ContractionResult hierarchy = ch::build_contraction_hierarchy(graph, options);
        InvariantReport report = check_invariant(graph, hierarchy.order, options);
        pairs += report.pairs_checked;
        mismatches += report.mismatches;
    }
    std::cout << "  (checked " << pairs << " (step, source, target) combinations over 30 graphs)\n";
    test::check_equal(mismatches, 0, "random graphs: uncontracted pairs whose distance changed");
}

}  // namespace

int main(int argc, char* argv[]) {
    if (argc > 1) {
        data_dir = argv[1];
    }
    try {
        test_tiny_graph_heuristic_order();
        test_tiny_graph_any_order();
        test_weak_witness_search();
        test_missing_shortcut_is_detected();
        test_final_augmented_graph();
        test_random_graphs();
        test_fibonacci_witness_heap();
    } catch (const std::exception& error) {
        test::check(false, std::string("unexpected exception: ") + error.what());
    }
    return test::finish("test_shortcut_preservation");
}