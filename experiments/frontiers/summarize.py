"""Audit completed runs under OUT/frontiers using sibling rendezvous logs."""
import ast
from collections import Counter
import csv
from hashlib import sha256
import json
from pathlib import Path
import re
import sys

if sys.platform!="linux":
    raise SystemExit("Linux only")

root=Path(sys.argv[1]).resolve(strict=True)
prior=root.parent/"rendezvous"
versions=["stream","audit","lazy","keys","both","edges","wide"]
def require(ok,msg):
    if not ok:
        raise ValueError(msg)

def binary(mode):
    return (prior if mode=="stream" else root)/mode

def read(path):
    return path.read_text().splitlines()

def files(mode):
    status={k:v["status"] for k,v in json.loads((binary(mode)/"corpus.json").read_text())["files"].items()}
    require(len(status)==493 and sum(k.startswith("bad/") for k in status)==235,mode)
    for k,rc in status.items():
        require(k.startswith(("good/","bad/")) and rc in (int(k.startswith("bad/")),2),(k,rc))
    return status

def extras(mode):
    rows=[l.split("\t") for l in read(binary(mode)/"extra.tsv")]
    require(len(rows)==9 and len(set(r[0] for r in rows))==9,mode)
    require(all(name!="mathlib" and r==s and s in ("0","2") for name,r,s in rows),mode)
    return {name:int(s) for name,r,s in rows}

def audit_tests():
    positive=files("wide")
    more=extras("wide")
    require(positive==files("stream") and more==extras("stream"),"decision mismatch")
    negative=[]
    for name,oracle,*codes in (line.split("\t") for line in read(root/"extras.tsv")):
        require(len(codes)==len(versions) and len(set(codes))==1,name)
        if ".prefix." in name:
            require(oracle==codes[0]=="0",name)
        else:
            require(oracle=="1" and codes[0] in ("1","2"),name)
            negative.append(int(codes[0]))
    require(len(negative)==2 and len(read(root/"extras.tsv"))==4,"delta")
    counts=Counter([*positive.values(),*more.values(),*negative,0]) # final 0 from full Mathlib
    require(counts.total()==505,counts)
    print("wide vs stream",counts,file=sys.stderr)

def check_variants():
    probes=json.loads((prior/"stream/checks.json").read_text())
    require(len(probes)==51 and set(probes.values())=={0,1,2},"PGO")
    for v in [*versions[1:],"witness"]:
        p=binary(v)
        digest=sha256((p/"ayu").read_bytes()).hexdigest()
        require("ayu "+digest in read(root/(v+".log")),v)
        require(json.loads((p/"checks.json").read_text())==probes,v)
    cases={k:ast.literal_eval(r) for k,r in (l.split(" ",1) for l in read(root/"joins.log"))}
    require(set(cases)==set(versions) and all(r[:3]==[24,6,54] for r in cases.values()),cases)

def record(tag,sample):
    lines=read(root/(tag+"."+sample))
    perf,=[l for l in lines if ";;instructions:u;" in l]
    times,=[l for l in lines if l.startswith("user=")]
    user,system,wall,rss,rc=re.fullmatch(r"user=([\d.]+) sys=([\d.]+) wall=([\d.]+) rss_kib=(\d+) exit=(\d+)",times).groups()
    n=int(perf.split(";")[0])
    require(rc=="0" and n>0,(tag,sample))
    return n,user,system,wall,rss,rc

def stats(lines):
    return [l for l in lines if not l.startswith(("scope_checks=","user=")) and ";;instructions:u;" not in l]

check_variants()
out=csv.writer(sys.stdout,delimiter="\t",lineterminator="\n")
out.writerow("input variant instructions_u user_s system_s wall_s rss_KiB exit change_vs_stream ratio_vs_orleans".split())
for sample in ("short","middle","full"):
    ordered=versions if sample!="full" else ["stream","wide"]
    data={v:record(v,sample) for v in [*ordered,"orleans"]}
    base=data["stream"][0]
    rival=data["orleans"][0]
    for v,line in data.items():
        out.writerow([sample,v,*line,f"{line[0]/base-1:+.4%}",f"{line[0]/rival:.5f}"])
    if sample!="full":
        for v in ("audit","lazy","edges"):
            require(stats(read(root/(v+"."+sample)))==stats(read(root/("stream."+sample))),v)
    else:
        require(stats(read(root/"stream.full"))==stats(read(prior/"stream.full")),"reference drift")
        n=data["wide"][0]
        print("full saved",base-n,"gap closed",f"{(base-n)/(base-rival):.4%}",
              "remaining",f"{1-rival/n:.4%}",file=sys.stderr)
audit_tests()
observed=read(root/"witness.full")
require(stats(observed)==stats(read(root/"wide.full")),"witness differs")
trace,=[l for l in observed if l.startswith("scope_checks=")]
asked,created=map(int,re.fullmatch(r"scope_checks=(\d+) created=(\d+)",trace).groups())
require(0<asked<=created,trace)
print(trace,"fraction",f"{asked/created:.4%}",file=sys.stderr)
collision,=[l for l in read(root/"collide.short") if l.startswith("same_slot=")]
metrics=re.fullmatch(r"same_slot=(\d+) other_epoch=(\d+) same_key=(\d+)",collision)
require(metrics and all(int(v)>0 for v in metrics.groups()),collision)
adverse=[ast.literal_eval(l.split(" ",1)[1]) for l in read(root/"collision-test.log")]
require(len(adverse)==2 and all(v[:3]==[24,6,54] for v in adverse),adverse)
print(collision,file=sys.stderr)
