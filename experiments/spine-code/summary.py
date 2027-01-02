"""Check all measurements and compare application bytecode to physical work."""
from pathlib import Path
from hashlib import sha256
import ast
import csv
import json
import re
import sys

if sys.platform!="linux":
    raise SystemExit("Linux only")
root,wide=map(Path,sys.argv[1:])
variants=("packed","joint","online")
def require(ok,thing):
    if not ok:
        raise ValueError(thing)

def match(pattern,text):
    result,=re.findall(pattern,text,re.M)
    return result

def read(tag,sample):
    data=(root/(tag+"."+sample)).read_text()
    n=int(match(r"^(\d+);;instructions:u;",data))
    require(n>0,tag)
    user,system,wall,rss,rc=match(r"^user=([\d.]+) sys=([\d.]+) wall=([\d.]+) rss_kib=(\d+) exit=(\d+)$",data)
    require(rc=="0",tag)
    if tag=="orleans":
        return [n,user,system,wall,rss,*["-"]*7]
    raw=(root/(tag+"-diag")/sample).read_text()
    common=[line for line in raw.splitlines() if not line.startswith("nodes=")]
    require(common==data.splitlines()[:-2],(tag,sample,"diagnostic mismatch"))
    nodes,plan=map(int,match(r"^nodes=(\d+) from_plan=(\d+)$",raw))
    ops,skips=map(int,match(r"^compiled=\d+ runs=\d+ work=\d+ skipped=(\d+) ops=(\d+)$",raw)[::-1])
    pairs=map(int,match(r"^packed=(\d+) executed=(\d+) reused=(\d+)$",raw)) if tag!="wide" else (0,0,0)
    return [n,user,system,wall,rss,ops,skips,nodes,plan,*pairs]

base=json.loads((wide/"checks.json").read_text())
require(len(base)==51 and set(base.values())=={0,1,2},"probes")
for tag in variants:
    require(json.loads((root/tag/"checks.json").read_text())==base,tag)
    digest=sha256((root/tag/"ayu").read_bytes()).hexdigest()
    require("ayu "+digest in (root/(tag+".log")).read_text().splitlines(),tag)
aliases={}
for name in ("joins.log","online-tests.log"):
    for line in (root/name).read_text().splitlines():
        tag,counts=line.split(" ",1)
        aliases[tag]=ast.literal_eval(counts)
        require(aliases[tag][:3]==[24,6,54],line)
require(set(aliases)=={"wide",*variants},"alias results")
rows=list(csv.reader((root/"all-delta.tsv").read_text().splitlines(),delimiter="\t"))
require(len(rows)==4 and len(set(r[0] for r in rows))==4,rows)
for name,expected,*decisions in rows:
    oracle="0" if ".prefix." in name else "1"
    require(expected==oracle and len(decisions)==4 and len(set(decisions))==1,name)
    require(decisions[0] in (("0",) if oracle=="0" else ("1","2")),name)
logs=(root/"tested/cases.log").read_text().splitlines()
require(logs[::2]==["packed","joint","collide","online"],logs)
for case,record in zip(logs[::2],logs[1::2]):
    folded,ran,hits=map(int,match(r"^cases=2600 packed=(\d+) ran=(\d+) hits=(\d+)$",record))
    require(folded>0 and ran>0 and (hits>0)==(case in ("joint","collide")),case)

out=csv.writer(sys.stdout,delimiter="\t",lineterminator="\n")
out.writerow("sample variant instructions_u user_s sys_s wall_s rss_KiB vm_slots skipped nodes plan_nodes pairs pair_calls pair_hits change ratio_orleans".split())
for sample in ("short","middle"):
    rows={v:read(v,sample) for v in ("wide",*variants,"orleans")}
    baseline=rows["wide"]
    for tag,r in rows.items():
        out.writerow([sample,tag,*r,f"{r[0]/baseline[0]-1:+.4%}",f"{r[0]/rows['orleans'][0]:.5f}"])
        if tag in variants:
            print(sample,tag,"instructions, VM slots, terms, plan terms",
                  *[f"{r[i]/baseline[i]-1:+.4%}" for i in (0,5,7,8)],"pair hits",
                  f"{r[11]/r[10]:.4%}",file=sys.stderr)
