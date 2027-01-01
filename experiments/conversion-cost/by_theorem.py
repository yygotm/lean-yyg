"""Export per-theorem attribution in the same order as the frozen 24 rows."""
import csv
import json
from pathlib import Path
import sys
from collections import defaultdict
from report_costs import add

sample, log = map(Path,sys.argv[1:])
roots=defaultdict(lambda: defaultdict(list))
costs={}
for line in log.read_text().splitlines():
    if line.startswith("cost_root "):
        i,a,b,route,*data=map(int,line.split()[1:])
        roots[i][route].append(data)
    if line.startswith("cost_body "):
        i,ok,work,opened,nested=map(int,line.split()[1:])
        assert ok==1 and i not in costs
        costs[i]=(work,opened,nested)
assert len(costs)==len(roots)==24
out=csv.writer(sys.stdout,delimiter="\t",lineterminator="\n")
out.writerow("id name body_work checks comparison_work A_work B_work C_work delta C_failed_work C_failed_delta C_limited_work nested".split())
for info in json.loads(sample.read_text()):
    i=info["original"]
    body,opened,nested=costs[i]
    table=[add(roots[i][r]) for r in range(6)]
    assert not table[5][0]
    total=add(table)
    c=add(table[3:5])
    assert body>=total[1] and opened>=total[2]
    out.writerow([i,info["name"],body,total[0],total[1],table[0][1],add(table[1:3])[1],
                  c[1],total[2],c[3],c[4],c[5],nested])
