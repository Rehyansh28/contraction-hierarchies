// query_ch.cpp - one query on a saved hierarchy
// usage: query_ch <graph.ch> <source_osm_id> <target_osm_id> [--route-out route.csv] [--verify nodes.csv edges.csv]
// --verify also runs plain dijkstra (exit code 3 if it doesn't match)
#include <chrono>
#include <exception>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

#include "ch/bidirectional_query.hpp"
#include "ch/ch_graph.hpp"
#include "ch/dijkstra.hpp"
#include "ch/io.hpp"

namespace {

int usage() {
    std::cerr << "Usage: query_ch <graph.ch> <source_osm_id> <target_osm_id> "
                 "[--route-out route.csv] [--verify nodes.csv edges.csv]\n";
    return 2;
}

void write_route(const std::string& path, const ch::CHGraph& hierarchy, const std::vector<int>& route) {
    std::ofstream out(path, std::ios::binary);  // binary, so LF everywhere
    if (!out.is_open()) {
        throw std::runtime_error("cannot write route file " + path);
    }
    const ch::Graph& graph = hierarchy.augmented_graph();
    out << "order,osm_id,lat,lon,cumulative_m\n";
    out << std::setprecision(10);
    ch::Weight cumulative = 0;
    for (size_t k = 0; k < route.size(); k++) {
        if (k > 0) {
            int position = graph.find_edge(route[k - 1], route[k]);  // original road
            cumulative += graph.out_edges(route[k - 1])[position].weight;
        }
        const ch::Node& node = graph.node(route[k]);
        out << k << "," << node.osm_id << "," << node.lat << "," << node.lon << "," << cumulative << "\n";
    }
}

}  // namespace

int main(int argc, char* argv[]) {
    if (argc < 4) {
        return usage();
    }
    std::string route_path;
    std::string verify_nodes;
    std::string verify_edges;
    for (int i = 4; i < argc; i++) {
        std::string flag = argv[i];
        if (flag == "--route-out" && i + 1 < argc) {
            route_path = argv[++i];
        } else if (flag == "--verify" && i + 2 < argc) {
            verify_nodes = argv[++i];
            verify_edges = argv[++i];
        } else {
            return usage();
        }
    }

    try {
        long long source_osm = std::stoll(argv[2]);
        long long target_osm = std::stoll(argv[3]);

        ch::CHGraph hierarchy = ch::CHGraph::load(argv[1]);
        int source = hierarchy.find_node_by_osm_id(source_osm);
        int target = hierarchy.find_node_by_osm_id(target_osm);
        if (source == -1 || target == -1) {
            std::cerr << "Error: OSM id " << (source == -1 ? source_osm : target_osm) << " is not in the graph\n";
            return 1;
        }

        ch::CHQuery query(hierarchy);
        auto start = std::chrono::steady_clock::now();
        ch::CHQueryResult result = query.run(source, target, true);
        double query_us = std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now() - start).count();

        if (result.distance == ch::kInfinity) {
            std::cout << "Target is unreachable from source\n";
        } else {
            std::cout << "Distance:      " << result.distance << " m (" << static_cast<double>(result.distance) / 1000.0
                      << " km)\n";
            std::cout << "Route:         " << result.route.size() << " nodes\n";
            std::cout << "Meeting node:  OSM " << hierarchy.augmented_graph().node(result.meeting_node).osm_id << "\n";
        }
        std::cout << "Nodes settled: " << result.nodes_settled << " (forward + backward)\n";
        std::cout << "Query time:    " << query_us << " us (including route unpacking)\n";

        if (!route_path.empty() && result.distance != ch::kInfinity) {
            write_route(route_path, hierarchy, result.route);
            std::cout << "Route written to " << route_path << "\n";
        }

        if (!verify_nodes.empty()) {
            ch::Graph original = ch::load_graph_csv(verify_nodes, verify_edges);
            int s = -1;
            int t = -1;
            for (int v = 0; v < original.num_nodes(); v++) {
                if (original.node(v).osm_id == source_osm) s = v;
                if (original.node(v).osm_id == target_osm) t = v;
            }
            ch::Weight reference = ch::dijkstra(original, s, t).distance[t];
            bool match = reference == result.distance;
            std::cout << "Verify with Dijkstra: " << (reference == ch::kInfinity ? std::string("unreachable") : std::to_string(reference))
                      << (match ? "  -> MATCH\n" : "  -> MISMATCH\n");
            if (!match) {
                return 3;
            }
        }
    } catch (const std::exception& error) {
        std::cerr << "Error: " << error.what() << "\n";
        return 1;
    }
    return 0;
}