"""test_build_graph.py - unit tests for build_graph.py
run from the repo root: python3 -m unittest discover -s python -p "test_*.py" -v
"""

import math
import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))  # so import build_graph works

import build_graph  # noqa: E402


class WayDirectionTests(unittest.TestCase):
    def test_rules(self):
        self.assertEqual(build_graph.way_directions({"oneway": "yes"}), (True, False))
        self.assertEqual(build_graph.way_directions({"oneway": "1"}), (True, False))
        self.assertEqual(build_graph.way_directions({"oneway": "-1"}), (False, True))
        self.assertEqual(build_graph.way_directions({"oneway": "no", "highway": "motorway"}), (True, True))
        self.assertEqual(build_graph.way_directions({"junction": "roundabout"}), (True, False))
        self.assertEqual(build_graph.way_directions({"highway": "motorway"}), (True, False))
        self.assertEqual(build_graph.way_directions({"highway": "residential"}), (True, True))
        self.assertEqual(build_graph.way_directions({}), (True, True))


class HaversineTests(unittest.TestCase):
    def test_values(self):
        self.assertEqual(build_graph.haversine_metres(26.48, 73.1, 26.48, 73.1), 0.0)
        one_degree = build_graph.EARTH_RADIUS_M * math.pi / 180
        self.assertAlmostEqual(build_graph.haversine_metres(10, 20, 11, 20), one_degree, places=6)
        self.assertAlmostEqual(build_graph.haversine_metres(26.48, 73.100, 26.48, 73.105), 497.6, delta=0.1)


class BuildEdgesTests(unittest.TestCase):
    def test_small_input(self):
        elements = [
            {"type": "node", "id": 1, "lat": 26.480, "lon": 73.100},
            {"type": "node", "id": 2, "lat": 26.480, "lon": 73.105},
            {"type": "node", "id": 3, "lat": 26.475, "lon": 73.105},
            {"type": "node", "id": 4, "lat": 26.475, "lon": 73.105},  # same place as node 3
            {"type": "way", "id": 10, "nodes": [1, 2, 2, 3], "tags": {"highway": "residential"}},
            {"type": "way", "id": 11, "nodes": [3, 4], "tags": {"highway": "primary", "oneway": "yes"}},
            {"type": "way", "id": 12, "nodes": [1, 2], "tags": {"highway": "residential"}},  # duplicate
            {"type": "way", "id": 13, "nodes": [4, 99], "tags": {"highway": "residential"}},  # 99 unknown
        ]
        coordinates, edges, stats = build_graph.build_edges(elements)
        self.assertEqual(edges[(1, 2)], 498)  # ceil(497.6)
        self.assertEqual(edges[(2, 1)], 498)
        self.assertIn((2, 3), edges)
        self.assertIn((3, 4), edges)
        self.assertNotIn((4, 3), edges)  # one-way
        self.assertEqual(edges[(3, 4)], 0)  # zero-length segment
        self.assertEqual(stats["self_loops_skipped"], 1)
        self.assertEqual(stats["duplicate_edges_merged"], 2)  # (1,2) and (2,1) again
        self.assertEqual(stats["segments_missing_coordinates"], 1)
        self.assertEqual(stats["oneway_ways"], 1)
        for (a, b), weight in edges.items():
            (lat1, lon1), (lat2, lon2) = coordinates[a], coordinates[b]
            self.assertGreaterEqual(weight, build_graph.haversine_metres(lat1, lon1, lat2, lon2))


class KosarajuTests(unittest.TestCase):
    def test_known_components(self):
        # 0 -> 1 -> 2 -> 0 (cycle), 2 -> 3, 3 <-> 4 (cycle), 4 -> 5, 5 has no edges out.
        adjacency = [[1], [2], [0, 3], [4], [3, 5], []]
        components = build_graph.kosaraju_scc(6, adjacency)
        as_sets = sorted(sorted(c) for c in components)
        self.assertEqual(as_sets, [[0, 1, 2], [3, 4], [5]])

    def test_empty_and_deep(self):
        self.assertEqual(build_graph.kosaraju_scc(0, []), [])
        n = 100000  # one long cycle, DFS depth n (no recursion)
        adjacency = [[(i + 1) % n] for i in range(n)]
        components = build_graph.kosaraju_scc(n, adjacency)
        self.assertEqual(len(components), 1)
        self.assertEqual(len(components[0]), n)

    def test_largest_scc_graph(self):
        coordinates = {i: (0.0, 0.0) for i in range(10, 16)}
        edges = {(10, 11): 1, (11, 12): 1, (12, 10): 1, (12, 13): 5, (13, 14): 1, (14, 13): 1, (14, 15): 1}
        nodes, kept, _ = build_graph.largest_scc_graph(coordinates, edges)
        self.assertEqual(nodes, [10, 11, 12])
        self.assertEqual(kept, {(10, 11): 1, (11, 12): 1, (12, 10): 1})


if __name__ == "__main__":
    unittest.main()