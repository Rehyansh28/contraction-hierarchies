# Contraction Hierarchies Route Planner

[![build-test](https://github.com/Rehyansh28/contraction-hierarchies/actions/workflows/build-test.yml/badge.svg)](https://github.com/Rehyansh28/contraction-hierarchies/actions/workflows/build-test.yml)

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

## DSA Concepts & Algorithmic Details

- **Graph representation & preprocessing:** directed weighted adjacency lists with
  integer weights in metres (`cpp/include/ch/graph.hpp`). During ingestion
  (`python/build_graph.py`) the graph is pruned to its largest strongly connected
  component (iterative Kosaraju), so every node pair is mutually reachable.
- **Priority queues (binary vs. Fibonacci heap):** two custom implementations. The
  array-based binary heap (with a position array) gives $O(\log V)$ `push` and
  `decrease_key`. The pointer-based Fibonacci heap gives $O(1)$ amortized
  `decrease_key` and $O(\log V)$ amortized `pop_min`. Both are used by Dijkstra,
  A* and the witness searches, so they can be compared directly.
- **Node ordering & lazy contraction:** a greedy importance heuristic,
  `priority = edge difference + deleted neighbours`, where the edge difference is
  the number of shortcuts a contraction would add minus the edges it removes. The
  node with the smallest priority is contracted first. Priorities are maintained
  lazily: the popped node's priority is recomputed and the node is re-inserted if
  it is no longer the minimum, and the priorities of its neighbours are updated
  after every contraction.
- **Local witness search:** while contracting a node `v`, a bounded Dijkstra
  search (limited by distance and by a settled-node budget, default 1000) checks
  for each pair of neighbours `(u, w)` whether another path avoiding `v` is at
  least as short. A shortcut `(u, w)` is added only if no such witness exists.
  Stopping the search early can only add unnecessary shortcuts, never change
  distances.
- **Bidirectional CH query & path unpacking:** a forward search on the upward
  graph $G^\uparrow$ and a backward search on the downward graph $G^\downarrow$
  (stored reversed), each only moving to higher-ranked nodes. A side stops when
  its smallest key is at least the best distance found. The result is then
  expanded by recursively unpacking each shortcut into the original road nodes.
- **A\* search:** goal-directed search with an admissible haversine (great-circle)
  distance heuristic. Edge weights are rounded up and the heuristic rounded down,
  so it never overestimates.
- **Hashing:** an `unordered_map` from 64-bit OSM node IDs to contiguous 0-indexed
  vertex IDs ($O(1)$ average lookup), used while loading the CSV files so the
  algorithms themselves work on plain integer indices.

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
├── python/             # OSM data fetching, parsing, route visualization, plots
├── data/
│   ├── raw/            # OSM extracts (gitignored)
│   ├── processed/      # Converted graph files (gitignored)
│   └── samples/        # Small hand-verified test graphs
└── results/
    ├── benchmarks/     # Benchmark output data
    ├── routes/         # Rendered route maps
    └── figures/        # Final report figures
```

## Requirements

- CMake 3.16 or newer (3.20 or newer for `ctest --test-dir`) and a C++17 compiler:
  - Linux / WSL: GCC 9+ or Clang
  - macOS: Apple Clang
  - Windows: Visual Studio 2019/2022 (MSVC) or MinGW-w64 GCC
- Python 3.9+. `osm_fetch.py`, `build_graph.py`, `visualize_route.py`,
  `machine_specs.py` and the unit tests use only the Python standard library.
  `matplotlib` is needed only for `plot_benchmarks.py`.

## Build and Test

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build
ctest --test-dir build --output-on-failure
```

On Windows with Visual Studio, use `cmake --build build --config Release` and
`ctest --test-dir build -C Release --output-on-failure`. The executables are then
in `build\Release`.

`ctest` runs 10 tests: the 7 C++ test programs plus smoke tests of the 3
command-line tools on the tiny sample graph. Correctness is checked against
small, hand-verified sample graphs in `data/samples/`, and against randomly
generated graphs where CH results must match plain Dijkstra exactly.

The 6 Python unit tests are run separately:

```bash
python3 -m unittest discover -s python -p "test_*.py"
```

## Usage

```bash
# 1. download once (cached in data/raw/, needs internet)
python3 python/osm_fetch.py --name jodhpur_small --bbox 26.27,73.00,26.31,73.04

# 2. one-way handling, integer weights, largest strongly connected component
python3 python/build_graph.py --input data/raw/jodhpur_small.json --out-prefix data/processed/jodhpur_small

# 3. preprocess once, then query (OSM node ids)
./build/preprocess_ch data/processed/jodhpur_small_nodes.csv data/processed/jodhpur_small_edges.csv data/processed/jodhpur_small.ch

./build/query_ch data/processed/jodhpur_small.ch 8499773934 2008637436 --route-out results/routes/route.csv \
    --verify data/processed/jodhpur_small_nodes.csv data/processed/jodhpur_small_edges.csv

# 4. draw the route on a map
python3 python/visualize_route.py --route results/routes/route.csv --out results/routes/route.html --serve

# 5. benchmark, record the machine, plot
./build/benchmark data/processed/jodhpur_small_nodes.csv data/processed/jodhpur_small_edges.csv \
    --label jodhpur_small --queries 500 --seed 1 --preprocess-runs 5 --query-repeats 5 --out-dir results/benchmarks

python3 python/machine_specs.py --build-dir build --out results/benchmarks/machine_specs.txt

python3 python/plot_benchmarks.py --bench-dir results/benchmarks --out-dir results/figures
```

On Windows use `py` instead of `python3`, backslashes in paths, and `.exe`
executables from `build\Release`.

**Maps:** open them with `--serve` (or run `py -m http.server` in the folder and
open the page from `localhost`). OpenStreetMap blocks the map tiles with a 403
error when the HTML file is opened directly from disk.

## Results

All numbers come from the files in `results/benchmarks/` and
`results/figures/plotted_values.txt`. Hardware and build are recorded in
`results/benchmarks/machine_specs.txt`: Apple M4 (10 cores, 24 GB RAM), macOS on
arm64, Apple Clang 21, Release `-O2`, single-threaded.

Preprocessing, binary heap vs Fibonacci heap **inside the witness search**
(median of 5 alternating runs):

| Dataset | Nodes / edges | Binary heap | Fibonacci heap | Shortcuts |
|---|---|---|---|---|
| jodhpur_small | 12 616 / 25 865 | 0.101 s | 0.160 s | 26 477 |
| jodhpur_large | 80 214 / 175 471 | 1.149 s | 1.817 s | 184 190 |

Both heaps built identical hierarchies.

> **Key Takeaway on Heaps:** the binary heap was faster in both datasets. Road
> networks are sparse and roughly planar, so `decrease_key` is rare in the witness
> searches (0.16 and 0.25 per `pop_min`). The Fibonacci heap's $O(1)$ amortized
> `decrease_key` therefore never pays for its extra cost: pointer chasing and
> poorer CPU cache locality compared with the array-based binary heap. (The
> operation counts are measured; the cache-locality explanation is the standard
> one and was not measured separately.)

Queries (500 random pairs per dataset, repeated 5 times). The speedup is the
median of the 5 per-repeat speedups (Dijkstra with binary heap divided by CH),
with the min to max range in brackets:

| Dataset | Dijkstra (binary) | Dijkstra (Fibonacci) | A* | CH | CH speedup |
|---|---|---|---|---|---|
| jodhpur_small | 341.9 µs | 545.0 µs | 148.6 µs | 4.6 µs | 74× (70–77×) |
| jodhpur_large | 2 311.6 µs | 4 040.6 µs | 730.1 µs | 15.5 µs | 152× (142–164×) |

Nodes settled per query (mean over all queries; `mean_nodes_settled` in
`results/benchmarks/*_summary.csv`):

| Dataset | Dijkstra | A* | CH |
|---|---|---|---|
| jodhpur_small | 6 401 | 1 956 | 68 |
| jodhpur_large | 39 578 | 9 800 | 174 |

Every algorithm's distance matched Dijkstra on every query (0 mismatches).

### Benchmark plots

![Query time](results/figures/query_time.png)

![CH speedup over Dijkstra](results/figures/speedup.png)

![Preprocessing time](results/figures/preprocessing_time.png)

![Nodes settled per query](results/figures/nodes_settled.png)

### Sample route

![Sample Route Visualization](results/figures/route_preview.png)

## Limitations

- All timings come from one machine.
- Heap operations are counted only in the witness search, and single operations are not timed.
- Weights are distances, not travel times.
- The CH query has no stall-on-demand.
- The map pages need internet access (Leaflet and OpenStreetMap tiles).

## Future Scope

- Stall-on-demand in the query to settle fewer nodes.
- Travel-time weights from road speed limits (the A* heuristic would then use the maximum speed).
- Larger regions: a different data source than the Overpass API (for example OSM extracts) and a more compact graph layout such as CSR (Compressed Sparse Row).

## References

- Geisberger, R., Sanders, P., Schultes, D., & Delling, D. (2008).
  *Contraction Hierarchies: Faster and Simpler Hierarchical Routing in Road
  Networks.* WEA 2008.
- [OpenStreetMap Overpass API](https://wiki.openstreetmap.org/wiki/Overpass_API)
- Road data © OpenStreetMap contributors, available under the
  [ODbL](https://www.openstreetmap.org/copyright).
