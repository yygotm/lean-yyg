"""Freeze 24 theorem names or map them into a new fixed-format export."""
import hashlib
import json
from pathlib import Path
import sys


def select(trace):
    costs = {}
    with trace.open() as f:
        for line in f:
            if line.startswith("@ "):
                _, name, kind, ok, elapsed, work = line.split()
                if kind == "2":
                    i = int(name)
                    costs[i] = costs.get(i, 0) + int(elapsed)
    bands = [[i for i, t in costs.items() if a <= t < b]
             for a, b in [(100_000, 1_000_000), (1_000_000, 10_000_000)]]
    mass = [sum(costs[i] for i in band) for band in bands]
    first = round(24 * mass[0] / sum(mass))
    selected = {}
    for j, (band, count) in enumerate(zip(bands, [first, 24-first])):
        print("band", j, len(band), mass[j], count, file=sys.stderr)
        for i in sorted(band, key=lambda k: hashlib.sha256(f"scope-25/{k}".encode()).digest())[:count]:
            selected[i] = {"band": j, "ns": costs[i], "original": i}
    return selected


def records(path):
    # This diagnostic only handles the pinned lean4export 3.2.0 serialization.
    names = [""]
    with path.open("rb") as f:
        for row in f:
            if row.startswith(b'{"in":'):
                x = json.loads(row)
                if x["in"] != len(names):
                    raise ValueError("non-contiguous name table")
                p = x.get("str") or x["num"]
                parent = names[p["pre"]]
                child = str(p.get("str", p.get("i")))
                names.append(parent+"."+child if parent else child)
            elif row.startswith(b'{"thm":'):
                i = json.loads(row)["thm"]["name"]
                yield i, names[i]


if __name__ == "__main__":
    mode, source, export = sys.argv[1:]
    if mode == "select":
        selected = select(Path(source))
        for i, name in records(Path(export)):
            if i in selected:
                selected[i]["name"] = name
                if all("name" in x for x in selected.values()):
                    break
        if len({x["name"] for x in selected.values()}) != 24:
            raise ValueError("incomplete sample")
        json.dump(list(selected.values()), sys.stdout, ensure_ascii=False, indent=2)
        print()
    elif mode == "ids":
        targets = [x["name"] for x in json.loads(Path(source).read_text())]
        names = {}
        for i, name in records(Path(export)):
            if name in targets:
                if name in names:
                    raise ValueError("ambiguous theorem name: " + name)
                names[name] = i
        if len(targets) != 24 or len(names) != 24:
            raise ValueError("expected 24 distinct theorem names")
        print(*(names[name] for name in targets))
    else:
        raise SystemExit("select TRACE NDJSON or ids SAMPLE_JSON NDJSON")
