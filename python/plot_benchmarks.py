"""plot_benchmarks.py - plots the results from cpp/apps/benchmark.cpp
usage: python3 python/plot_benchmarks.py --bench-dir results/benchmarks --out-dir results/figures
all numbers are read from the benchmark csv files
"""

import argparse
import csv
import statistics
import sys
import textwrap
from pathlib import Path

import matplotlib

matplotlib.use("Agg")  # write files, no window
import matplotlib.pyplot as plt  # noqa: E402

ALGORITHMS = ["dijkstra_binary", "dijkstra_fibonacci", "astar_binary", "ch_bidirectional"]
LABELS = {
    "dijkstra_binary": "Dijkstra (binary heap)",
    "dijkstra_fibonacci": "Dijkstra (Fibonacci heap)",
    "astar_binary": "A* (binary heap)",
    "ch_bidirectional": "CH bidirectional query",
}
WITNESS_HEAPS = ["binary", "fibonacci"]
HEAP_COLOURS = {"binary": "#4c72b0", "fibonacci": "#8172b3"}
COLOURS = {
    "dijkstra_binary": "#4c72b0",
    "dijkstra_fibonacci": "#8172b3",
    "astar_binary": "#55a868",
    "ch_bidirectional": "#c44e52",
}


def read_csv(path):
    with Path(path).open(newline="", encoding="utf-8") as f:
        return list(csv.DictReader(f))


def load_datasets(bench_dir):
    datasets = []
    bench_dir = Path(bench_dir)
    for summary_path in sorted(bench_dir.glob("*_summary.csv")):
        summary = read_csv(summary_path)
        label = summary[0]["label"]
        queries_path = bench_dir / f"{label}_queries.csv"
        queries = read_csv(queries_path)
        repeats = sorted({int(r["repeat"]) for r in queries})
        # repeat_medians[algorithm][i] = median query time in repeat i
        repeat_medians = {}
        for algorithm in ALGORITHMS:
            repeat_medians[algorithm] = [
                statistics.median(float(r["time_us"]) for r in queries
                                  if r["algorithm"] == algorithm and int(r["repeat"]) == rep)
                for rep in repeats]
        per_algorithm = {}
        for algorithm in ALGORITHMS:
            row = next(r for r in summary if r["algorithm"] == algorithm)
            medians = repeat_medians[algorithm]
            speedups = [base / own for base, own in zip(repeat_medians["dijkstra_binary"], medians)]
            per_algorithm[algorithm] = {
                "median_us": statistics.median(medians),
                "min_us": min(medians),
                "max_us": max(medians),
                "speedup": statistics.median(speedups),
                "speedup_min": min(speedups),
                "speedup_max": max(speedups),
                "mean_us": float(row["mean_query_us"]),
                "mean_settled": float(row["mean_nodes_settled"]),
                "mismatches": int(row["mismatches"]),
                "queries": int(row["queries"]),
                "repeats": len(repeats),
            }
        ch_row = next(r for r in summary if r["algorithm"] == "ch_bidirectional")
        preprocessing_rows = read_csv(bench_dir / f"{label}_preprocessing.csv")
        preprocessing = {}
        for heap in WITNESS_HEAPS:
            rows = [r for r in preprocessing_rows if r["witness_heap"] == heap]
            times = sorted(float(r["preprocess_ms"]) for r in rows)
            preprocessing[heap] = {
                "runs": len(rows),
                "median_ms": statistics.median(times),
                "min_ms": times[0],
                "max_ms": times[-1],
                "shortcuts": sorted({int(r["shortcuts"]) for r in rows}),
                "ch_query_mismatches": max(int(r["ch_query_mismatches"]) for r in rows),
                "same_hierarchy_as_binary": all(r["same_hierarchy_as_binary"] == "1" for r in rows),
            }
        datasets.append({
            "label": label,
            "nodes": int(summary[0]["nodes"]),
            "edges": int(summary[0]["edges"]),
            "preprocess_ms": float(ch_row["preprocess_ms"]),
            "shortcuts": int(ch_row["shortcuts"]),
            "algorithms": per_algorithm,
            "preprocessing": preprocessing,
        })
    datasets.sort(key=lambda d: d["nodes"])
    return datasets


def footnote_text(bench_dir):
    path = Path(bench_dir) / "machine_specs.txt"
    if not path.exists():
        return ""
    with path.open(encoding="utf-8") as f:
        lines = [line.strip() for line in f if line.strip() and not line.startswith("#")]
    return " | ".join(lines[:4])


def finish(figure, path, footnote):
    if footnote:
        wrapped = textwrap.fill(footnote, width=int(figure.get_figwidth() * 17))  # about 17 chars per inch
        figure.text(0.01, 0.005, wrapped, fontsize=6.5, color="#555555", ha="left", va="bottom")
    figure.tight_layout(rect=(0, 0.07, 1, 1))
    figure.savefig(path, dpi=150)
    plt.close(figure)
    print(f"Wrote {path}")


def dataset_names(datasets):
    return [f"{d['label']}\n({d['nodes']:,} nodes)" for d in datasets]


def plot_preprocessing(datasets, out_dir, footnote):
    figure, axis = plt.subplots(figsize=(7.5, 4.6))
    width = 0.35
    highest = 0.0
    for i, heap in enumerate(WITNESS_HEAPS):
        xs = [k + (i - 0.5) * width for k in range(len(datasets))]
        medians = [d["preprocessing"][heap]["median_ms"] / 1000.0 for d in datasets]
        lows = [m - d["preprocessing"][heap]["min_ms"] / 1000.0 for m, d in zip(medians, datasets)]
        highs = [d["preprocessing"][heap]["max_ms"] / 1000.0 - m for m, d in zip(medians, datasets)]
        runs = datasets[0]["preprocessing"][heap]["runs"]
        bars = axis.bar(xs, medians, width=width, color=HEAP_COLOURS[heap], yerr=[lows, highs], capsize=4,
                        label=f"witness search with {heap} heap (median of {runs} runs)")
        for bar, d in zip(bars, datasets):
            shortcuts = d["preprocessing"][heap]["shortcuts"]
            shortcut_text = f"{shortcuts[0]:,}" if len(shortcuts) == 1 else "varies"
            axis.annotate(f"{bar.get_height():.3f} s\n{shortcut_text} shortcuts",
                          (bar.get_x() + bar.get_width() / 2, d["preprocessing"][heap]["max_ms"] / 1000.0),
                          ha="center", va="bottom", fontsize=7)
        highest = max(highest, max(d["preprocessing"][heap]["max_ms"] / 1000.0 for d in datasets))
    axis.set_xticks(range(len(datasets)))
    axis.set_xticklabels(dataset_names(datasets))
    axis.set_ylabel("CH preprocessing time (s)")
    axis.set_title("CH preprocessing time: binary vs Fibonacci heap in the witness search\n"
                   "(node ordering queue = binary heap in both; error bars = fastest/slowest run)")
    axis.set_ylim(0, highest * 1.3)
    axis.legend(fontsize=8, loc="upper left")
    finish(figure, Path(out_dir) / "preprocessing_time.png", footnote)


def plot_grouped(datasets, out_dir, footnote, value_key, ylabel, title, filename, log_scale, error_bars):
    figure, axis = plt.subplots(figsize=(8, 4.6))
    width = 0.8 / len(ALGORITHMS)
    for i, algorithm in enumerate(ALGORITHMS):
        xs = [k + (i - (len(ALGORITHMS) - 1) / 2) * width for k in range(len(datasets))]
        values = [d["algorithms"][algorithm][value_key] for d in datasets]
        errors = None
        if error_bars:
            errors = [[v - d["algorithms"][algorithm]["min_us"] for v, d in zip(values, datasets)],
                      [d["algorithms"][algorithm]["max_us"] - v for v, d in zip(values, datasets)]]
        axis.bar(xs, values, width=width, color=COLOURS[algorithm], label=LABELS[algorithm],
                 yerr=errors, capsize=3 if error_bars else 0)
    axis.set_xticks(range(len(datasets)))
    axis.set_xticklabels(dataset_names(datasets))
    if log_scale:
        axis.set_yscale("log")
    axis.set_ylabel(ylabel)
    axis.set_title(title)
    axis.legend(fontsize=8)
    finish(figure, Path(out_dir) / filename, footnote)


def plot_speedup(datasets, out_dir, footnote):
    figure, axis = plt.subplots(figsize=(8, 4.6))
    others = [a for a in ALGORITHMS if a != "dijkstra_binary"]
    width = 0.8 / len(others)
    for i, algorithm in enumerate(others):
        xs = [k + (i - (len(others) - 1) / 2) * width for k in range(len(datasets))]
        speedups = [d["algorithms"][algorithm]["speedup"] for d in datasets]
        errors = [[v - d["algorithms"][algorithm]["speedup_min"] for v, d in zip(speedups, datasets)],
                  [d["algorithms"][algorithm]["speedup_max"] - v for v, d in zip(speedups, datasets)]]
        bars = axis.bar(xs, speedups, width=width, color=COLOURS[algorithm], label=LABELS[algorithm],
                        yerr=errors, capsize=3)
        for bar, value in zip(bars, speedups):
            axis.annotate(f"{value:.1f}x", (bar.get_x() + bar.get_width() / 2, bar.get_height()),
                          ha="center", va="bottom", fontsize=7)
    axis.axhline(1.0, color="#333333", linewidth=0.8, linestyle="--")
    axis.set_yscale("log")
    axis.set_xticks(range(len(datasets)))
    axis.set_xticklabels(dataset_names(datasets))
    repeats = datasets[0]["algorithms"]["dijkstra_binary"]["repeats"]
    axis.set_ylabel("speedup over Dijkstra (binary heap)")
    axis.set_title(f"Query speedup relative to Dijkstra (binary heap)\n"
                   f"median of {repeats} repeats of the same queries; error bars = min–max over repeats")
    axis.legend(fontsize=8)
    finish(figure, Path(out_dir) / "speedup.png", footnote)


def table_lines(datasets):
    """The table of plotted values, as a list of text lines."""
    lines = []
    lines.append("\nValues plotted (all read from the benchmark CSV files):")
    for d in datasets:
        lines.append(f"\n{d['label']}: {d['nodes']} nodes, {d['edges']} edges")
        lines.append(f"  {'witness heap':<14}{'runs':>6}{'median s':>10}{'min s':>9}{'max s':>9}{'shortcuts':>11}"
              f"{'CH mismatches':>15}{'same hierarchy':>16}")
        for heap in WITNESS_HEAPS:
            p = d["preprocessing"][heap]
            shortcuts = ",".join(str(x) for x in p["shortcuts"])
            lines.append(f"  {heap:<14}{p['runs']:>6}{p['median_ms'] / 1000:>10.3f}{p['min_ms'] / 1000:>9.3f}"
                  f"{p['max_ms'] / 1000:>9.3f}{shortcuts:>11}{p['ch_query_mismatches']:>15}"
                  f"{('yes' if p['same_hierarchy_as_binary'] else 'no'):>16}")
        ratio = d["preprocessing"]["fibonacci"]["median_ms"] / d["preprocessing"]["binary"]["median_ms"]
        lines.append(f"  Fibonacci / binary preprocessing time (medians): {ratio:.2f}")
        repeats = d["algorithms"]["dijkstra_binary"]["repeats"]
        lines.append(f"  queries: {d['algorithms']['dijkstra_binary']['queries']} pairs x {repeats} repeats; "
              f"'median us' = median of the {repeats} per-repeat medians, spread = min-max of them")
        lines.append(f"  {'algorithm':<22}{'median us':>11}{'min-max us':>20}{'mean us':>10}{'mean settled':>14}"
              f"{'speedup':>9}{'speedup min-max':>18}{'mismatch':>10}")
        for algorithm in ALGORITHMS:
            a = d["algorithms"][algorithm]
            spread = f"{a['min_us']:.1f}-{a['max_us']:.1f}"
            speedup_spread = f"{a['speedup_min']:.1f}-{a['speedup_max']:.1f}"
            lines.append(f"  {algorithm:<22}{a['median_us']:>11.1f}{spread:>20}{a['mean_us']:>10.1f}{a['mean_settled']:>14.1f}"
                  f"{a['speedup']:>8.1f}x{speedup_spread:>18}{a['mismatches']:>10}")
    return lines


def main():
    parser = argparse.ArgumentParser(description="Plot benchmark.cpp results.")
    parser.add_argument("--bench-dir", default="results/benchmarks")
    parser.add_argument("--out-dir", default="results/figures")
    args = parser.parse_args()

    datasets = load_datasets(args.bench_dir)
    if not datasets:
        print(f"Error: no *_summary.csv files in {args.bench_dir}", file=sys.stderr)
        return 1
    for d in datasets:
        for heap, p in d["preprocessing"].items():
            if p["ch_query_mismatches"] != 0:
                print(f"WARNING: {d['label']} / {heap}-witness hierarchy: {p['ch_query_mismatches']} CH "
                      f"mismatches against Dijkstra - its preprocessing time is not meaningful!", file=sys.stderr)
        for algorithm, a in d["algorithms"].items():
            if a["mismatches"] != 0:
                print(f"WARNING: {d['label']} / {algorithm}: {a['mismatches']} distance mismatches "
                      f"against Dijkstra - its timings are not meaningful!", file=sys.stderr)

    Path(args.out_dir).mkdir(parents=True, exist_ok=True)
    footnote = footnote_text(args.bench_dir)
    plot_preprocessing(datasets, args.out_dir, footnote)
    plot_grouped(datasets, args.out_dir, footnote, "median_us", "query time (µs, log scale)",
                 "Median query time\n(median of the per-repeat medians; error bars: min–max over repeats)",
                 "query_time.png",
                 log_scale=True, error_bars=True)
    plot_speedup(datasets, args.out_dir, footnote)
    plot_grouped(datasets, args.out_dir, footnote, "mean_settled", "nodes settled per query (log scale)",
                 "Mean nodes settled per query", "nodes_settled.png", log_scale=True, error_bars=False)
    table = table_lines(datasets)
    print("\n".join(table))
    table_path = Path(args.out_dir) / "plotted_values.txt"
    with table_path.open("w", encoding="utf-8", newline="\n") as f:
        f.write("\n".join(table) + "\n")
    print(f"Wrote {table_path}")
    return 0


if __name__ == "__main__":
    sys.exit(main())