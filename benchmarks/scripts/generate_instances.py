#!/usr/bin/env python3
"""
Generate MAPF benchmark instances per docs/benchmark_protocol.md.
All paths are relative to the benchmarks/ root (parent of scripts/).
"""

from __future__ import annotations

import argparse
import hashlib
import json
import sys
from pathlib import Path
from random import Random
from typing import List, Tuple

# (directory_stem, map_filename, N values)
MAP_SCHEDULE: List[Tuple[str, str, List[int]]] = [
    ("empty-32-32", "empty-32-32.map", list(range(40, 86, 5))),
    ("random-32-32-20", "random-32-32-20.map", list(range(25, 71, 5))),
    ("room-32-32-8", "room-32-32-8.map", list(range(20, 66, 5))),
    ("maze-32-32-2", "maze-32-32-2.map", list(range(15, 61, 5))),
]

PROTOCOL_TAG = "MAPF_BENCH_v1"
NUM_INSTANCES = 100
MAX_REGEN = 1000


def parse_map(map_path: Path) -> Tuple[int, int, List[Tuple[int, int]]]:
    """Return (width, height, free_cells as (x,y) MovingAI col,row)."""
    text = map_path.read_text(encoding="utf-8", errors="strict").splitlines()
    height = width = 0
    in_map = False
    grid_rows: List[str] = []
    for line in text:
        line = line.strip("\r")
        if line.startswith("height"):
            height = int(line.split()[1])
        elif line.startswith("width"):
            width = int(line.split()[1])
        elif line == "map":
            in_map = True
            continue
        if in_map and line and not line.startswith("type"):
            grid_rows.append(line)
    if len(grid_rows) != height or height == 0 or width == 0:
        raise ValueError(f"invalid map grid: {map_path}")
    free: List[Tuple[int, int]] = []
    for y, row in enumerate(grid_rows):
        if len(row) < width:
            raise ValueError(f"row {y} too short in {map_path}")
        for x in range(width):
            ch = row[x]
            if ch not in ("@", "T"):
                free.append((x, y))
    # stable order: row-major (y then x) — already true from iteration
    free.sort(key=lambda p: (p[1], p[0]))
    return width, height, free


def make_seed_64(base_seed: int, map_stem: str, n: int, instance_id: int) -> int:
    payload = f"{PROTOCOL_TAG}|{base_seed}|{map_stem}|{n}|{instance_id}".encode(
        "utf-8"
    )
    digest = hashlib.sha256(payload).digest()[:8]
    return int.from_bytes(digest, "little", signed=False)


def shuffle_indices(rng: Random, n: int) -> List[int]:
    idx = list(range(n))
    for i in range(n - 1, 0, -1):
        j = rng.randint(0, i)
        idx[i], idx[j] = idx[j], idx[i]
    return idx


def generate_one_instance(
    rng: Random,
    free: List[Tuple[int, int]],
    n_agents: int,
    map_filename: str,
    width: int,
    height: int,
) -> List[str]:
    if len(free) < 2 * n_agents:
        raise RuntimeError(f"need {2 * n_agents} free cells, have {len(free)}")
    for _ in range(MAX_REGEN):
        order = shuffle_indices(rng, len(free))
        picks = [free[order[i]] for i in range(2 * n_agents)]
        ok = True
        lines: List[str] = []
        for i in range(n_agents):
            sx, sy = picks[2 * i]
            gx, gy = picks[2 * i + 1]
            if (sx, sy) == (gx, gy):
                ok = False
                break
            # bucket, map, w, h, sx, sy, gx, gy, opt
            lines.append(
                f"0\t{map_filename}\t{width}\t{height}\t{sx}\t{sy}\t{gx}\t{gy}\t0.0"
            )
        if ok:
            return lines
    raise RuntimeError("failed to sample non-coincident start/goal after retries")


def main() -> int:
    ap = argparse.ArgumentParser(description="Generate MAPF benchmark instances")
    ap.add_argument(
        "--root",
        type=Path,
        default=None,
        help="benchmarks/ root (default: parent of scripts/)",
    )
    ap.add_argument("--base-seed", type=int, default=20260403)
    ap.add_argument(
        "--force", action="store_true", help="overwrite existing instance files"
    )
    args = ap.parse_args()

    script_dir = Path(__file__).resolve().parent
    root = args.root if args.root is not None else script_dir.parent
    maps_dir = root / "maps"
    inst_root = root / "instances"
    inst_root.mkdir(parents=True, exist_ok=True)

    manifest: dict = {
        "protocol": PROTOCOL_TAG,
        "base_seed": args.base_seed,
        "prng": "Python random.Random, seed from SHA256 per docs/benchmark_protocol.md",
        "free_cell_order": "sort by (row y, col x) then store as (x,y) MovingAI",
        "maps": [],
    }

    for map_stem, map_filename, n_list in MAP_SCHEDULE:
        map_path = maps_dir / map_filename
        if not map_path.is_file():
            print(f"error: missing map {map_path}", file=sys.stderr)
            return 1
        width, height, free = parse_map(map_path)
        map_entry = {
            "stem": map_stem,
            "map_rel": f"maps/{map_filename}",
            "width": width,
            "height": height,
            "free_cells": len(free),
            "N_list": n_list,
            "instances": [],
        }
        for n in n_list:
            ndir = inst_root / map_stem / f"N{n:03d}"
            ndir.mkdir(parents=True, exist_ok=True)
            for inst_id in range(NUM_INSTANCES):
                out_path = ndir / f"inst_{inst_id:03d}.scen"
                seed_64 = make_seed_64(args.base_seed, map_stem, n, inst_id)
                if out_path.exists() and not args.force:
                    map_entry["instances"].append(
                        {
                            "N": n,
                            "instance_id": inst_id,
                            "scen_rel": str(
                                out_path.relative_to(root).as_posix()
                            ),
                            "seed_64": seed_64,
                            "existing": True,
                        }
                    )
                    continue
                rng = Random()
                rng.seed(seed_64)
                body_lines = generate_one_instance(
                    rng, free, n, map_filename, width, height
                )
                content = "version 1\n" + "\n".join(body_lines) + "\n"
                out_path.write_text(content, encoding="utf-8", newline="\n")
                map_entry["instances"].append(
                    {
                        "N": n,
                        "instance_id": inst_id,
                        "scen_rel": str(
                            out_path.relative_to(root).as_posix()
                        ),
                        "seed_64": seed_64,
                    }
                )
        manifest["maps"].append(map_entry)

    man_path = inst_root / "manifest.json"
    man_path.write_text(
        json.dumps(manifest, indent=2, ensure_ascii=False) + "\n",
        encoding="utf-8",
    )
    print(f"wrote {man_path.relative_to(root)}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
