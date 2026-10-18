// io.hpp - read graph from csv files
// osm ids -> 0..n-1 using an unordered_map (only while loading)
#ifndef CH_IO_HPP
#define CH_IO_HPP

#include <string>
#include <vector>

#include "ch/graph.hpp"

namespace ch {

// info about what the loader did, used in tests
struct LoadReport {
    int nodes_loaded = 0;
    long long edge_rows_read = 0;
    long long edges_loaded = 0;
    long long self_loops_skipped = 0;
    long long parallel_edges_merged = 0;  // duplicate from->to rows, keeps smallest
};

struct ExpectedDistance {
    long long source_osm_id = 0;
    long long target_osm_id = 0;
    Weight distance = 0;  // -1 if unreachable
};

// throws runtime_error if the file is bad
Graph load_graph_csv(const std::string& nodes_path, const std::string& edges_path,
                     LoadReport& report);

Graph load_graph_csv(const std::string& nodes_path, const std::string& edges_path);

std::vector<ExpectedDistance> load_expected_distances(const std::string& path);

}  // namespace ch

#endif  // CH_IO_HPP