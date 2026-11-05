// Benchmarks Dijkstra, A*, and CH on the same set of random queries.
// Checks all results against Dijkstra and records timing/preprocessing data.
// Usage and output files are controlled through the command-line options below.

#include <chrono>
#include <exception>
#include <fstream>
#include <iostream>
#include <random>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "ch/astar.hpp"
#include "ch/bidirectional_query.hpp"
#include "ch/ch_graph.hpp"
#include "ch/contraction.hpp"
#include "ch/dijkstra.hpp"
#include "ch/io.hpp"

namespace {

int usage() {
    std::cerr << "Usage: benchmark <nodes.csv> <edges.csv> --label NAME [--queries N] [--seed S] "
                 "[--max-settled M] [--preprocess-runs R] [--query-repeats K] [--out-dir DIR]\n";
    return 2;
}

struct Measurement {
    ch::Weight distance = ch::kInfinity;
    double time_us = 0.0;
    int nodes_settled = 0;
};

struct AlgorithmRun {
    std::string name;
    std::vector<Measurement> results;  // one per query
};

struct PreprocessRun {
    std::string heap_name;
    int run = 0;
    double milliseconds = 0.0;
    long long shortcuts = 0;
    long long augmented_edges = 0;
    ch::HeapOperationCounts counts;  // heap ops of this run
};

bool same_counts(const ch::HeapOperationCounts& a, const ch::HeapOperationCounts& b) {
    return a.searches == b.searches && a.push == b.push && a.pop_min == b.pop_min &&
           a.decrease_key == b.decrease_key;
}

// same ranks and same augmented edges?
bool same_hierarchy(const ch::ContractionResult& a, const ch::ContractionResult& b) {
    if (a.rank != b.rank || a.augmented_graph.num_nodes() != b.augmented_graph.num_nodes()) return false;
    for (int u = 0; u < a.augmented_graph.num_nodes(); u++) {
        const std::vector<ch::Edge>& x = a.augmented_graph.out_edges(u);
        const std::vector<ch::Edge>& y = b.augmented_graph.out_edges(u);
        if (x.size() != y.size()) return false;
        for (size_t k = 0; k < x.size(); k++) {
            if (x[k].to != y[k].to || x[k].weight != y[k].weight || x[k].via != y[k].via) return false;
        }
    }
    return true;
}

double microseconds_between(std::chrono::steady_clock::time_point a, std::chrono::steady_clock::time_point b) {
    return std::chrono::duration<double, std::micro>(b - a).count();
}

}  // namespace

int main(int argc, char* argv[]) {
    if (argc < 3) {
        return usage();
    }
    std::string nodes_path = argv[1];
    std::string edges_path = argv[2];
    std::string label;
    std::string out_dir = "results/benchmarks";
    int num_queries = 200;
    int preprocess_runs = 5;
    int query_repeats = 1;
    unsigned seed = 1;
    ch::ContractionOptions options;

    try {
        for (int i = 3; i < argc; i++) {
            std::string flag = argv[i];
            if (i + 1 >= argc) return usage();
            std::string value = argv[++i];
            if (flag == "--label") label = value;
            else if (flag == "--queries") num_queries = std::stoi(value);
            else if (flag == "--seed") seed = static_cast<unsigned>(std::stoul(value));
            else if (flag == "--max-settled") options.max_settled_nodes = std::stoi(value);
            else if (flag == "--preprocess-runs") preprocess_runs = std::stoi(value);
            else if (flag == "--query-repeats") query_repeats = std::stoi(value);
            else if (flag == "--out-dir") out_dir = value;
            else return usage();
        }
    } catch (const std::exception&) {
        return usage();
    }
    if (label.empty() || num_queries <= 0 || options.max_settled_nodes < 0 || preprocess_runs <= 0 ||
        query_repeats <= 0) {
        return usage();
    }

    try {
        ch::Graph graph = ch::load_graph_csv(nodes_path, edges_path);
        int n = graph.num_nodes();
        if (n == 0) {
            std::cerr << "Error: the graph is empty\n";
            return 1;
        }
        std::cout << "Graph '" << label << "': " << n << " nodes, " << graph.num_edges() << " edges\n";

        // 1. preprocessing, binary and fibonacci runs alternate (so machine drift hits both)
        std::vector<PreprocessRun> preprocess_log;
        ch::ContractionResult contraction;  // first binary run, used for queries
        ch::ContractionResult fibonacci_contraction;  // first fibonacci run
        double binary_total_ms = 0.0;
        for (int run = 1; run <= preprocess_runs; run++) {
            for (int h = 0; h < 2; h++) {
                ch::ContractionOptions run_options = options;
                run_options.witness_heap = (h == 0) ? ch::HeapType::Binary : ch::HeapType::Fibonacci;

                auto start = std::chrono::steady_clock::now();
                ch::ContractionResult result = ch::build_contraction_hierarchy(graph, run_options);
                ch::CHGraph split(result);  // split counts as preprocessing
                double ms = microseconds_between(start, std::chrono::steady_clock::now()) / 1000.0;

                PreprocessRun entry;
                entry.heap_name = (h == 0) ? "binary" : "fibonacci";
                entry.run = run;
                entry.milliseconds = ms;
                entry.shortcuts = static_cast<long long>(result.shortcuts.size());
                entry.augmented_edges = result.augmented_graph.num_edges();
                entry.counts = result.witness_operations;
                preprocess_log.push_back(entry);
                std::cout << "CH preprocessing run " << run << " (witness heap " << entry.heap_name << "): " << ms
                          << " ms, " << entry.shortcuts << " shortcuts\n";

                if (h == 0) binary_total_ms += ms;
                if (run == 1 && h == 0) contraction = std::move(result);
                if (run == 1 && h == 1) fibonacci_contraction = std::move(result);
            }
        }
        double preprocess_ms = binary_total_ms / preprocess_runs;  // mean of binary runs
        bool identical = same_hierarchy(contraction, fibonacci_contraction);
        std::cout << "Fibonacci-witness hierarchy identical to binary-witness hierarchy: "
                  << (identical ? "yes" : "no") << "\n";
        ch::CHGraph hierarchy(contraction);
        ch::CHGraph fibonacci_hierarchy(fibonacci_contraction);

        // 2. query pairs
        std::mt19937 generator(seed);
        std::uniform_int_distribution<int> pick(0, n - 1);
        std::vector<int> sources;
        std::vector<int> targets;
        for (int k = 0; k < num_queries; k++) {
            sources.push_back(pick(generator));
            targets.push_back(pick(generator));
        }

        // 3. run all algorithms on all pairs
        std::vector<AlgorithmRun> runs(4);
        runs[0].name = "dijkstra_binary";
        runs[1].name = "dijkstra_fibonacci";
        runs[2].name = "astar_binary";
        runs[3].name = "ch_bidirectional";
        ch::CHQuery ch_query(hierarchy);

        // results[(repeat - 1) * N + k]
        for (int repeat = 1; repeat <= query_repeats; repeat++) {
        for (int a = 0; a < 4; a++) {
            for (int k = 0; k < num_queries; k++) {
                int s = sources[k];
                int t = targets[k];
                Measurement m;
                auto t0 = std::chrono::steady_clock::now();
                if (a == 0 || a == 1) {
                    ch::HeapType heap = (a == 0) ? ch::HeapType::Binary : ch::HeapType::Fibonacci;
                    ch::ShortestPathResult r = ch::dijkstra(graph, s, t, heap);
                    m.distance = r.distance[t];
                    m.nodes_settled = r.nodes_settled;
                } else if (a == 2) {
                    ch::ShortestPathResult r = ch::astar(graph, s, t, ch::HeapType::Binary);
                    m.distance = r.distance[t];
                    m.nodes_settled = r.nodes_settled;
                } else {
                    ch::CHQueryResult r = ch_query.run(s, t, false);  // distance only
                    m.distance = r.distance;
                    m.nodes_settled = r.nodes_settled;
                }
                m.time_us = microseconds_between(t0, std::chrono::steady_clock::now());
                runs[a].results.push_back(m);
            }
        }
        std::cout << "  finished query repeat " << repeat << " of " << query_repeats << "\n";
        }
        int total_measurements = query_repeats * num_queries;

        // 3b. check the fibonacci hierarchy too
        int fibonacci_ch_mismatches = 0;
        ch::CHQuery fibonacci_query(fibonacci_hierarchy);
        for (int k = 0; k < num_queries; k++) {
            if (fibonacci_query.run(sources[k], targets[k], false).distance != runs[0].results[k].distance) {
                fibonacci_ch_mismatches++;
            }
        }
        int binary_ch_mismatches = 0;
        for (int k = 0; k < total_measurements; k++) {
            if (runs[3].results[k].distance != runs[0].results[k].distance) binary_ch_mismatches++;
        }
        std::cout << "  CH on the Fibonacci-witness hierarchy: " << fibonacci_ch_mismatches
                  << " mismatches vs Dijkstra\n";

        std::string preprocess_path = out_dir + "/" + label + "_preprocessing.csv";
        std::ofstream preprocess_out(preprocess_path, std::ios::binary);  // binary, LF everywhere
        if (!preprocess_out.is_open()) {
            throw std::runtime_error("cannot write " + preprocess_path + " (does the folder exist?)");
        }
        preprocess_out << "label,nodes,edges,witness_heap,witness_budget,run,preprocess_ms,shortcuts,"
                          "augmented_edges,ch_query_mismatches,same_hierarchy_as_binary\n";
        for (const PreprocessRun& entry : preprocess_log) {
            bool is_binary = entry.heap_name == "binary";
            preprocess_out << label << "," << n << "," << graph.num_edges() << "," << entry.heap_name << ","
                           << options.max_settled_nodes << "," << entry.run << "," << entry.milliseconds << ","
                           << entry.shortcuts << "," << entry.augmented_edges << ","
                           << (is_binary ? binary_ch_mismatches : fibonacci_ch_mismatches) << ","
                           << (is_binary || identical ? 1 : 0) << "\n";
        }

        // 3c. heap operation counts
        std::string operations_path = out_dir + "/" + label + "_witness_heap_operations.csv";
        std::ofstream operations_out(operations_path, std::ios::binary);
        if (!operations_out.is_open()) {
            throw std::runtime_error("cannot write " + operations_path);
        }
        operations_out << "label,nodes,edges,witness_heap,witness_budget,searches,push,pop_min,decrease_key,"
                          "decrease_key_per_pop_min,push_per_pop_min,pop_min_per_search,same_counts_in_all_runs\n";
        const char* heap_names[2] = {"binary", "fibonacci"};
        for (const char* heap_name : heap_names) {
            const PreprocessRun* first = nullptr;
            bool consistent = true;
            for (const PreprocessRun& entry : preprocess_log) {
                if (entry.heap_name != heap_name) continue;
                if (first == nullptr) first = &entry;
                else if (!same_counts(first->counts, entry.counts)) consistent = false;
            }
            const ch::HeapOperationCounts& c = first->counts;
            double pops = c.pop_min > 0 ? static_cast<double>(c.pop_min) : 1.0;
            double searches = c.searches > 0 ? static_cast<double>(c.searches) : 1.0;
            operations_out << label << "," << n << "," << graph.num_edges() << "," << heap_name << ","
                           << options.max_settled_nodes << "," << c.searches << "," << c.push << "," << c.pop_min
                           << "," << c.decrease_key << "," << static_cast<double>(c.decrease_key) / pops << ","
                           << static_cast<double>(c.push) / pops << "," << static_cast<double>(c.pop_min) / searches << ","
                           << (consistent ? 1 : 0) << "\n";
            std::cout << "  witness heap " << heap_name << ": " << c.searches << " searches, " << c.push
                      << " push, " << c.pop_min << " pop_min, " << c.decrease_key << " decrease_key\n";
        }

        // 4. per-query results
        std::string queries_path = out_dir + "/" + label + "_queries.csv";
        std::ofstream queries_out(queries_path, std::ios::binary);
        if (!queries_out.is_open()) {
            throw std::runtime_error("cannot write " + queries_path + " (does the folder exist?)");
        }
        queries_out << "label,repeat,query,source_osm,target_osm,algorithm,distance,time_us,nodes_settled\n";
        for (const AlgorithmRun& run : runs) {
            for (int index = 0; index < total_measurements; index++) {
                int k = index % num_queries;
                const Measurement& m = run.results[index];
                queries_out << label << "," << (index / num_queries + 1) << "," << k << ","
                            << graph.node(sources[k]).osm_id << ","
                            << graph.node(targets[k]).osm_id << "," << run.name << ","
                            << (m.distance == ch::kInfinity ? -1 : m.distance) << "," << m.time_us << ","
                            << m.nodes_settled << "\n";
            }
        }

        // 5. summary
        std::string summary_path = out_dir + "/" + label + "_summary.csv";
        std::ofstream summary_out(summary_path, std::ios::binary);
        if (!summary_out.is_open()) {
            throw std::runtime_error("cannot write " + summary_path);
        }
        summary_out << "label,nodes,edges,algorithm,witness_budget,seed,preprocess_ms,shortcuts,queries,"
                       "query_repeats,unreachable,mean_query_us,mean_nodes_settled,mismatches\n";
        std::cout << "\nalgorithm            mean query (us)   mean settled   mismatches\n";
        for (const AlgorithmRun& run : runs) {
            double total_time = 0.0;
            double total_settled = 0.0;
            int unreachable = 0;
            int mismatches = 0;
            for (int index = 0; index < total_measurements; index++) {
                const Measurement& m = run.results[index];
                total_time += m.time_us;
                total_settled += m.nodes_settled;
                if (index < num_queries && m.distance == ch::kInfinity) unreachable++;  // count each pair once
                if (m.distance != runs[0].results[index].distance) mismatches++;
            }
            bool is_ch = run.name == "ch_bidirectional";
            summary_out << label << "," << n << "," << graph.num_edges() << "," << run.name << ","
                        << options.max_settled_nodes << "," << seed << ","
                        << (is_ch ? std::to_string(preprocess_ms) : std::string("")) << ","
                        << (is_ch ? std::to_string(contraction.shortcuts.size()) : std::string("")) << ","
                        << num_queries << "," << query_repeats << "," << unreachable << ","
                        << total_time / total_measurements << "," << total_settled / total_measurements << ","
                        << mismatches << "\n";
            std::cout << "  " << run.name << std::string(21 - run.name.size(), ' ') << total_time / total_measurements
                      << "\t\t" << total_settled / total_measurements << "\t\t" << mismatches << "\n";
        }
        std::cout << "\nWrote " << queries_path << "\nWrote " << summary_path << "\nWrote " << preprocess_path
                  << "\nWrote " << operations_path << "\n";
    } catch (const std::exception& error) {
        std::cerr << "Error: " << error.what() << "\n";
        return 1;
    }
    return 0;
}