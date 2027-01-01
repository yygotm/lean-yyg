"""Check proof arguments, preceding indices and following data against Lean."""

import argparse
from collections import Counter
import copy
import json
import os
from pathlib import Path
import platform
import re
import shutil
import subprocess


def wrong_local(source):
    rows = copy.deepcopy(source)
    terms = {r["ie"]: r for r in rows if "ie" in r}
    body = rows[-1]["def"]["value"]
    body = terms[body]["lam"]["body"]
    index = terms[body]["lam"]["body"]
    if terms[index]["bvar"] != 1:
        raise ValueError("expected outer argument")
    # Preserve the two well-formed binder types, including shared nodes.
    # Only replace the result with the local of the incompatible type.
    zero = next((i for i, row in terms.items() if row.get("bvar") == 0), None)
    if zero is None:
        zero = max(terms) + 1
        rows.insert(-1, {"ie": zero, "bvar": 0})
    last = max(terms) + 2 if zero not in terms else max(terms) + 1
    inner = copy.deepcopy(terms[body])
    inner["ie"] = last
    inner["lam"]["body"] = zero
    outer = copy.deepcopy(terms[rows[-1]["def"]["value"]])
    outer["ie"] = last + 1
    outer["lam"]["body"] = last
    rows[-1:-1] = [inner, outer]
    rows[-1]["def"]["value"] = last + 1
    return rows


def variants(original, case):
    yield "valid", original, 0
    yield "wrong-result", wrong_local(original), 1
    if case in ("prop", "nat", "ctor"):
        # Keep the later index but supply the earlier proof in its domain.
        rows = copy.deepcopy(original)
        terms = {r["ie"]: r for r in rows if "ie" in r}
        outer = terms[rows[-1]["def"]["type"]]["forallE"]
        inner = terms[outer["body"]]["forallE"]
        earlier = terms[outer["type"]]["app"]
        later = terms[inner["type"]]["app"]
        if later["fn"] == earlier["fn"] or earlier["arg"] >= inner["type"]:
            raise ValueError("unexpected dependent application order")
        later["arg"] = earlier["arg"]
        yield "wrong-proof", rows, 1
    if case == "data":
        # The value type is in Type, so it cannot be registered as a theorem.
        rows = copy.deepcopy(original)
        decl = rows[-1].pop("def")
        rows[-1]["thm"] = {k: v for k, v in decl.items() if k not in ("safety", "hints")}
        yield "fake-theorem", rows, 1


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("baseline", type=Path)
    parser.add_argument("candidate", type=Path)
    parser.add_argument("lean_bin", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("--checker-arg", action="append", required=True)
    args = parser.parse_args()
    if platform.system() != "Linux":
        parser.error("run on Linux")
    out = args.output.resolve()
    out.mkdir(parents=True, exist_ok=True)
    tools = args.lean_bin.resolve()
    env = dict(os.environ, LEAN_PATH=str(out), LEAN_NUM_THREADS="1",
               PATH=str(tools) + os.pathsep + os.environ["PATH"])

    def run(*cmd):
        return subprocess.run(cmd, cwd=out, env=env, text=True, capture_output=True, timeout=60)

    module = "ManifestProbes"
    shutil.copyfile(Path(__file__).with_name(module + ".lean"), out / (module + ".lean"))
    build = run(tools / "lean", "-j", "1", "-o", module + ".olean", module + ".lean")
    if build.returncode:
        raise RuntimeError(build.stdout + build.stderr)
    counts = Counter()
    results = []
    options = [o for o in args.checker_arg if not o.startswith("--spine-work=")]
    for case in ("prop", "nat", "ctor", "after", "partial", "data", "type", "higher",
                 "markNat", "markProp"):
        exported = run(tools / "leanexport", module, "--", "ScopecheckManifest." + case + "Case")
        exported.check_returncode()
        original = [json.loads(s) for s in exported.stdout.splitlines()]
        for name, rows, expected in variants(original, case):
            path = out / f"{case}-{name}.ndjson"
            path.write_text("".join(json.dumps(r, separators=(",", ":")) + "\n" for r in rows))
            ref = run(tools / "leanchecker", "--from-export", path)
            if ref.returncode != expected:
                raise RuntimeError(f"{path.name} Lean: {ref.stdout[:400]} {ref.stderr[:400]}")
            for limit in (4096, 1, 8, 64):
                codes = []
                for binary in (args.baseline, args.candidate):
                    result = run(binary.resolve(), *options, f"--spine-work={limit}", "--stats", path)
                    codes.append(result.returncode)
                    if result.returncode not in (expected, 2):
                        raise RuntimeError(f"{path.name} {binary} {limit} {result.stderr[:500]}")
                if codes[0] != codes[1]:
                    raise RuntimeError(f"{path.name} {limit} {codes}")
                if name == "fake-theorem" and codes[-1] != 1:
                    raise RuntimeError("non-propositional theorem was not rejected")
                counts[codes[-1]] += 1
                results.append(dict(case=path.stem, limit=limit, lean=ref.returncode,
                                    baseline=codes[0], candidate=codes[1]))
                if not expected and limit == 4096:
                    m = re.search(r"manifest thm=(\d+) saturated=(\d+)", result.stderr)
                    if not m or codes[-1] != 0:
                        raise RuntimeError(result.stderr[:400])
                    skips = tuple(map(int, m.groups()))
                    print(case, skips)
                    if case in ("prop", "nat", "partial", "after", "markNat", "markProp") and not skips[0]:
                        raise RuntimeError("theorem path not exercised")
                    if case == "ctor" and not skips[1]:
                        raise RuntimeError("saturated constructor path not exercised")
    (out / "results.json").write_text(json.dumps(results, indent=2) + "\n")
    print(dict(counts))


if __name__ == "__main__":
    main()
