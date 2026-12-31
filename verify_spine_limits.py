"""Exercise cancellation on repeated proof arguments, eta and exposed beta."""

import argparse
import collections
import copy
import json
import os
from pathlib import Path
import platform
import re
import shutil
import subprocess


def change_second_proof(rows):
    # The first argument must be checked before a distinct proof is supplied
    # to the second slot with the same expected type.
    changed = copy.deepcopy(rows)
    terms = {row["ie"]: row for row in changed if "ie" in row}
    value = rows[-1]["def"]["value"]
    for _ in range(2):
        value = terms[value]["lam"]["body"]
    app = terms[value]["app"]
    if terms[app["fn"]]["app"]["arg"] != app["arg"] or terms[app["arg"]]["bvar"] != 1:
        raise ValueError("expected two references to the outer proof")
    app["arg"] = next(i for i, term in terms.items() if i < value and term.get("bvar") == 0)
    return changed


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("checker", type=Path)
    parser.add_argument("lean_bin", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("--checker-arg", action="append", default=[])
    args = parser.parse_args()
    if platform.system() != "Linux":
        parser.error("run on Linux")
    if "--soft-spine-limit" in args.checker_arg:
        parser.error("the test toggles --soft-spine-limit itself")
    out = args.output.resolve()
    out.mkdir(parents=True, exist_ok=True)
    lean = args.lean_bin.resolve()
    env = dict(os.environ, LEAN_PATH=str(out), LEAN_NUM_THREADS="1",
               PATH=str(lean) + os.pathsep + os.environ["PATH"])

    def run(*cmd):
        return subprocess.run(cmd, cwd=out, env=env, capture_output=True, text=True, timeout=60)

    module = "SpineLimitProbes"
    shutil.copyfile(Path(__file__).with_name(module + ".lean"), out / (module + ".lean"))
    run(lean / "lean", "-j", "1", "-o", module + ".olean", module + ".lean").check_returncode()
    counts = collections.Counter()
    results = []
    for name in ("repeated", "viaEta", "viaBeta"):
        exported = run(lean / "leanexport", module, "--", "ScopecheckLimit." + name)
        exported.check_returncode()
        rows = [json.loads(line) for line in exported.stdout.splitlines()]
        for expected, records in enumerate((rows, change_second_proof(rows))):
            path = out / (name + ("-changed" if expected else "-valid") + ".ndjson")
            path.write_text("".join(json.dumps(row, separators=(",", ":")) + "\n" for row in records))
            if run(lean / "leanchecker", "--from-export", path).returncode != expected:
                raise RuntimeError(f"unexpected Lean result: {path}")
            for limit in (4096, 1, 8, 64):
                for cache in (True, False):
                    for soft in (False, True):
                        options = [*args.checker_arg, "--stats", "--search-stats", f"--spine-work={limit}"]
                        if soft:
                            options.append("--soft-spine-limit")
                        if not cache:
                            options.extend(("--uncached", "--no-conversion-cache", "--no-open-cache"))
                        result = run(args.checker.resolve(), *options, path)
                        match = re.search(r"search soft=(\d+) throws=(\d+)", result.stderr)
                        if not match or result.returncode not in (expected, 2):
                            raise RuntimeError(f"{path.name} {options}: {result.stderr[:500]}")
                        expired, throws = map(int, match.groups())
                        whnf = re.search(r"stopped_whnf=(\d+)", result.stderr)
                        stopped = int(whnf[1]) if whnf else 0
                        if stopped and (not soft or "--stop-expired-whnf" not in args.checker_arg):
                            raise RuntimeError("unexpected interruption of WHNF")
                        if limit < 4096 and not (expired if soft else throws):
                            raise RuntimeError(f"cutoff not exercised: {path.name}, {options}")
                        counts[result.returncode] += 1
                        results.append(dict(case=path.stem, lean=expected, work=limit, cache=cache,
                                            soft=soft, expired=expired, throws=throws,
                                            stopped_whnf=stopped, code=result.returncode))
    if "--stop-expired-whnf" in args.checker_arg:
        for cache in (True, False):
            if not any(r["stopped_whnf"] for r in results if r["cache"] == cache and r["code"] == 0):
                raise RuntimeError(f"WHNF cancellation not exercised with cache={cache}")
    (out / "results.json").write_text(json.dumps(results, indent=2))
    print(dict(counts))


if __name__ == "__main__":
    main()
