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

cpp/ C++ core: graph, algorithms, CH preprocessing and query
include/ch/ Header files
src/ Implementation files
apps/ Command-line executables
tests/ Unit tests
python/ OSM data fetching, parsing, and route visualization
data/ Sample graphs (committed) and OSM extracts (gitignored)
docs/ Design notes and report
results/ Benchmark outputs and rendered routes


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