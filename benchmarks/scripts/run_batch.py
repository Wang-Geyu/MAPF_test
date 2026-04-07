#!/usr/bin/env python3
"""
Run CBS / PIBT / LaCAM on all instances listed in instances/manifest.json.

Uses subprocess wall-clock timeout as a safety net; for strict "1s search only",
align solver internals per docs/benchmark_protocol.md.

All paths relative to benchmarks/ root unless executables are given as absolute.
"""

from __future__ import annotations

import argparse
import csv
import datetime
import json
import os
import subprocess
import sys
import time
from pathlib import Path
from typing import Any, Dict, List, Tuple


def load_jobs(
    root: Path, manifest_path: Path
) -> List[Dict[str, Any]]:
    data = json.loads(manifest_path.read_text(encoding="utf-8"))
    jobs: List[Dict[str, Any]] = []
    for m in data.get("maps", []):
        stem = m["stem"]
        map_rel = m["map_rel"]
        for inst in m.get("instances", []):
            if inst.get("skipped"):
                continue
            jobs.append(
                {
                    "map_stem": stem,
                    "map_rel": map_rel,
                    "N": inst["N"],
                    "instance_id": inst["instance_id"],
                    "scen_rel": inst["scen_rel"],
                }
            )
    return jobs


def run_one(
    cmd: List[str],
    cwd: Path,
    timeout_sec: float,
) -> Tuple[int, float, str, str]:
    t0 = time.perf_counter()
    try:
        p = subprocess.run(
            cmd,
            cwd=str(cwd),
            capture_output=True,
            text=True,
            timeout=timeout_sec,
            encoding="utf-8",
            errors="replace",
        )
        elapsed = time.perf_counter() - t0
        return p.returncode, elapsed, p.stdout or "", p.stderr or ""
    except subprocess.TimeoutExpired as e:
        elapsed = time.perf_counter() - t0
        return -9, elapsed, e.stdout or "", (e.stderr or "") + "TIMEOUT\n"


def count_scen_agents(scen_path: Path) -> int:
    count = 0
    for raw_line in scen_path.read_text(encoding="utf-8", errors="replace").splitlines():
        line = raw_line.rstrip("\r")
        if not line or line.startswith("version"):
            continue
        tok = line.split("\t")
        if len(tok) >= 9:
            count += 1
    return count


def write_text(path: Path, text: str) -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(text, encoding="utf-8", newline="\n")


def parse_result_metadata(result_path: Path) -> Dict[str, str]:
    if not result_path.is_file():
        return {}
    meta: Dict[str, str] = {}
    for raw_line in result_path.read_text(encoding="utf-8", errors="replace").splitlines():
        line = raw_line.rstrip("\r")
        if line == "solution=":
            break
        if not line or "=" not in line:
            continue
        key, value = line.split("=", 1)
        meta[key.strip()] = value.strip()
    return meta


def relpath_str(path: Path, root: Path) -> str:
    return Path(os.path.relpath(path, root)).as_posix()


def make_job_paths(run_dir: Path, algo: str, map_stem: str, n: int, instance_id: int) -> Dict[str, Path]:
    rel = Path(algo) / map_stem / f"N{n:03d}" / f"inst_{instance_id:03d}.txt"
    return {
        "result": run_dir / "results" / rel,
        "stdout": run_dir / "stdout" / rel,
        "stderr": run_dir / "stderr" / rel,
    }


def get_effective_timeout_sec(
    algo: str,
    timeout_sec: float,
    cbs_time_ms: int,
    pibt_time_ms: int,
    lacam_time_sec: int,
) -> float:
    # Keep the process timeout as a safety net only; give solvers enough time
    # to hit their own internal deadline and flush a result file.
    if algo == "cbs":
        return max(timeout_sec, cbs_time_ms / 1000.0 + 5.0)
    if algo == "pibt":
        return max(timeout_sec, pibt_time_ms / 1000.0 + 5.0)
    if algo == "lacam":
        return max(timeout_sec, float(lacam_time_sec) + 5.0)
    return timeout_sec


def make_row(
    root: Path,
    job: Dict[str, Any],
    algo: str,
    scen_agent_count: int,
    process_exit_code: int,
    wall_sec: float,
    result_path: Path,
    stdout_path: Path,
    stderr_path: Path,
    meta: Dict[str, str],
    note: str = "",
) -> Dict[str, Any]:
    status = meta.get("status", "timeout" if process_exit_code == -9 else "error")
    plan_type = meta.get("plan_type", "none")
    return {
        "map_stem": job["map_stem"],
        "N": job["N"],
        "instance_id": job["instance_id"],
        "algorithm": algo,
        "status": status,
        "plan_type": plan_type,
        "process_exit_code": process_exit_code,
        "wall_sec": round(wall_sec, 4),
        "solver_comp_time_ms": meta.get("solver_comp_time_ms", ""),
        "feasible": meta.get("feasible", ""),
        "complete": meta.get("complete", ""),
        "agents": meta.get("agents", str(scen_agent_count)),
        "agents_at_goal": meta.get("agents_at_goal", ""),
        "remaining_sum_dist": meta.get("remaining_sum_dist", ""),
        "soc": meta.get("soc", ""),
        "makespan": meta.get("makespan", ""),
        "scen_rel": job["scen_rel"],
        "scen_agent_count": scen_agent_count,
        "result_rel": relpath_str(result_path, root),
        "stdout_rel": relpath_str(stdout_path, root),
        "stderr_rel": relpath_str(stderr_path, root),
        "note": meta.get("note", note),
    }


def main() -> int:
    ap = argparse.ArgumentParser(description="Batch-run MAPF solvers on benchmark instances")
    ap.add_argument(
        "--root",
        type=Path,
        default=None,
        help="benchmarks/ root (default: parent of scripts/)",
    )
    ap.add_argument(
        "--manifest",
        type=Path,
        default=None,
        help="manifest.json path (default: <root>/instances/manifest.json)",
    )
    ap.add_argument(
        "--cbs-exe",
        type=Path,
        default=None,
        help="CBS executable (MovingAI -m -s mode)",
    )
    ap.add_argument(
        "--mapf-exe",
        type=Path,
        default=None,
        help="pibt2 mapf executable",
    )
    ap.add_argument(
        "--lacam-exe",
        type=Path,
        default=None,
        help="lacam main executable",
    )
    ap.add_argument(
        "--timeout-sec",
        type=float,
        default=2.0,
        help="base subprocess wall-clock timeout; script applies extra solver-specific slack as a safety net",
    )
    ap.add_argument(
        "--cbs-time-ms",
        type=int,
        default=1000,
        help="CBS -t internal search time budget (ms) for best-effort fallback",
    )
    ap.add_argument(
        "--pibt-time-ms",
        type=int,
        default=1000,
        help="PIBT -T max computation time (ms), includes preprocessing in mapf",
    )
    ap.add_argument(
        "--lacam-time-sec",
        type=int,
        default=1,
        help="LaCAM -t time limit (seconds) passed to Deadline(ms)",
    )
    ap.add_argument(
        "--algorithms",
        type=str,
        default="cbs,pibt,lacam",
        help="comma-separated subset: cbs,pibt,lacam",
    )
    ap.add_argument(
        "--out-csv",
        type=Path,
        default=None,
        help="write results CSV (default: runs/batch_<timestamp>.csv under root)",
    )
    ap.add_argument(
        "--max-jobs",
        type=int,
        default=0,
        help="if >0, only first N jobs (for smoke test)",
    )
    ap.add_argument(
        "--dry-run",
        action="store_true",
        help="print commands only",
    )
    args = ap.parse_args()

    script_dir = Path(__file__).resolve().parent
    root = (args.root if args.root is not None else script_dir.parent).resolve()
    man_path = (args.manifest if args.manifest else root / "instances" / "manifest.json").resolve()
    if not man_path.is_file():
        print(f"error: manifest not found: {man_path}", file=sys.stderr)
        return 1

    jobs = load_jobs(root, man_path)
    algos = [a.strip().lower() for a in args.algorithms.split(",") if a.strip()]

    repo_root = root.parent
    default_cbs = repo_root / "ConflictBasedSearch-master" / "ConflictBasedSearch" / "build" / "Release" / "cbs.exe"
    default_mapf = repo_root / "pibt2" / "build" / "Release" / "mapf.exe"
    lacam_candidates = [
        repo_root / "lacam" / "build" / "Release" / "main.exe",
        repo_root / "lacam" / "build-debug" / "Debug" / "main.exe",
    ]
    default_lacam = next((p for p in lacam_candidates if p.is_file()), lacam_candidates[0])

    cbs_exe = (args.cbs_exe or default_cbs).resolve()
    mapf_exe = (args.mapf_exe or default_mapf).resolve()
    lacam_exe = (args.lacam_exe or default_lacam).resolve()

    runs_dir = root / "runs"
    runs_dir.mkdir(parents=True, exist_ok=True)
    ts = datetime.datetime.now().strftime("%Y%m%d_%H%M%S")
    if args.out_csv:
        out_csv = args.out_csv.resolve()
        run_dir = out_csv.parent
    else:
        run_dir = runs_dir / ts
        out_csv = run_dir / "summary.csv"
    run_dir.mkdir(parents=True, exist_ok=True)

    if args.max_jobs > 0:
        jobs = jobs[: args.max_jobs]

    rows: List[Dict[str, Any]] = []
    for j in jobs:
        map_abs = (root / j["map_rel"]).resolve()
        scen_abs = (root / j["scen_rel"]).resolve()
        n = j["N"]
        scen_agent_count = count_scen_agents(scen_abs)
        if scen_agent_count != n:
            for algo in algos:
                paths = make_job_paths(run_dir, algo, j["map_stem"], n, j["instance_id"])
                write_text(paths["stdout"], "")
                write_text(paths["stderr"], "")
                rows.append(
                    make_row(
                        root=root,
                        job=j,
                        algo=algo,
                        scen_agent_count=scen_agent_count,
                        process_exit_code=4,
                        wall_sec=0.0,
                        result_path=paths["result"],
                        stdout_path=paths["stdout"],
                        stderr_path=paths["stderr"],
                        meta={"status": "error", "plan_type": "none"},
                        note=f"manifest_n_mismatch:{n}!={scen_agent_count}",
                    )
                )
            continue
        for algo in algos:
            paths = make_job_paths(run_dir, algo, j["map_stem"], n, j["instance_id"])
            for path in paths.values():
                path.parent.mkdir(parents=True, exist_ok=True)
            if algo == "cbs":
                exe = cbs_exe
                cmd = [
                    str(exe),
                    "-m",
                    str(map_abs),
                    "-s",
                    str(scen_abs),
                    "-t",
                    str(args.cbs_time_ms),
                    "-o",
                    str(paths["result"]),
                ]
            elif algo == "pibt":
                exe = mapf_exe
                cmd = [
                    str(exe),
                    "-m",
                    str(map_abs),
                    "-S",
                    str(scen_abs),
                    "-s",
                    "PIBT",
                    "-T",
                    str(args.pibt_time_ms),
                    "-o",
                    str(paths["result"]),
                ]
            elif algo == "lacam":
                exe = lacam_exe
                cmd = [
                    str(exe),
                    "-m",
                    str(map_abs),
                    "-i",
                    str(scen_abs),
                    "-t",
                    str(args.lacam_time_sec),
                    "-s",
                    "0",
                    "-v",
                    "0",
                    "-o",
                    str(paths["result"]),
                ]
            else:
                print(f"error: unknown algorithm {algo}", file=sys.stderr)
                return 1

            if not exe.is_file():
                print(f"warn: missing executable {exe} for {algo}", file=sys.stderr)
                if not args.dry_run:
                    write_text(paths["stdout"], "")
                    write_text(paths["stderr"], "")
                    rows.append(
                        make_row(
                            root=root,
                            job=j,
                            algo=algo,
                            scen_agent_count=scen_agent_count,
                            process_exit_code=4,
                            wall_sec=0.0,
                            result_path=paths["result"],
                            stdout_path=paths["stdout"],
                            stderr_path=paths["stderr"],
                            meta={"status": "error", "plan_type": "none"},
                            note="missing_exe",
                        )
                    )
                continue

            if args.dry_run:
                print(" ".join(cmd))
                continue

            effective_timeout_sec = get_effective_timeout_sec(
                algo=algo,
                timeout_sec=args.timeout_sec,
                cbs_time_ms=args.cbs_time_ms,
                pibt_time_ms=args.pibt_time_ms,
                lacam_time_sec=args.lacam_time_sec,
            )
            code, elapsed, stdout_text, stderr_text = run_one(
                cmd, cwd=root, timeout_sec=effective_timeout_sec
            )
            write_text(paths["stdout"], stdout_text)
            write_text(paths["stderr"], stderr_text)
            meta = parse_result_metadata(paths["result"])
            note = ""
            if code == -9 and meta:
                note = "process_timeout_after_result"
            elif not meta and code != -9:
                note = "missing_result_file"
            rows.append(
                make_row(
                    root=root,
                    job=j,
                    algo=algo,
                    scen_agent_count=scen_agent_count,
                    process_exit_code=code,
                    wall_sec=elapsed,
                    result_path=paths["result"],
                    stdout_path=paths["stdout"],
                    stderr_path=paths["stderr"],
                    meta=meta,
                    note=note,
                )
            )

    if args.dry_run:
        return 0

    if not rows:
        print("no rows written (no jobs or all dry-run)", file=sys.stderr)
        return 0

    fieldnames = [
        "map_stem",
        "N",
        "instance_id",
        "algorithm",
        "status",
        "plan_type",
        "process_exit_code",
        "wall_sec",
        "solver_comp_time_ms",
        "feasible",
        "complete",
        "agents",
        "agents_at_goal",
        "remaining_sum_dist",
        "soc",
        "makespan",
        "scen_rel",
        "scen_agent_count",
        "result_rel",
        "stdout_rel",
        "stderr_rel",
        "note",
    ]
    with out_csv.open("w", newline="", encoding="utf-8") as f:
        w = csv.DictWriter(f, fieldnames=fieldnames)
        w.writeheader()
        w.writerows(rows)
    print(f"wrote {relpath_str(out_csv, root)} ({len(rows)} rows)")
    return 0


if __name__ == "__main__":
    sys.exit(main())
