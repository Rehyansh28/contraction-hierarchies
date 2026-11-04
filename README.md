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
├── python/             # OSM data fetching, parsing, route visualization, plots
├── data/
│   ├── raw/            # OSM extracts (gitignored)
│   ├── processed/      # Converted graph files (gitignored)
│   └── samples/        # Small hand-verified test graphs (committed)
└── results/
    ├── benchmarks/     # Benchmark output data (committed)
    ├── routes/         # Rendered route maps (committed)
    └── figures/        # Final report figures (committed)
```

## Requirements

- CMake 3.16 or newer (3.20 or newer for `ctest --test-dir`) and a C++17 compiler:
  Apple Clang on macOS, Visual Studio 2019/2022 (MSVC) or MinGW-w64 GCC on Windows.
- Python 3.9+ for the scripts. `matplotlib` is only needed for `plot_benchmarks.py`.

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
generated graphs where CH results must match plain Dijkstra exactly. There are
also 6 Python unit tests: `python3 -m unittest discover -s python -p "test_*.py"`.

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
`results/figures/plotted_values.txt`. Machine: Apple M4, Release `-O2`,
single-threaded (`results/benchmarks/machine_specs.txt`).

Preprocessing, binary heap vs Fibonacci heap **inside the witness search**
(median of 5 alternating runs):

| Dataset | Nodes / edges | Binary heap | Fibonacci heap | Shortcuts |
|---|---|---|---|---|
| jodhpur_small | 12 616 / 25 865 | 0.101 s | 0.160 s | 26 477 |
| jodhpur_large | 80 214 / 175 471 | 1.149 s | 1.817 s | 184 190 |

Both heaps built identical hierarchies. In the witness searches `decrease_key`
was rare (0.16 and 0.25 per `pop_min`), which is why the Fibonacci heap does not
pay off here.

Queries (500 random pairs per dataset, repeated 5 times). The speedup is the
median of the 5 per-repeat speedups (Dijkstra with binary heap divided by CH),
with the min to max range in brackets:

| Dataset | Dijkstra (binary) | Dijkstra (Fibonacci) | A* | CH | CH speedup |
|---|---|---|---|---|---|
| jodhpur_small | 341.9 µs | 545.0 µs | 148.6 µs | 4.6 µs | 74× (70–77×) |
| jodhpur_large | 2 311.6 µs | 4 040.6 µs | 730.1 µs | 15.5 µs | 152× (142–164×) |

Every algorithm's distance matched Dijkstra on every query (0 mismatches).

## Limitations

- All timings come from one machine.
- Heap operations are counted only in the witness search, and single operations are not timed.
- Weights are distances, not travel times.
- The CH query has no stall-on-demand.
- The map pages need internet access (Leaflet and OpenStreetMap tiles).

## Future Scope

- Stall-on-demand in the query to settle fewer nodes.
- Travel-time weights from road speed limits (the A* heuristic would then use the maximum speed).
- Larger regions (needs a different data source than the Overpass API and a more compact graph layout).

## Team

Aishwarya Jain, Saumya Singh, Rehyansh S Naidu

## References

- Geisberger, R., Sanders, P., Schultes, D., & Delling, D. (2008).
  *Contraction Hierarchies: Faster and Simpler Hierarchical Routing in Road
  Networks.* WEA 2008.
- [OpenStreetMap Overpass API](https://wiki.openstreetmap.org/wiki/Overpass_API)
- Road data © OpenStreetMap contributors, available under the
  [ODbL](https://www.openstreetmap.org/copyright).