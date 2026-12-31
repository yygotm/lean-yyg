#!/usr/bin/env python3
"""Compare checker implementations on a small generated export."""

import argparse
import json
from pathlib import Path
import platform
import resource
import statistics
import subprocess
import tempfile


def generate(path, shared):
    with path.open("w", encoding="utf-8") as stream:
        def row(record):
            stream.write(json.dumps(record, separators=(",", ":"), sort_keys=True) + "\n")

        def axiom(name, type_id):
            row({"axiom": {"name": name, "type": type_id, "levelParams": [], "isUnsafe": False}})

        row({"meta": {"exporter": {"name": "scopecheck bench", "version": "1"}, "format": {"version": "3.2.0"},
                      "lean": {"version": "4.38.0-rc1", "githash": ""}}})
        for index, name in enumerate(("A", "a", "f", "x"), 1):
            row({"in": index, "str": {"pre": 0, "str": name}})
        row({"il": 1, "succ": 0})
        row({"ie": 0, "sort": 1})
        axiom(1, 0)
        row({"ie": 1, "const": {"name": 1, "us": []}})
        axiom(2, 1)
        row({"ie": 2, "forallE": {"name": 4, "type": 1, "body": 1, "binderInfo": "default"}})
        row({"ie": 3, "forallE": {"name": 4, "type": 1, "body": 2, "binderInfo": "default"}})
        axiom(3, 3 if shared else 2)
        row({"ie": 4, "const": {"name": 2, "us": []}})
        row({"ie": 5, "const": {"name": 3, "us": []}})
        expr_id = 6
        if shared:
            row({"ie": expr_id, "bvar": 0})
            expr_id += 1
        for declaration in range(120 if shared else 3000):
            well_typed = 6 if shared else 4
            for _ in range(12 if shared else 24):
                row({"ie": expr_id, "app": {"fn": 5, "arg": well_typed}})
                if shared:
                    expr_id += 1
                    row({"ie": expr_id, "app": {"fn": expr_id - 1, "arg": well_typed}})
                well_typed = expr_id
                expr_id += 1
            row({"ie": expr_id, "lam": {"name": 4, "type": 1, "body": well_typed, "binderInfo": "default"}})
            name = 5 + declaration
            row({"in": name, "num": {"pre": 0, "i": name}})
            row({"def": {"name": name, "type": 2, "value": expr_id, "levelParams": [],
                         "all": [name], "safety": "safe", "hints": "abbrev"}})
            expr_id += 1


def child_cpu():
    usage = resource.getrusage(resource.RUSAGE_CHILDREN)
    return usage.ru_utime + usage.ru_stime


def main():
    if platform.system() != "Linux":
        raise SystemExit("Run the benchmark on Linux.")
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("binary", type=Path)
    parser.add_argument("--shared", action="store_true", help="Use doubly referenced expression DAGs")
    parser.add_argument("--input", type=Path, help="Benchmark an existing fixed export")
    args = parser.parse_args()
    binary = str(args.binary.resolve(strict=True))
    variants = (
        ("optimized", []),
        ("generic_json", ["--generic-json"]),
        ("full_walk", ["--full-walk"]),
        ("line_reader", ["--line-reader"]),
        ("uncached", ["--uncached"]),
        ("no_open_cache", ["--no-open-cache"]),
        ("ablated", ["--line-reader", "--generic-json", "--full-walk", "--uncached", "--no-open-cache",
                     "--no-universe-cache", "--no-conversion-cache"]),
    )
    if args.input:
        variants = (
            ("optimized", []),
            ("sequential_iota", ["--sequential-iota"]),
            ("sequential_beta", ["--sequential-beta"]),
            ("batch_open_cache", ["--batch-open-cache"]),
            ("no_spine_first", ["--no-spine-first"]),
            ("no_intern_temporary", ["--no-intern-temporary"]),
        )
    times = {name: [] for name, _ in variants}
    stats = {}
    with tempfile.TemporaryDirectory() as temp:
        input_path = args.input or (Path(temp) / "fragment.ndjson")
        if not args.input:
            generate(input_path, args.shared)
        for trial in range(5):
            order = variants[trial % len(variants):] + variants[:trial % len(variants)]
            for name, flags in order:
                start = child_cpu()
                run = subprocess.run([binary, "--stats", *flags, input_path], capture_output=True,
                                     text=True, timeout=10, check=not args.input)
                elapsed = child_cpu() - start
                times[name].append(elapsed)
                stats[name] = {"exit": run.returncode, "detail": run.stderr.strip()} if args.input else (
                    dict(item.split("=") for item in run.stderr.split())
                )
        print(json.dumps({
            "bytes": input_path.stat().st_size,
            "cpu_seconds_median": {name: statistics.median(values) for name, values in times.items()},
            "stats_last_run": stats,
        }, indent=2))


if __name__ == "__main__":
    main()
