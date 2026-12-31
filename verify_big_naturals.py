#!/usr/bin/env python3
"""Check exact large natural arithmetic and off-by-one mutations with both kernels."""

import argparse
import json
import os
from pathlib import Path
import platform
import subprocess


def main():
    if platform.system() != "Linux":
        raise SystemExit("Run the checker probes on Linux.")
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("checker", type=Path)
    parser.add_argument("lean_bin", type=Path)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    checker = args.checker.resolve(strict=True)
    lean = args.lean_bin.resolve(strict=True)
    output = args.output.resolve()
    output.mkdir(parents=True, exist_ok=True)
    env = os.environ.copy()
    env["PATH"] = os.pathsep.join((str(lean), env["PATH"]))
    env["LEAN_PATH"] = str(output)
    env["LEAN_NUM_THREADS"] = "1"
    left = 10**47 - 1
    right = 10**29 + 3
    probes = {
        "addProbe": (f"Nat.add {left} {right}", left + right),
        "mulProbe": (f"Nat.mul {left} {right}", left * right),
        "subProbe": (f"Nat.sub {10**50} {right}", 10**50 - right),
        "zeroProbe": (f"Nat.sub {right} {left}", 0),
        "powProbe": (f"Nat.pow {right} 13", right**13),
        "shiftProbe": (f"Nat.shiftLeft {left} 137", left << 137),
    }
    source = output / "NaturalProbes.lean"
    source.write_text(
        "\n".join(f"theorem {name} : {expr} = {value} := rfl" for name, (expr, value) in probes.items()) + "\n",
        encoding="utf-8",
    )

    def run(command):
        return subprocess.run(command, cwd=output, env=env, capture_output=True, timeout=40, check=False)

    compiled = run([lean / "lean", "-j", "1", "-o", source.with_suffix(".olean"), source])
    if compiled.returncode:
        raise SystemExit(compiled.stdout.decode() + compiled.stderr.decode())

    results = {}
    for name, (_, value) in probes.items():
        exported = run([lean / "leanexport", "NaturalProbes", "--", name])
        if exported.returncode:
            raise SystemExit(exported.stderr.decode())
        good = output / f"{name}.ndjson"
        good.write_bytes(exported.stdout)
        records = [json.loads(line) for line in exported.stdout.splitlines()]
        assert "thm" in records[-1]
        theorem = records.pop()
        expressions = {record["ie"]: record for record in records if "ie" in record}
        original = expressions[theorem["thm"]["type"]]["app"]
        new_literal = max(expressions) + 1
        new_type = new_literal + 1
        records.append({"ie": new_literal, "natVal": str(value + 1)})
        records.append({"ie": new_type, "app": {"fn": original["fn"], "arg": new_literal}})
        theorem["thm"]["type"] = new_type
        records.append(theorem)
        bad = output / f"{name}-bad.ndjson"
        bad.write_text("".join(json.dumps(record, separators=(",", ":")) + "\n" for record in records), encoding="utf-8")

        results[name] = {}
        for label, fixture in (("original", good), ("mutated", bad)):
            oracle = run([lean / "leanchecker", "--from-export", fixture])
            actual = run([checker, "--native-big-nat", "--stats", fixture])
            results[name][label] = {
                "lean": oracle.returncode,
                "scopecheck": actual.returncode,
                "detail": actual.stderr.decode().strip(),
            }

    print(json.dumps(results, indent=2))
    return int(any(
        test["original"]["lean"] != 0 or test["original"]["scopecheck"] != 0
        or test["mutated"]["lean"] != 1 or test["mutated"]["scopecheck"] != 1
        for test in results.values()
    ))


if __name__ == "__main__":
    raise SystemExit(main())
