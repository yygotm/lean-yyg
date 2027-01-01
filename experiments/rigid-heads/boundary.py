"""Names are read for reporting only. Resolve duplicate keys to their first index."""
import json,sys
from pathlib import Path
log=Path(sys.argv[2])
last=[line for line in log.read_text().splitlines() if line.startswith('boundary ')][-1].split()
want={int(last[1])}
for token in last[3:last.index('work')]:
    if ':' in token:want.add(int(token.split(':')[0]))
names={0:""}
with open(sys.argv[1]) as src:
    for row in src:
        if '"in"' not in row: continue
        r=json.loads(row)
        if "in" not in r:continue
        v=r.get("str",r.get("num"))
        prefix=names[v["pre"]]
        names[r["in"]]=(prefix+"." if prefix else "")+str(v.get("str",v.get("i")))
        want.discard(r["in"])
        if not want: break
assert not want
print(names[int(last[1])],last[2])
for a,b in [('delta','major'),('major','work')]:
    print(a,*[names[int(t.split(':')[0])]+":"+t.split(':')[1] for t in last[last.index(a)+1:last.index(b)]])
print(*last[last.index("work"):])
