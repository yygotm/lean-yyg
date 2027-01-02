"""Audit a completed run. Missing, timed-out and declined inputs are distinct."""
from ast import literal_eval
from collections import Counter
import csv
import hashlib
import json
from pathlib import Path
import re
import sys

if sys.platform != 'linux':
    raise SystemExit("Linux only")

root, fixed_small, fixed_extra = map(Path,sys.argv[1:])
root=root.resolve(strict=True)
variants=["together","direct","paired","stream"]
names=["base",*variants]

def require(condition, info):
    if not condition:
        raise ValueError(info)

def small(file):
    report=json.loads(file.read_text())
    rows={k:v["status"] for k,v in report["files"].items()}
    require(len(rows)==493 and sum(x.startswith('bad/') for x in rows)==235,file)
    for key,status in rows.items():
        require(key.startswith(("bad/","good/")) and status in (int(key.startswith('bad/')),2),(key,status))
    return rows

def tsv(file):
    return list(csv.reader(file.read_text().splitlines(),delimiter="\t"))

reference=small(fixed_small)
extra={name:int(code) for name,path,code in tsv(fixed_extra)}
require(len(extra)==10 and extra["mathlib"]==0 and set(extra.values())<={0,2},extra)
delta=tsv(root/"delta.tsv")
require(len(delta)==4 and len(set(row[0] for row in delta))==4,delta)
for row in delta:
    expected=int(".prefix." not in row[0])
    require(len(row)==8 and int(row[1])==expected and len(set(row[2:]))==1,row)
    require(int(row[2]) in ((1,2) if expected else (0,)),row)
bad=[int(row[2]) for row in delta if ".prefix." not in row[0]]
require(len(bad)==2,bad)
aliases={}
for line in (root/"aliases.tsv").read_text().splitlines():
    key,raw=line.split(" ",1)
    require(key not in aliases,key)
    aliases[key]=literal_eval(raw)
require(aliases.keys()=={"fullpass",*variants},aliases)
for key,row in aliases.items():
    require(len(row)==4 and row[:3]==aliases["fullpass"][:3] and sum(row[:3])==84,row)
    if key in ("paired","together","stream"):
        require(row[3]>0,(key,"no successful joins"))
for v in variants:
    entries=small(root/v/"corpus.json")
    require(reference==entries,(v,"493 regression"))
    more=tsv(root/v/"extra.tsv")
    require(len(more)==9 and {x[0] for x in more}==extra.keys()-{"mathlib"},v)
    for k,old,now in more:
        require(int(old)==extra[k]==int(now),(k,old,now))
    digest=hashlib.sha256((root/v/"ayu").read_bytes()).hexdigest()
    require(("ayu "+digest) in (root/(v+".log")).read_text(),(v,digest))
    require(json.loads((root/v/"checks.json").read_text())==
            json.loads((root.parent/"fullpass/checks.json").read_text()),(v,"training mismatch"))

def read(mode, data):
    log=(root/(mode+"."+data)).read_text()
    count,=re.findall(r"^(\d+);;instructions:u;",log,re.M)
    timing,=re.findall(r"^user=([\d.]+) sys=([\d.]+) wall=([\d.]+) rss_kib=(\d+) exit=(\d+)$",log,re.M)
    require(timing[-1]=="0" and int(count)>0,(mode,data))
    stats=re.search(r"^meet trials=(\d+) steps=(\d+) exact=(\d+) aligned=(\d+)(?: direct=(\d+) direct_ok=(\d+))?$",log,re.M)
    require(bool(stats)==(mode in variants),(mode,stats))
    return [int(count),*timing,*(stats.groups("-") if stats else ["-"]*6)]

out=csv.writer(sys.stdout,delimiter="\t",lineterminator="\n")
out.writerow("input mode instructions_u user_s sys_s wall_s rss_KiB exit trials turns exact aligned direct direct_ok".split())
for data in ["short","middle","full"]:
    results={mode:read(mode,data) for mode in names+(["jl","orleans"] if data=="full" else [])}
    base=results["base"][0]
    for mode,r in results.items():
        out.writerow([data,mode,*r])
        ratio=r[0]/base
        print(data,mode,f"{ratio-1:+.4%}",file=sys.stderr)
    if data=="full":
        current=results["orleans"][0]
        for mode in names:
            n=results[mode][0]
            print(mode,"orleans",round(n/current,5),"lean-jl",round(n/results['jl'][0],5),
                  "gap closed",f"{(base-n)/(base-current):.3%}","needed",f"{1-current/n:.3%}",
                  "change",n-base,"gap",n-current,file=sys.stderr)
counts=Counter([*reference.values(),*extra.values(),*bad])
require(counts.total()==505,counts)
print("all 4 matched",counts, file=sys.stderr)
