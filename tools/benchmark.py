#!/usr/bin/env python3
"""Bounded synthetic chain benchmark; includes process startup, parsing and JSON output."""
import argparse
import json
from pathlib import Path
import platform
import statistics
import subprocess
import tempfile
import time

ROOT = Path(__file__).resolve().parents[1]

def benchmark(binary, n, repeats):
    with tempfile.TemporaryDirectory(prefix="ontotrace-bench-") as tmp:
        folder = Path(tmp)
        s, e, c = (folder / x for x in ("schema.tsv", "entities.tsv", "claims.tsv"))
        s.write_text("type\tNode\nrelation\tnext\tNode\tNode\tfunctional\n", encoding="ascii")
        with e.open("w", encoding="ascii") as out:
            for i in range(n):
                out.write(f"n{i}\tNode\tNode {i}\tAlias-{i}\n")
        with c.open("w", encoding="ascii") as out:
            for i in range(n - 1):
                out.write(f"synthetic\tv1\trow:{i+1}\tAlias-{i}\tnext\tn{i+1}\t90\n")
        timings = {}
        for mode, extra in (("json", []), ("path", ["n0", f"n{n-1}", "80"])):
            measurements = []
            payload = None
            for _ in range(repeats):
                start = time.perf_counter()
                payload = subprocess.check_output([str(binary), mode, str(s), str(e), str(c), *extra], timeout=30)
                measurements.append((time.perf_counter() - start) * 1000)
            result = json.loads(payload)
            if mode == "json":
                assert len(result["entities"]) == n
                assert len(result["edges"]) == n - 1
                assert all(not edge["conflict"] for edge in result["edges"])
            else:
                assert result["found"] and len(result["steps"]) == n - 1
                assert result["steps"][0]["subject"] == "n0"
                assert result["steps"][-1]["object"] == f"n{n-1}"
            timings[mode] = {
                "median_ms": round(statistics.median(measurements), 3),
                "min_ms": round(min(measurements), 3),
                "max_ms": round(max(measurements), 3),
                "bytes_output": len(payload)
            }
        return {"entities": n, "edges": n-1, **timings}

def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--binary", type=Path, default=ROOT / "build" / "ontotrace")
    parser.add_argument("--sizes", nargs="+", type=int, default=[100, 1000, 5000, 10000])
    parser.add_argument("--repeats", type=int, default=5)
    args = parser.parse_args()
    if not 1 <= args.repeats <= 30 or len(args.sizes) > 10 or any(not 2 <= n <= 30000 for n in args.sizes):
        parser.error("use 2..30000 entities, up to ten sizes and 1..30 repetitions")
    print(json.dumps({"platform": platform.system() + "/" + platform.machine(),
        "repeats":args.repeats,
        "benchmark_note":"Synthetic chain. Measures whole subprocess and output transfer, not isolated BFS.",
        "results":[benchmark(args.binary.resolve(), n, args.repeats) for n in args.sizes]}, indent=2))

if __name__ == "__main__":
    main()
