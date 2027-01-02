"""Symbol-level instruction samples and separate weighted CPU-time accounting."""
from collections import Counter
from pathlib import Path
import csv
import json
import re
import subprocess
import sys

if sys.platform!="linux":
    raise SystemExit("Linux only")
root = Path(sys.argv[1])
versions = json.loads((root/"fullpass/report.json").read_text())["versions"]
folder = root/"samples"

def family(name):
    if name.startswith(("arena::Export::","arena::Json::")):
        return "reader"
    if name.startswith(("operator new","operator delete","malloc","calloc","realloc","free","cfree")):
        return "allocator"
    if name.startswith(("arena::Kernel::Environment::","arena::Environment::","arena::Env::")):
        return "environment"
    if name in ("[unknown]","[unknown_symbol]") or name.startswith("ayu.spec."):
        return "unknown"
    if not name.startswith("arena::Kernel::"):
        return "other"
    key = name.removeprefix("arena::Kernel::")
    for group, prefixes in (
        ("substitution", ("open","planned_open","specialize_and_open","emit_ref","close","lift","instantiate","subst_level")),
        ("terms", ("make_node","make<","StructuralIndex::","pin_term","match_node","stable_children")),
        ("universe",("max_form","validate_level","validate_uncached_level","compare_levels","level","pin_level")),
        ("inference", ("infer","check_type","check_lambda","application_telescope","sort_of","check_scoped")),
        ("conversion", ("compare","eta_","comparison_","manifest_proof","equality_spine")),
        ("reduction", ("whnf","reduce_","project","prefix_body","finish_prefix","apply_normal_head")),
        ("environment", ("constant",))
    ):
        if key.startswith(prefixes):
            return group
    return "other"

def sample(tag):
    # Count every IP, including failed symbolizations. Never add caller costs.
    counts = Counter()
    for line in (folder/(tag+".trace")).open():
        if not line.strip():
            continue
        comm, ip, sym = line.split(maxsplit=2)
        if comm!="ayu":
            raise ValueError(comm)
        sym = sym.strip()
        key = re.sub(r"\.llvm\.\d+$","",sym)
        counts[versions.get(key,[sym])[0]] += 1
    if not counts:
        raise ValueError("empty samples")
    decoded = subprocess.check_output(["c++filt","-p"],input="\n".join(counts)+"\n",text=True).splitlines()
    groups, names = Counter(), Counter()
    for name,n in zip(decoded,counts.values(),strict=True):
        groups[family(name)] += n
        names[name] += n
    print(tag,counts.total(),names.most_common(6),file=sys.stderr)
    if tag=="math":
        with (root/"results.tsv").open() as results:
            total, = (int(row["instructions_u"]) for row in csv.DictReader(results, delimiter="\t")
                      if row["input"]=="full" and row["variant"]=="fullpass")
        for keys in [("substitution",),("substitution","terms","reduction")]:
            fraction = sum(groups[k] for k in keys)/counts.total()
            print(keys, "share",fraction,"optimistic residual",total*(1-fraction),file=sys.stderr)
    return groups

def clocks():
    ns, kinds = Counter(), Counter()
    failed = attempts = 0
    for line in (folder/"bodies.txt").open():
        key,kind,error,elapsed = map(int,line.split())
        if kind not in range(4) or error not in (0,1) or elapsed<0:
            raise ValueError(line)
        attempts += 1
        failed += error*elapsed
        ns[key] += elapsed
        kinds[("axiom","def","thm","opaque")[kind]] += elapsed
    if not ns:
        raise ValueError("no body timers")
    print("attempts",attempts,"names",len(ns),"ns",ns.total(),"failure",failed/ns.total(),file=sys.stderr)
    for name,t in kinds.items():
        print(name,t,t/ns.total(),file=sys.stderr)
    order = sorted(ns.values(),reverse=True)
    for n in [10,100,1000,10000,100000]:
        print(n,sum(order[:n])/ns.total(),file=sys.stderr)

writer = csv.writer(sys.stdout,delimiter="\t",lineterminator="\n")
tags = sys.argv[2:] or ["short","middle","h70","h80","math"]
data = [sample(t) for t in tags]
writer.writerow(["samples",*tags])
for k in sorted(set().union(*data)):
    writer.writerow([k,*[d[k] for d in data]])
    print(k,*[f"{d[k]/d.total():.2%}" for d in data],file=sys.stderr)
if len(sys.argv)==2:
    clocks()
