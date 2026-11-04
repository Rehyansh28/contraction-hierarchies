"""visualize_route.py - draws a route from query_ch on a map (one html file)
usage: python3 python/visualize_route.py --route results/routes/x.csv --out results/routes/x.html [--title "..."] [--serve]
the html needs internet (Leaflet + OpenStreetMap tiles)
OpenStreetMap blocks the tiles (403) when the html is opened as a file, so use --serve
(starts a local server and opens the map from http://localhost) or run "py -m http.server" in the folder
"""

import argparse
import csv
import html
import json
import sys
import webbrowser
from functools import partial
from http.server import SimpleHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path

EXPECTED_HEADER = ["order", "osm_id", "lat", "lon", "cumulative_m"]

PAGE_TEMPLATE = """<!DOCTYPE html>
<html lang="en">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>{title}</title>
<link rel="stylesheet" href="https://unpkg.com/leaflet@1.9.4/dist/leaflet.css">
<script src="https://unpkg.com/leaflet@1.9.4/dist/leaflet.js"></script>
<style>
  html, body {{ margin: 0; height: 100%; font-family: sans-serif; }}
  #map {{ position: absolute; top: 48px; bottom: 0; left: 0; right: 0; }}
  header {{ height: 48px; line-height: 48px; padding: 0 12px; background: #1f2937; color: #fff; }}
  #filewarn {{ display: none; position: absolute; top: 58px; left: 56px; right: 12px; z-index: 1000;
    padding: 8px 12px; background: #fff3cd; border: 1px solid #e0c36a; border-radius: 4px; font-size: 14px; }}
</style>
</head>
<body>
<header>{title} &mdash; {distance_km:.3f} km, {num_nodes} route nodes (computed with the CH query)</header>
<div id="filewarn">Opened as a local file, so OpenStreetMap blocks the map tiles (403).
  Run visualize_route.py with --serve, or run <b>py -m http.server</b> in this folder and open the page from localhost.</div>
<div id="map"></div>
<script>
  if (location.protocol === 'file:') {{ document.getElementById('filewarn').style.display = 'block'; }}
  const route = {route_json};
  const map = L.map('map');
  L.tileLayer('https://tile.openstreetmap.org/{{z}}/{{x}}/{{y}}.png', {{
    maxZoom: 19,
    attribution: '&copy; <a href="https://www.openstreetmap.org/copyright">OpenStreetMap</a> contributors'
  }}).addTo(map);
  const line = L.polyline(route, {{ color: '#d62728', weight: 5, opacity: 0.85 }}).addTo(map);
  L.marker(route[0]).addTo(map).bindPopup('Start (OSM node {start_id})');
  L.marker(route[route.length - 1]).addTo(map)
    .bindPopup('End (OSM node {end_id})<br>Distance: {distance_m} m').openPopup();
  function showWholeRoute() {{
    map.invalidateSize();  // the container may have had size 0 while the page was still loading
    if (route.length > 1) {{ map.fitBounds(line.getBounds(), {{ padding: [30, 30], maxZoom: 17 }}); }}
    else {{ map.setView(route[0], 17); }}
  }}
  showWholeRoute();
  window.addEventListener('load', showWholeRoute);
  window.addEventListener('resize', showWholeRoute);
</script>
</body>
</html>
"""


def read_route(path):
    with Path(path).open(newline="", encoding="utf-8") as f:  # newline="": csv handles \n and \r\n
        reader = csv.reader(f)
        header = next(reader, None)
        if header != EXPECTED_HEADER:
            raise ValueError(f"{path}: expected header {EXPECTED_HEADER}, found {header}")
        rows = [row for row in reader if row]
    if not rows:
        raise ValueError(f"{path}: route is empty")
    points = [[float(row[2]), float(row[3])] for row in rows]
    return rows, points


def serve(out_path, port):
    # serve the folder of the html file, so the browser sends a Referer and the tiles load
    handler = partial(SimpleHTTPRequestHandler, directory=str(out_path.parent))
    try:
        server = ThreadingHTTPServer(("127.0.0.1", port), handler)
    except OSError as error:
        print(f"Error: cannot use port {port} ({error}), try --port 8001", file=sys.stderr)
        return 1
    url = f"http://localhost:{port}/{out_path.name}"
    print(f"Open {url}  (Ctrl+C to stop)")
    webbrowser.open(url)
    try:
        server.serve_forever()
    except KeyboardInterrupt:
        print("Stopped")
    finally:
        server.server_close()
    return 0


def main():
    parser = argparse.ArgumentParser(description="Render a query_ch route as a Leaflet HTML map.")
    parser.add_argument("--route", required=True)
    parser.add_argument("--out", required=True)
    parser.add_argument("--title", default="Contraction Hierarchies route")
    parser.add_argument("--serve", action="store_true", help="serve the map on localhost and open it in the browser")
    parser.add_argument("--port", type=int, default=8000)
    args = parser.parse_args()

    try:
        rows, points = read_route(args.route)
    except (OSError, ValueError) as error:
        print(f"Error: {error}", file=sys.stderr)
        return 1

    distance_m = int(rows[-1][4])
    page = PAGE_TEMPLATE.format(
        title=html.escape(args.title),
        distance_km=distance_m / 1000.0,
        distance_m=distance_m,
        num_nodes=len(points),
        route_json=json.dumps(points),
        start_id=html.escape(rows[0][1]),
        end_id=html.escape(rows[-1][1]),
    )
    out_path = Path(args.out)
    with out_path.open("w", encoding="utf-8", newline="\n") as f:
        f.write(page)
    print(f"Wrote {out_path} ({len(points)} points, {distance_m} m)")
    if args.serve:
        return serve(out_path, args.port)
    print("Opening the file directly gives a 403 on the map, use --serve to view it")
    return 0


if __name__ == "__main__":
    sys.exit(main())