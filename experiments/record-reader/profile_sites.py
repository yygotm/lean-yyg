"""Read two existing Callgrind profiles. The PC ranges are specific to one
GCC binary and the script is never linked into the reader or checker."""
import argparse
import hashlib
from collections import Counter
from pathlib import Path
import re

def full(path):
    lines = path.read_text().splitlines()
    total = int(next(row[8:] for row in lines if row.startswith("totals: ")))
    edges = Counter()
    self_ir = 0
    fn = callee = ""
    for i, line in enumerate(lines):
        if line.startswith("fn="):
            fn = line.split()[0]
        elif line.startswith("cfn="):
            callee = line.split()[0]
        elif re.fullmatch(r"[+*\d-]+ \d+", line):
            cost = int(line.split()[1])
            if lines[i-1].startswith("calls="):
                edges[callee] += cost
            elif fn == "fn=(5700)":
                self_ir += cost
    assert total == 1056088094752
    for name, symbol in [(6072, "Kernel::check("), (5822, "Export::inductive("),
                         (6426, "Export::quotient("), (5700, "main::{lambda(")]:
        assert any(re.match(rf"c?fn=\({name}\) ", s) and symbol in s for s in lines)
    excluded = [edges[f"cfn=({k})"] for k in (6072,5822,6426)]
    print("Full", total, "excluded", excluded, "outside", total-sum(excluded),
          "lambda self", self_ir)

def detail(path):
    # --dump-instr=yes. A call edge has inclusive cost at its caller PC.
    lines = path.read_text().splitlines()
    assert any(re.match(r"c?fn=\(5684\) main::\{lambda", line) for line in lines)
    costs = Counter()
    active = False
    pc = 0
    for i, line in enumerate(lines):
        if line.startswith("fn="):
            active = line.split()[0] == "fn=(5684)"
        elif active and re.fullmatch(r"(0x[\da-f]+|[+-]\d+|\*) \S+ \d+", line):
            addr, _, cost = line.split()
            if addr.startswith("0x"):
                pc = int(addr,16)
            elif addr != "*":
                pc += int(addr)
            if not lines[i-1].startswith("calls="):
                costs[pc] += int(cost)
        if line.startswith("calls=1992218 0x4003590"):
            print("memchr edge",lines[i+1].split()[-1])
    assert sum(costs.values()) == 487625790
    print("line self",sum(costs.values()))
    for name, intervals in {
        "decimal main blocks": [(0x1621c,0x162ed),(0x1667c,0x1675d),(0x16780,0x16860),
                                (0x16aa8,0x16bb3)],
        "prefix and separators": [(0x1601e,0x1603b),(0x16208,0x1621c),(0x162ed,0x162ff),
                                  (0x16670,0x1667c),(0x1675d,0x16780),(0x16860,0x16873)],
        "index checks": [(0x16873,0x168b2)],
        "app registration main block": [(0x168b2,0x16969)]
    }.items():
        ir = sum(v for k,v in costs.items() if any(a<=k<b for a,b in intervals))
        print(name, ir, round(100*ir/sum(costs.values()),2))

if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    for key in ("binary","whole_cg","prefix_cg"):
        parser.add_argument(key,type=Path)
    args = parser.parse_args()
    assert hashlib.sha256(args.binary.read_bytes()).hexdigest() == (
        "a23d3d5acacccc1cba588e9267f09f0646e38c1033f9890f380317f878b198d6")
    full(args.whole_cg)
    detail(args.prefix_cg)
