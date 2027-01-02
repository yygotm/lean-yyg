"""Summarize mutually exclusive phases for application links in declaration bodies."""
from pathlib import Path
import sys
import csv

if sys.platform!="linux":
    raise SystemExit("Linux only")

writer = csv.writer(sys.stdout,delimiter="\t",lineterminator="\n")
writer.writerow("input pair links comparisons identical other expected result compare".split())
for log in map(Path,sys.argv[1:]):
    rows = [list(map(int,s.split()[1:])) for s in log.read_text().splitlines()
            if s.startswith("linkstats ")]
    if [r[0] for r in rows] != [0,1,2,3] or any(len(r)!=8 for r in rows):
        raise ValueError(log)
    total = sum(sum(r[4:]) for r in rows)
    if not total:
        raise ValueError("no steps")
    for name,row in zip(["outside","theorems","other-constants","non-constant"],rows):
        writer.writerow([log.stem,name,*row[1:]])
    print(log.stem,"total",total,file=sys.stderr)
    for n in (1,2,3):
        counts=[sum(r[i] for r in rows[1:n+1]) for i in (5,6,7)]
        print("groups 1.."+str(n),*counts,"share",f"{sum(counts)/total:.4%}",file=sys.stderr)
    print("same",f"{rows[1][3]/max(rows[1][2],1):.3%}",file=sys.stderr)
