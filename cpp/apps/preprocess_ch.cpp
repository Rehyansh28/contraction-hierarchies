// preprocess_ch.cpp - builds the hierarchy from the CSVs and saves it
// usage: preprocess_ch <nodes.csv> <edges.csv> <output.ch> [--max-settled N] [--witness-heap binary|fibonacci]
#include <chrono>
#include <exception>
#include <iostream>
#include <string>

#include "ch/ch_graph.hpp"
#include "ch/contraction.hpp"
#include "ch/io.hpp"

namespace {

double milliseconds_since(std::chrono::steady_clock::time_point start) {
    return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
}

int usage() {
    std::cerr << "Usage: preprocess_ch <nodes.csv> <edges.csv> <output.ch> [--max-settled N] "
                 "[--witness-heap binary|fibonacci]\n";
    return 2;
}

}  // namespace

int main(int argc, char* argv[]) {
    if (argc < 4) {
        return usage();
    }
    std::string nodes_path = argv[1];
    std::string edges_path = argv[2];
    std::string output_path = argv[3];

    ch::ContractionOptions options;
    for (int i = 4; i < argc; i += 2) {
        if (i + 1 >= argc) {
            return usage();  // flag has no value
        }
        std::string flag = argv[i];
        std::string value = argv[i + 1];
        if (flag == "--max-settled") {
            try {
                options.max_settled_nodes = std::stoi(value);
            } catch (const std::exception&) {
                return usage();
            }
            if (options.max_settled_nodes < 0) {
                return usage();
            }
        } else if (flag == "--witness-heap") {
            if (value == "binary") {
                options.witness_heap = ch::HeapType::Binary;
            } else if (value == "fibonacci") {
                options.witness_heap = ch::HeapType::Fibonacci;
            } else {
                return usage();
            }
        } else {
            return usage();
        }
    }
    std::string heap_name = options.witness_heap == ch::HeapType::Fibonacci ? "fibonacci" : "binary";

    try {
        auto start = std::chrono::steady_clock::now();
        ch::LoadReport report;
        ch::Graph graph = ch::load_graph_csv(nodes_path, edges_path, report);
        double load_ms = milliseconds_since(start);
        std::cout << "Loaded graph: " << graph.num_nodes() << " nodes, " << graph.num_edges() << " edges ("
                  << report.self_loops_skipped << " self-loops skipped, " << report.parallel_edges_merged
                  << " parallel edges merged) in " << load_ms << " ms\n";

        start = std::chrono::steady_clock::now();
        ch::ContractionResult result = ch::build_contraction_hierarchy(graph, options);
        ch::CHGraph hierarchy(result);
        double preprocess_ms = milliseconds_since(start);

        std::cout << "Preprocessing (witness heap " << heap_name << ", witness budget " << options.max_settled_nodes
                  << "): " << preprocess_ms << " ms\n";
        std::cout << "  shortcuts created:      " << result.shortcuts.size() << "\n";
        std::cout << "  augmented graph edges:  " << result.augmented_graph.num_edges() << " (original "
                  << graph.num_edges() << ")\n";
        std::cout << "  upward / backward edges: " << hierarchy.num_upward_edges() << " / "
                  << hierarchy.num_backward_edges() << "\n";

        start = std::chrono::steady_clock::now();
        hierarchy.save(output_path);
        std::cout << "Saved hierarchy to " << output_path << " in " << milliseconds_since(start) << " ms\n";
    } catch (const std::exception& error) {
        std::cerr << "Error: " << error.what() << "\n";
        return 1;
    }
    return 0;
}