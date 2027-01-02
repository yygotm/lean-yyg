"""Non-overlapping counts from an instrumented wide run. Run on Linux."""
from collections import Counter
from pathlib import Path
import csv
import re
import sys

if sys.platform!="linux":
    raise SystemExit("Linux only")
root,control=map(Path,sys.argv[1:])
operations="other open batch plan universe fused lift close".split()
contexts="outside compare whnf infer check".split()
kinds="Bound Sort Const App Lam Pi Let Proj Nat BigNat Local String Bytes BinaryNat".split()
def require(ok,detail):
    if not ok:
        raise ValueError(detail)

def items(data):
    lines=(root/("trace."+data)).read_text().splitlines()
    base=(control/("wide."+data)).read_text().splitlines()
    stats=[l for l in lines if not l.startswith(("attempts ","life "))]
    original=[l for l in base if not re.match(r"^(?:[0-9]+;;|user=)",l)]
    require(stats==original and any(l.endswith(" exit=0") for l in base),data)
    summary,=[l for l in lines if l.startswith("attempts ")]
    start,end,failed,rollback,hits=map(int,summary.split()[1:])
    require(start==end and start>0 and hits>0,summary)
    print(data,"start/end/unwinds/inductive_rollback/app_hits",summary,file=sys.stderr)
    rows=Counter()
    for line in lines:
        if not line.startswith("life "):
            continue
        _,raw,count=line.split()
        idx,mask=divmod(int(raw),16)
        idx,kind=divmod(idx,16)
        idx,rebuilt=divmod(idx,2)
        op,ctx=divmod(idx,5)
        key=(operations[op],contexts[ctx],kinds[kind],rebuilt,mask)
        require(key not in rows and int(count)>0,key)
        rows[key]=int(count)
    return rows

def totals(rows,fields):
    report={}
    for key,n in rows.items():
        idx=tuple(key[i] for i in fields)
        row=report.setdefault(idx,[0]*6)
        row[0]+=n
        mask=key[-1]
        if mask==0:
            row[1]+=n
        for i in range(4):
            if mask & (1<<i):
                row[i+2]+=n
    return sorted(report.items(),key=lambda x:-x[1][0])

def show(rows,fields,n):
    for group,row in totals(rows,fields)[:n]:
        print(*group,*row,f"{row[0]/sum(rows.values()):.3%}",f"{row[1]/row[0]:.3%}",file=sys.stderr)

out=csv.writer(sys.stdout,delimiter="\t",lineterminator="\n")
out.writerow(["input","operation","context","kind","rebuild","read","intern","parent","compare","nodes"])
for sample in ("short","middle","full"):
    rows=items(sample)
    print("total / no flag / read / intern / parent / compare / share / no flag rate",file=sys.stderr)
    show(rows,[],1)
    if sample=="full":
        require(sum(rows.values())==1173976532,"different witness count")
        for fields,n in [([0],8),([1],5),([2],8),([3],2),([0,1,2],12)]:
            show(rows,fields,n)
        cold=Counter({k:v for k,v in rows.items() if k[-1]==0})
        print("No observed use by operation/context/kind",file=sys.stderr)
        show(cold,[0,1,2],8)
    for key,n in sorted(rows.items()):
        out.writerow([sample,*key[:-1],*((key[-1]>>i)&1 for i in range(4)),n])
