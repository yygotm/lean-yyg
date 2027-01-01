#!/usr/bin/env python3
"""Read direct Scopecheck logs and verify the toggled Callgrind region totals."""
from pathlib import Path
import re
import sys

def read(stem):
    log = stem.with_suffix(".log").read_text()
    profile = stem.with_suffix(".cg").read_text()
    total = int(re.search(r"^totals: (\d+)$", profile, re.M)[1])
    collected = int(re.search(r"Collected : (\d+)", log)[1])
    assert total == collected and total > 0
    counters = {}
    for line in log.splitlines():
        if line.startswith(("lines=", "compiled=", "groups=", "walks=", "manifest ")):
            counters.update(re.findall(r"(\w+)=(\S+)", line))
    assert all(key in counters for key in ("walks", "declarations", "lines", "ops"))
    counters.pop("seconds", None)
    return int(counters["walks"]), total, counters

def report(root, inputs):
    for name in inputs:
        n, ref, expected = read(root / f"baseline-{name}")
        for variant in ("baseline", "chain", "capped", "demand"):
            count, ir, stats = read(root / f"{variant}-{name}")
            changed = sorted(k for k in expected.keys() | stats.keys()
                             if expected.get(k) != stats.get(k))
            assert n == count and not set(changed) - {"pruned"}, changed
            print(name, variant, n, ir, f"{ir/n:.2f}", f"{(ir/ref-1)*100:+.3f}%",
                  stats["pruned"], flush=True)

if __name__ == "__main__":
    report(Path(sys.argv[1]), sys.argv[2:] or ["461", "20"])
