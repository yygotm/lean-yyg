"""Aggregate only the self Ir of diagnostic bodies. No nested call costs."""
from collections import Counter
from pathlib import Path
import sys,re
lines=Path(sys.argv[1]).read_text().splitlines()
assert lines.count('events: Ir')==1
names={}
for line in lines:
    if m:=re.match(r'c?fn=\((\d+)\) (.*)',line):
        names[m[1]]=m[2]
own=Counter()
for i,line in enumerate(lines):
    if m:=re.match(r'fn=\((\d+)\)',line):
        name=names[m[1]]
        group=re.search(r'Kernel::head_cost<(\d+)>',name)
        family=int(group[1]) if group else -1
    elif re.match(r'^[0-9+*-]',line) and not lines[i-1].startswith('calls='):
        own[family]+=int(line.split()[1])
    elif line.startswith('totals:'):
        total=int(line.split()[1])
assert sum(own.values())==total and set(own)==set(range(-1,6))
for k in range(6):
    print(k,own[k])
print("eligible",sum(own[k] for k in range(5)),"of",total)
