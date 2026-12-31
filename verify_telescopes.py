"""Check telescope substitution against Lean with one-edge mutations."""

import argparse
import copy
import hashlib
import json
import os
from pathlib import Path
import platform
import shutil
import subprocess


CASES = {"throughLet": 3, "throughAlias": 3, "throughApplication": 2,
         "throughChunk": 26, "throughChunkEq": 26}


def mutate(records, name):
    rows = copy.deepcopy(records)
    terms = {row["ie"]: row for row in rows if "ie" in row}
    body = rows[-1]["def"]["value"]
    for _ in range(CASES[name]):
        parent = body
        lam = terms[body]["lam"]
        body = lam["body"]
    if name == "throughLet":
        for _ in range(3):
            parent = body
            binding = terms[body]["letE"]
            body = binding["body"]
        # The innermost let refers to the preceding let, two slots from bad.
        node, field, before, after = binding, "value", 0, 2
    elif name == "throughAlias":
        expected = terms[rows[-1]["def"]["type"]]["forallE"]["body"]
        if "app" not in terms[expected]:
            raise ValueError("expected a type alias after the outer Pi")
        node, field, before, after = lam, "body", 1, 0
    elif name.startswith("throughChunk"):
        node, field, before, after = lam, "body", 24, 0
    else:
        # Change the proof argument of produce, leaving its Nat argument alone.
        parent = terms[body]["app"]["fn"]
        node = terms[parent]["app"]
        field, before, after = "arg", 1, 0
    if terms[node[field]]["bvar"] != before:
        raise ValueError(f"unexpected binder in {name}")
    node[field] = next(i for i, term in terms.items()
                       if i < parent and term.get("bvar") == after)
    return rows


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("checker", type=Path)
    parser.add_argument("lean_bin", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("--checker-arg", action="append", default=[])
    args = parser.parse_args()
    if platform.system() != "Linux":
        parser.error("run on Linux")
    if not args.checker_arg:
        args.checker_arg = ["--bidirectional-binders", "--checked-conversion-inference",
                            "--batch-infer-application", "--batch-open-after=64"]
    if {"--batch-binders", "--batch-checked-application"}.intersection(args.checker_arg):
        parser.error("the test adds the two experimental switches independently")
    output = args.output.resolve()
    output.mkdir(parents=True, exist_ok=True)
    lean = args.lean_bin.resolve()
    env = dict(os.environ, LEAN_NUM_THREADS="1", LEAN_PATH=str(output),
               PATH=str(lean) + os.pathsep + os.environ["PATH"])

    def run(*cmd, check=False):
        result = subprocess.run(cmd, cwd=output, env=env, stdout=subprocess.PIPE, timeout=120)
        if check and result.returncode:
            raise RuntimeError(f"{cmd[0]} failed: {result.stdout.decode(errors='replace')}")
        return result

    module = "TelescopeProbes"
    shutil.copyfile(Path(__file__).with_name(module + ".lean"), output / (module + ".lean"))
    run(lean / "lean", "-j", "1", "-o", module + ".olean", module + ".lean", check=True)
    modes = {"base": [], "bind": ["--batch-binders"], "app": ["--batch-checked-application"]}
    modes["both"] = modes["bind"] + modes["app"]
    results = {}
    passed = True
    for name in CASES:
        data = run(lean / "leanexport", module, "--", "ScopecheckTelescope." + name, check=True)
        valid = [json.loads(line) for line in data.stdout.splitlines()]
        for expected, rows in enumerate((valid, mutate(valid, name))):
            path = output / (name + ("-changed" if expected else "-valid") + ".ndjson")
            path.write_text("".join(json.dumps(row, separators=(",", ":")) + "\n" for row in rows))
            codes = {"lean": run(lean / "leanchecker", "--from-export", path).returncode}
            for mode, extra in modes.items():
                codes[mode] = run(args.checker.resolve(), *args.checker_arg, *extra, path).returncode
            results[path.stem] = dict(codes, sha256=hashlib.sha256(path.read_bytes()).hexdigest())
            # The Nat-for-proof mutation is outside the baseline's rejection
            # rules. It must never be accepted, or introduce a new decline.
            allowed = (1, 2) if expected and name == "throughChunk" else (expected,)
            passed &= codes["lean"] == expected and codes["base"] in allowed
            passed &= all(codes[mode] in (expected, codes["base"]) for mode in modes)
    print(json.dumps(results, indent=2))
    return int(not passed)


if __name__ == "__main__":
    raise SystemExit(main())
