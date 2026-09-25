# Contraction Hierarchies Route Planner

A C++ implementation of shortest-path algorithms for road networks, built
for a Data Structures & Algorithms course. It implements and compares three
approaches to shortest-path queries: **Dijkstra's algorithm**, **A\***, and
**Contraction Hierarchies (CH)**.

## Motivation

Dijkstra's algorithm is too slow for real-time route queries on large road
networks, since every query re-explores much of the graph. Contraction
Hierarchies (Geisberger et al., 2008) fixes this with a one-time
preprocessing step that inserts "shortcut" edges, so later queries only
need to explore a small, structured subset of the graph. This project
implements CH from scratch and measures its preprocessing cost against the
query-time speedup it gives over Dijkstra and A*.

## DSA Concepts Used

- Graph (adjacency list representation)
- Priority queues (binary heap and Fibonacci heap)
- Greedy algorithms (Dijkstra, node-ordering heuristic)
- Bidirectional search (CH queries)
- Hashing (OSM ID to graph index mapping)

## Project Structure

```
contraction-hierarchies/
├── README.md
├── CMakeLists.txt
├── cpp/
│   ├── include/ch/     # Header files (public interfaces)
│   ├── src/            # Implementation files
│   ├── apps/           # Command-line executables (preprocess, query, benchmark)
│   └── tests/          # Unit tests
├── python/             # OSM data fetching, parsing, route visualization
├── data/
│   ├── raw/            # OSM extracts (gitignored)
│   ├── processed/      # Converted graph files (gitignored)
│   └── samples/        # Small hand-verified test graphs (committed)
├── docs/               # Design notes and project report
└── results/
    ├── benchmarks/     # Benchmark output data (gitignored)
    ├── routes/         # Rendered route images (gitignored)
    └── figures/        # Final report figures (committed)
```

## Build

Requires CMake 3.10+ and a C++17 compiler.

```bash
mkdir build && cd build
cmake ..
make
```

## Testing

Correctness is checked against small, hand-verified sample graphs in
`data/samples/`, and against randomly generated graphs where CH results
must match plain Dijkstra exactly.

## References

- Geisberger, R., Sanders, P., Schultes, D., & Delling, D. (2008).
  *Contraction Hierarchies: Faster and Simpler Hierarchical Routing in Road
  Networks.* WEA 2008.
- [OpenStreetMap Overpass API](https://wiki.openstreetmap.org/wiki/Overpass_API)