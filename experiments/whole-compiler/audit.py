"""Fail closed on any missing measurement, new decline, error or wrong decision."""
import csv
import json
from collections import Counter
from pathlib import Path
import re
import sys

if sys.platform != "linux":
    raise SystemExit("Linux only")
root, reference, extra = (Path(x) for x in sys.argv[1:])
def require(ok, why):
    if not ok:
        raise ValueError(why)

def corpus(path):
    raw = json.loads(path.read_text())['files']
    data = {k:v["status"] for k,v in raw.items()}
    require(len(raw)==493 and sum(k.startswith("good/") for k in raw)==258, path)
    require(sum(k.startswith("bad/") for k in raw)==235, path)
    for k, status in data.items():
        require(status in (int(k.startswith("bad/")), 2), (k,status))
    return data

base = corpus(reference)
with extra.open() as handle:
    extras = {k:int(code) for k,path,code in csv.reader(handle,delimiter='\t')}
require(len(extras)==10 and extras.get("mathlib")==0, extras)
require(all(v in (0,2) for v in extras.values()), extras)
for build in ("control","fullpass"):
    candidate = corpus(root/build/"corpus.json")
    require(base==candidate,build+" small regression")
    with (root/build/"extra.tsv").open() as handle:
        rows = list(csv.reader(handle,delimiter='\t'))
    require(len(rows)==9 and {k for k,_,_ in rows}==extras.keys()-{"mathlib"},rows)
    for k,ref,code in rows:
        require(extras[k]==int(ref)==int(code),(k,ref,code))

tags = ["l8","lean-meat","doppio","jl","fixed","control","fullpass"]
writer = csv.writer(sys.stdout,delimiter="\t",lineterminator="\n")
writer.writerow(["input","variant","instructions_u","user_s","system_s","wall_s","rss_KiB","exit"])
for suffix, variants in [("full",tags),("short",tags[-2:]),("middle",tags[-2:]),
                         ("load",tags[-3:]),("packet.short",["control","packet"]),
                         ("packet.middle",["control","packet"])]:
    amounts = {}
    for tag in variants:
        log = (root/(tag+"."+suffix)).read_text()
        count, = re.findall(r"^(\d+);;instructions:u;",log,re.M)
        row, = re.findall(r"^user=([\d.]+) sys=([\d.]+) wall=([\d.]+) rss_kib=(\d+) exit=(\d+)$",log,re.M)
        require(int(row[-1])==(2 if suffix=="load" else 0),(tag,suffix,row))
        amounts[tag] = int(count)
        writer.writerow([suffix,tag,count,*row])
    for ref in variants[:-1]:
        ratio = amounts[variants[-1]]/amounts[ref]
        print(suffix,ref,f"{ratio:.4f}x {ratio-1:+.3%}",file=sys.stderr)
print(Counter((k.split('/')[0],v) for k,v in base.items()),Counter(extras.values()),file=sys.stderr)
