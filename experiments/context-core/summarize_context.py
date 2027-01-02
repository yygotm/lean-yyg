"""Compare only matched declarations, then report all-process cost separately."""
from pathlib import Path
import re
import sys

if sys.platform != "linux":
    raise SystemExit("Linux only")


def fields(line):
    return {k: int(v) for k, v in re.findall(r"(\w+)=(\d+)", line)}


for tag in ("short", "middle"):
    log = Path("shadow." + tag).read_text()
    if "context-disagreement" in log:
        raise ValueError("different verdict")
    lines = [line for line in log.splitlines() if line.startswith("context ")]
    info = fields(lines[0])
    rows = {line.split()[1]: fields(line) for line in lines[1:]}
    m = rows["proved"]
    n = sum(d["n"] for d in rows.values())
    total = sum(d["old"] for d in rows.values())
    wasted = sum(d["new"] for key, d in rows.items() if key != "proved")
    empty = m["n"] * info["empty512"] / 512
    print(tag, f"{m['n']}/{n} declarations, {m['n']/n:.3%}",
          f"cost fraction {m['old']/total:.3%} of {total:,}, other attempts {wasted:,}")
    print(f"new/old {m['new']/m['old']:.5f}, empty-adjusted {(m['new']-empty)/(m['old']-empty):.5f}",
          f"apps/root {m['apps']/m['roots']:.5f}, apps/union {m['apps']/info['union']:.5f}")
    print(f"gate max {m['old']/5:,.1f} instructions, {1.2*m['roots']:,.1f} calls")
    for mode in ("leader", "jl", "fixed", "old", "fast"):
        text = Path(mode + "." + tag).read_text()
        if "exit=0" not in text:
            raise ValueError(mode)
        count = int(re.search(r"^(\d+);;instructions:u;", text, re.M)[1])
        if mode == "leader":
            top = count
        if mode == "jl":
            tenth = count
        if mode == "fixed":
            base = count
        print(mode, f"{count:,} {count/top:.3f}x", text.strip().splitlines()[-1])
    print(f"fast vs fixed {count/base-1:+.3%}, vs tenth {count/tenth:.3f}x")
