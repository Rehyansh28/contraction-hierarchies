"""osm_fetch.py - downloads the drivable roads of a bounding box from the Overpass API into data/raw/
usage: python3 python/osm_fetch.py --name jodhpur_small --bbox 26.27,73.00,26.31,73.04   (south,west,north,east)
--force downloads again (py or python on Windows)
"""

import argparse
import json
import sys
import time
import urllib.error
import urllib.parse
import urllib.request
from pathlib import Path

OVERPASS_URL = "https://overpass-api.de/api/interpreter"
USER_AGENT = "contraction-hierarchies-dsa-course-project/1.0 (student project; urllib)"

# drivable road types (service roads, tracks, footways left out)
DRIVABLE_HIGHWAYS = [
    "motorway", "trunk", "primary", "secondary", "tertiary",
    "unclassified", "residential", "living_street",
    "motorway_link", "trunk_link", "primary_link", "secondary_link", "tertiary_link",
]

MAX_BBOX_DEGREES = 0.5


def parse_bbox(text):
    """'s,w,n,e' -> (s, w, n, e) as floats, validated."""
    parts = text.split(",")
    if len(parts) != 4:
        raise ValueError("bbox must be 'south,west,north,east'")
    south, west, north, east = (float(p) for p in parts)
    if not (-90 <= south < north <= 90) or not (-180 <= west < east <= 180):
        raise ValueError("bbox must satisfy south < north and west < east, within lat/lon ranges")
    if north - south > MAX_BBOX_DEGREES or east - west > MAX_BBOX_DEGREES:
        raise ValueError(f"bbox larger than {MAX_BBOX_DEGREES} degrees per side; choose a smaller area")
    return south, west, north, east


def build_query(south, west, north, east):
    highway_regex = "^(" + "|".join(DRIVABLE_HIGHWAYS) + ")$"
    bbox = f"{south},{west},{north},{east}"
    return (
        "[out:json][timeout:180];\n"
        f'way["highway"~"{highway_regex}"]["access"!~"^(no|private)$"]["area"!="yes"]({bbox});\n'
        "out body;\n"  # ways + tags
        ">;\n"  # their nodes
        "out skel qt;\n"  # coordinates only
    )


def download(query):
    body = urllib.parse.urlencode({"data": query}).encode("utf-8")
    request = urllib.request.Request(OVERPASS_URL, data=body, headers={"User-Agent": USER_AGENT})
    with urllib.request.urlopen(request, timeout=300) as response:
        return json.loads(response.read().decode("utf-8"))


def main():
    parser = argparse.ArgumentParser(description="Fetch a drivable OSM road network via Overpass (cached).")
    parser.add_argument("--name", required=True, help="dataset name, e.g. jodhpur_small")
    parser.add_argument("--bbox", required=True, help="south,west,north,east")
    parser.add_argument("--out-dir", default="data/raw")
    parser.add_argument("--force", action="store_true", help="download again even if cached")
    args = parser.parse_args()

    try:
        south, west, north, east = parse_bbox(args.bbox)
    except ValueError as error:
        print(f"Error: {error}", file=sys.stderr)
        return 1

    out_dir = Path(args.out_dir)
    out_dir.mkdir(parents=True, exist_ok=True)
    raw_path = out_dir / f"{args.name}.json"
    meta_path = out_dir / f"{args.name}.meta.json"

    if raw_path.exists() and not args.force:
        print(f"Using cached {raw_path} (pass --force to download again)")
        return 0

    query = build_query(south, west, north, east)
    print(f"Querying Overpass for bbox {args.bbox} ...")
    started = time.time()
    try:
        data = download(query)
    except (urllib.error.URLError, TimeoutError, json.JSONDecodeError) as error:
        print(f"Error: download failed: {error}", file=sys.stderr)
        return 1
    if "remark" in data and not data.get("elements"):
        print(f"Error: Overpass reported: {data['remark']}", file=sys.stderr)
        return 1

    elements = data.get("elements", [])
    ways = sum(1 for e in elements if e.get("type") == "way")
    nodes = sum(1 for e in elements if e.get("type") == "node")

    temp_path = out_dir / f"{args.name}.json.part"  # write first, rename after
    with temp_path.open("w", encoding="utf-8", newline="\n") as f:
        json.dump(data, f)
    temp_path.replace(raw_path)  # works on Windows too
    with meta_path.open("w", encoding="utf-8", newline="\n") as f:
        json.dump({
            "name": args.name,
            "bbox_south_west_north_east": [south, west, north, east],
            "overpass_url": OVERPASS_URL,
            "query": query,
            "downloaded_at_unix": int(time.time()),
            "osm_base_timestamp": data.get("osm3s", {}).get("timestamp_osm_base"),
            "ways": ways,
            "nodes": nodes,
        }, f, indent=2)

    print(f"Saved {raw_path}: {ways} ways, {nodes} nodes ({time.time() - started:.1f} s)")
    return 0


if __name__ == "__main__":
    sys.exit(main())