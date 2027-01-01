"""Mutate universe applications of two definitions in a Lean export."""

import argparse
import collections
import copy
import json
import os
from pathlib import Path
import subprocess
import sys
import tempfile


def cases(rows):
    heads = [i for i, row in enumerate(rows) if len(row.get("const", {}).get("us", [])) == 2]
    if len(heads) != 2:
        raise ValueError("expected the dependent-telescope-valid export with two polymorphic calls")
    a, b = rows[heads[0]]["const"]["us"]
    if a == b or rows[heads[1]]["const"]["us"] != [a, b]:
        raise ValueError("unexpected universe application")
    yield "original", rows, 0
    for index, head in enumerate(heads):
        for mode, args in (("reverse", [b, a]), ("repeat-first", [a, a]),
                           ("repeat-second", [b, b]), ("zero", [0, b])):
            changed = copy.deepcopy(rows)
            changed[head]["const"]["us"] = args
            yield f"call-{index}-{mode}", changed, 1
    # Rename both parameters throughout the export, including their
    # declaration lists. Each level reference still denotes the same slot.
    renamed = copy.deepcopy(rows)
    names = {row["il"]: row["param"] for row in rows if "param" in row}
    swap = {names[a]: names[b], names[b]: names[a]}
    for row in renamed:
        if "param" in row:
            row["param"] = swap[row["param"]]
        if "def" in row:
            d = row["def"]
            d["levelParams"] = [swap[x] for x in d["levelParams"]]
    yield "renamed", renamed, 0


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("leanchecker", "reference", "candidate", "export"):
        parser.add_argument(name, type=Path)
    args = parser.parse_args()
    if sys.platform != "linux":
        parser.error("Run on Linux.")
    runner = Path(__file__).resolve().parents[2] / "run-arena.sh"
    rows = [json.loads(line) for line in args.export.read_text().splitlines()]
    counts = collections.Counter()
    with tempfile.TemporaryDirectory() as tmp:
        for name, data, expected in cases(rows):
            path = Path(tmp) / (name + ".ndjson")
            path.write_text("".join(json.dumps(r, separators=(",", ":")) + "\n" for r in data))
            lean = subprocess.run([args.leanchecker, "--from-export", path], timeout=30,
                                  capture_output=True)
            if lean.returncode != expected:
                raise RuntimeError(f"{name}: unexpected Lean result {lean.returncode} {lean.stderr[:240]}")
            codes = []
            for checker in (args.reference, args.candidate):
                env = dict(os.environ, SCOPECHECK_BINARY=str(checker.resolve(strict=True)))
                run = subprocess.run(["sh", runner, path], timeout=30, env=env, capture_output=True)
                codes.append(run.returncode)
            print(name, expected, *codes)
            if codes[0] != codes[1] or codes[1] not in (expected, 2):
                raise RuntimeError(f"{name}: changed or incorrect verdict")
            counts[codes[1]] += 1
    print(dict(counts))


if __name__ == "__main__":
    main()
