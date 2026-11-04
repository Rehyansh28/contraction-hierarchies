"""build_graph.py - turns the raw Overpass json into nodes.csv, edges.csv and stats.json

usage: python3 python/build_graph.py --input data/raw/jodhpur_small.json --out-prefix data/processed/jodhpur_small
(py or python on Windows)

weight = ceil(haversine metres), so the A* heuristic stays admissible.
only the largest strongly connected component is kept (kosaraju, iterative).
"""

import argparse
import json
import math
import sys
from pathlib import Path

EARTH_RADIUS_M = 6371000.0  # must match kEarthRadiusMetres in cpp/include/ch/astar.hpp
FORWARD_ONLY_HIGHWAYS = {"motorway", "motorway_link"}


def haversine_metres(lat1, lon1, lat2, lon2):
    phi1 = math.radians(lat1)
    phi2 = math.radians(lat2)
    d_phi = math.radians(lat2 - lat1)
    d_lambda = math.radians(lon2 - lon1)
    a = math.sin(d_phi / 2) ** 2 + math.cos(phi1) * math.cos(phi2) * math.sin(d_lambda / 2) ** 2
    return 2 * EARTH_RADIUS_M * math.asin(min(1.0, math.sqrt(a)))


def way_directions(tags):
    """Returns (forward_allowed, backward_allowed) for a way's tags."""
    oneway = str(tags.get("oneway", "")).strip().lower()
    if oneway in ("yes", "true", "1"):
        return True, False
    if oneway in ("-1", "reverse"):
        return False, True
    if oneway == "no":
        return True, True
    if tags.get("junction") in ("roundabout", "circular"):
        return True, False
    if tags.get("highway") in FORWARD_ONLY_HIGHWAYS:
        return True, False
    return True, True


def build_edges(elements):
    """Returns (coordinates dict, edge dict {(a, b): weight}, statistics dict)."""
    coordinates = {}
    ways = []
    for element in elements:
        if element.get("type") == "node":
            coordinates[element["id"]] = (element["lat"], element["lon"])
        elif element.get("type") == "way":
            ways.append(element)

    edges = {}
    stats = {"ways": len(ways), "oneway_ways": 0, "segments_missing_coordinates": 0,
             "self_loops_skipped": 0, "duplicate_edges_merged": 0}

    def add_edge(a, b, weight):
        if (a, b) in edges:
            stats["duplicate_edges_merged"] += 1
            if weight < edges[(a, b)]:
                edges[(a, b)] = weight
        else:
            edges[(a, b)] = weight

    for way in ways:
        forward, backward = way_directions(way.get("tags", {}))
        if forward != backward:
            stats["oneway_ways"] += 1
        node_ids = way.get("nodes", [])
        for a, b in zip(node_ids, node_ids[1:]):
            if a == b:
                stats["self_loops_skipped"] += 1
                continue
            if a not in coordinates or b not in coordinates:
                stats["segments_missing_coordinates"] += 1
                continue
            (lat1, lon1), (lat2, lon2) = coordinates[a], coordinates[b]
            weight = math.ceil(haversine_metres(lat1, lon1, lat2, lon2))
            if forward:
                add_edge(a, b, weight)
            if backward:
                add_edge(b, a, weight)
    return coordinates, edges, stats


def kosaraju_scc(num_nodes, adjacency):
    """Strongly connected components. adjacency[u] = list of v with an edge u -> v."""
    reverse_adjacency = [[] for _ in range(num_nodes)]
    for u in range(num_nodes):
        for v in adjacency[u]:
            reverse_adjacency[v].append(u)

    # pass 1: dfs, a node is added when it finishes
    visited = [False] * num_nodes
    finish_order = []
    for start in range(num_nodes):
        if visited[start]:
            continue
        visited[start] = True
        stack = [(start, 0)]  # (node, next neighbour index)
        while stack:
            node, next_index = stack[-1]
            if next_index < len(adjacency[node]):
                stack[-1] = (node, next_index + 1)
                neighbour = adjacency[node][next_index]
                if not visited[neighbour]:
                    visited[neighbour] = True
                    stack.append((neighbour, 0))
            else:
                stack.pop()
                finish_order.append(node)

    # pass 2: dfs on the reversed graph from the last finished node
    component_of = [-1] * num_nodes
    components = []
    for start in reversed(finish_order):
        if component_of[start] != -1:
            continue
        component_id = len(components)
        component_of[start] = component_id
        members = [start]
        stack = [start]
        while stack:
            node = stack.pop()
            for previous in reverse_adjacency[node]:
                if component_of[previous] == -1:
                    component_of[previous] = component_id
                    members.append(previous)
                    stack.append(previous)
        components.append(members)
    return components


def largest_scc_graph(coordinates, edges):
    """Keeps only the nodes/edges of the largest strongly connected component."""
    node_ids = sorted({a for a, _ in edges} | {b for _, b in edges})
    index_of = {osm_id: i for i, osm_id in enumerate(node_ids)}
    adjacency = [[] for _ in node_ids]
    for a, b in edges:
        adjacency[index_of[a]].append(index_of[b])

    components = kosaraju_scc(len(node_ids), adjacency)
    if not components:
        return [], {}, components
    largest = components[0]
    for component in components:
        if len(component) > len(largest):
            largest = component
    keep = {node_ids[i] for i in largest}
    kept_nodes = sorted(keep)
    kept_edges = {(a, b): w for (a, b), w in edges.items() if a in keep and b in keep}
    return kept_nodes, kept_edges, components


def main():
    parser = argparse.ArgumentParser(description="Build the CSV road graph (largest SCC) from Overpass JSON.")
    parser.add_argument("--input", required=True)
    parser.add_argument("--out-prefix", required=True)
    args = parser.parse_args()

    input_path = Path(args.input)
    with input_path.open(encoding="utf-8") as f:
        data = json.load(f)
    coordinates, edges, stats = build_edges(data.get("elements", []))
    if not edges:
        print("Error: no drivable road segments found in the input", file=sys.stderr)
        return 1

    kept_nodes, kept_edges, components = largest_scc_graph(coordinates, edges)
    sizes = sorted((len(c) for c in components), reverse=True)

    out_prefix = Path(args.out_prefix)
    out_prefix.parent.mkdir(parents=True, exist_ok=True)
    nodes_path = out_prefix.with_name(out_prefix.name + "_nodes.csv")
    edges_path = out_prefix.with_name(out_prefix.name + "_edges.csv")
    stats_path = out_prefix.with_name(out_prefix.name + "_stats.json")
    with nodes_path.open("w", encoding="utf-8", newline="\n") as f:
        f.write("id,lat,lon\n")
        for osm_id in kept_nodes:
            lat, lon = coordinates[osm_id]
            f.write(f"{osm_id},{lat:.7f},{lon:.7f}\n")
    with edges_path.open("w", encoding="utf-8", newline="\n") as f:
        f.write("from,to,weight\n")
        for (a, b) in sorted(kept_edges):
            f.write(f"{a},{b},{kept_edges[(a, b)]}\n")

    stats.update({
        "input": input_path.as_posix(),  # forward slashes everywhere
        "nodes_with_edges_before_scc": sum(sizes),
        "directed_edges_before_scc": len(edges),
        "scc_count": len(components),
        "largest_scc_nodes": len(kept_nodes),
        "largest_scc_edges": len(kept_edges),
        "five_largest_scc_sizes": sizes[:5],
        "total_weight_m": sum(kept_edges.values()),
    })
    with stats_path.open("w", encoding="utf-8", newline="\n") as f:
        json.dump(stats, f, indent=2)

    print(f"Ways: {stats['ways']} ({stats['oneway_ways']} one-way)")
    print(f"Before SCC filter: {stats['nodes_with_edges_before_scc']} nodes, {len(edges)} directed edges, "
          f"{len(components)} SCCs (largest five: {sizes[:5]})")
    print(f"Largest SCC kept: {len(kept_nodes)} nodes, {len(kept_edges)} edges")
    print(f"Wrote {nodes_path} and {edges_path}")
    return 0


if __name__ == "__main__":
    sys.exit(main())