// io.cpp
#include "ch/io.hpp"

#include <fstream>
#include <stdexcept>
#include <string>
#include <unordered_map>
#include <vector>

namespace ch {

namespace {

// builds "file:line: message"
std::runtime_error csv_error(const std::string& path, int line_number, const std::string& reason) {
    return std::runtime_error(path + ":" + std::to_string(line_number) + ": " + reason);
}

// removes spaces and \r at both ends
std::string trim(const std::string& text) {
    const std::string whitespace = " \t\r\n";
    size_t first = text.find_first_not_of(whitespace);
    if (first == std::string::npos) {
        return "";
    }
    size_t last = text.find_last_not_of(whitespace);
    return text.substr(first, last - first + 1);
}

// split on commas
std::vector<std::string> split_csv_line(const std::string& line) {
    std::vector<std::string> fields;
    std::string current;
    for (char c : line) {
        if (c == ',') {
            fields.push_back(trim(current));
            current.clear();
        } else {
            current += c;
        }
    }
    fields.push_back(trim(current));
    return fields;
}

long long parse_integer(const std::string& token, const std::string& path, int line_number,
                        const std::string& column) {
    size_t used = 0;
    long long value = 0;
    try {
        value = std::stoll(token, &used);
    } catch (const std::exception&) {
        throw csv_error(path, line_number, column + " '" + token + "' is not a whole number");
    }
    if (used != token.size()) {  // catches things like 12abc
        throw csv_error(path, line_number, column + " '" + token + "' is not a whole number");
    }
    return value;
}

double parse_decimal(const std::string& token, const std::string& path, int line_number,
                     const std::string& column) {
    size_t used = 0;
    double value = 0.0;
    try {
        value = std::stod(token, &used);
    } catch (const std::exception&) {
        throw csv_error(path, line_number, column + " '" + token + "' is not a number");
    }
    if (used != token.size()) {
        throw csv_error(path, line_number, column + " '" + token + "' is not a number");
    }
    return value;
}

// open file and check the header
void open_csv(const std::string& path, const std::string& expected_header, std::ifstream& file,
              int& line_number) {
    file.open(path);
    if (!file.is_open()) {
        throw std::runtime_error("cannot open file: " + path);
    }

    std::string header;
    if (!std::getline(file, header)) {
        throw std::runtime_error(path + ": file is empty, expected header '" + expected_header + "'");
    }
    line_number = 1;

    // Excel adds a BOM sometimes
    const std::string bom = "\xEF\xBB\xBF";
    if (header.compare(0, bom.size(), bom) == 0) {
        header = header.substr(bom.size());
    }

    if (trim(header) != expected_header) {
        throw csv_error(path, 1, "expected header '" + expected_header + "' but found '" +
                                     trim(header) + "'");
    }
}

// next non-empty row, false at EOF
bool next_row(std::ifstream& file, const std::string& path, int expected_columns,
              int& line_number, std::vector<std::string>& fields) {
    std::string line;
    while (std::getline(file, line)) {
        line_number++;
        if (trim(line).empty()) {
            continue;
        }
        fields = split_csv_line(line);
        if (static_cast<int>(fields.size()) != expected_columns) {
            throw csv_error(path, line_number,
                            "expected " + std::to_string(expected_columns) + " columns but found " +
                                std::to_string(fields.size()));
        }
        return true;
    }
    return false;
}

void read_nodes(const std::string& path, Graph& graph,
                std::unordered_map<long long, int>& osm_to_index) {
    std::ifstream file;
    int line_number = 0;
    open_csv(path, "id,lat,lon", file, line_number);

    std::vector<std::string> fields;
    while (next_row(file, path, 3, line_number, fields)) {
        long long osm_id = parse_integer(fields[0], path, line_number, "id");
        double lat = parse_decimal(fields[1], path, line_number, "lat");
        double lon = parse_decimal(fields[2], path, line_number, "lon");

        if (lat < -90.0 || lat > 90.0) {
            throw csv_error(path, line_number, "latitude " + fields[1] + " is outside [-90, 90]");
        }
        if (lon < -180.0 || lon > 180.0) {
            throw csv_error(path, line_number, "longitude " + fields[2] + " is outside [-180, 180]");
        }
        if (osm_to_index.count(osm_id) > 0) {
            throw csv_error(path, line_number, "duplicate node id " + fields[0]);
        }

        int index = graph.add_node(osm_id, lat, lon);
        osm_to_index[osm_id] = index;
    }
}

// osm id -> index
int lookup_node(const std::unordered_map<long long, int>& osm_to_index, long long osm_id,
                const std::string& path, int line_number) {
    auto found = osm_to_index.find(osm_id);
    if (found == osm_to_index.end()) {
        throw csv_error(path, line_number,
                        "edge uses node id " + std::to_string(osm_id) + " which is not in the nodes file");
    }
    return found->second;
}

void read_edges(const std::string& path, Graph& graph,
                const std::unordered_map<long long, int>& osm_to_index, LoadReport& report) {
    std::ifstream file;
    int line_number = 0;
    open_csv(path, "from,to,weight", file, line_number);

    std::vector<std::string> fields;
    while (next_row(file, path, 3, line_number, fields)) {
        report.edge_rows_read++;

        long long from_osm = parse_integer(fields[0], path, line_number, "from");
        long long to_osm = parse_integer(fields[1], path, line_number, "to");
        Weight weight = parse_integer(fields[2], path, line_number, "weight");
        if (weight < 0) {
            throw csv_error(path, line_number, "negative weight " + fields[2] + " is not allowed");
        }

        int from = lookup_node(osm_to_index, from_osm, path, line_number);
        int to = lookup_node(osm_to_index, to_osm, path, line_number);

        if (from == to) {
            report.self_loops_skipped++;  // useless for shortest path
            continue;
        }

        bool already_had_edge = graph.find_edge(from, to) != -1;
        graph.add_edge_keep_min(from, to, weight);
        if (already_had_edge) {
            report.parallel_edges_merged++;
        }
    }
}

}  // namespace

Graph load_graph_csv(const std::string& nodes_path, const std::string& edges_path,
                     LoadReport& report) {
    report = LoadReport();
    Graph graph;

    // only used while loading
    std::unordered_map<long long, int> osm_to_index;

    read_nodes(nodes_path, graph, osm_to_index);
    read_edges(edges_path, graph, osm_to_index, report);

    report.nodes_loaded = graph.num_nodes();
    report.edges_loaded = graph.num_edges();
    return graph;
}

Graph load_graph_csv(const std::string& nodes_path, const std::string& edges_path) {
    LoadReport unused_report;
    return load_graph_csv(nodes_path, edges_path, unused_report);
}

std::vector<ExpectedDistance> load_expected_distances(const std::string& path) {
    std::ifstream file;
    int line_number = 0;
    open_csv(path, "source,target,distance", file, line_number);

    std::vector<ExpectedDistance> expected;
    std::vector<std::string> fields;
    while (next_row(file, path, 3, line_number, fields)) {
        ExpectedDistance row;
        row.source_osm_id = parse_integer(fields[0], path, line_number, "source");
        row.target_osm_id = parse_integer(fields[1], path, line_number, "target");
        row.distance = parse_integer(fields[2], path, line_number, "distance");
        if (row.distance < -1) {
            throw csv_error(path, line_number, "distance must be >= 0, or -1 for unreachable");
        }
        expected.push_back(row);
    }
    return expected;
}

}  // namespace ch