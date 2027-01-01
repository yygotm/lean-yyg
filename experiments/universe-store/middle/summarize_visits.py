"""Summarize diagnostic visits per distinct syntax node of a declaration."""
from collections import defaultdict
import json
from pathlib import Path
import sys

sample, log = map(Path, sys.argv[1:])
targets = json.loads(sample.read_text())
cols = "nodes infer uncached unique_infer input_infer check_type whnf compare checked open_steps telescope_args".split()
groups = [[], []]
attempts = defaultdict(list)
with log.open() as stream:
    for row in stream:
        if row.startswith("visit "):
            key, ok, *values = map(int, row.split()[1:])
            attempts[key].append((ok,values))
assert set(attempts) == {x["original"] for x in targets}
print("name band attempts", *cols)
for t in targets:
    trace = attempts[t["original"]]
    assert sum(ok for ok,_ in trace) == trace[-1][0] == 1
    row = [sum(values) for values in zip(*(v for _,v in trace),strict=True)]
    assert len(row)==len(cols) and row[0] == trace[-1][1][0]*len(trace)
    row[0] = trace[-1][1][0]
    groups[t["band"]].append(row)
    print(t["name"],t["band"],len(trace),*row)
for name,group in zip(("short","long","total"),groups+[sum(groups,[])]):
    row=[sum(col) for col in zip(*group,strict=True)]
    print(name,len(group),*row)
    print(name,"ratios",*(round(v/row[0],3) for v in row))
    print(name,"at least twice",sum(v[1]>=2*v[0] for v in group))
