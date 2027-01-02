"""Assign self counts once. Split is an instrument layout, not the baseline."""
from collections import Counter
import csv
import json
from pathlib import Path
import re
import subprocess
import sys

if sys.platform != "linux":
    raise SystemExit("Linux only")
wide = Path(sys.argv[1])
versions = json.loads((wide/"report.json").read_text())["versions"]


def perf(name):
    counts = Counter()
    for line in Path(name+".trace").open():
        if line.strip():
            comm, ip, sym = line.split(maxsplit=2)
            if comm != "ayu":
                raise ValueError(comm)
            counts[sym.strip()] += 1
    return counts


def cg(name):
    labels, counts = {}, Counter()
    fn, edge, total = None, False, None
    for line in Path(name+".cg").open():
        if line.startswith(("fn=", "cfn=")):
            key, _, label = line.strip().partition("=")[2].partition(" ")
            if label:
                labels[key] = label
            if line.startswith("fn="):
                fn = key
        elif line.startswith("calls="):
            edge = True
        elif line.startswith("totals:"):
            total = int(line.split()[1])
        elif line[0] in "0123456789*+-":
            if not edge:
                counts[fn] += int(line.split()[1])
            edge = False
    if counts.total() != total or not total:
        raise ValueError((counts.total(),total))
    grouped = Counter()
    for key, value in counts.items():
        grouped[labels[key]] += value
    return grouped


def group(n):
    n = re.sub(r"^(?:unsigned int|void|bool|int|unsigned long) (?=arena::)", "", n)
    if "arena::Kernel::StructuralIndex::" in n:
        return "index"
    n = n.split("(", 1)[0]
    if n.startswith(("arena::Export::","arena::Json::")):
        return "reader"
    if n.startswith(("malloc","calloc","realloc","free","cfree","operator new","operator delete")):
        return "allocator"
    if n.startswith(("ayu.spec.","[unknown")):
        return "unknown"
    if not n.startswith("arena::Kernel::"):
        return "other"
    key = n.removeprefix("arena::Kernel::")
    for category, prefix in (
        ("single", ("open", "open_uncached")),
        ("batch", ("open_many","open_batch","cached_batch")),
        ("plan", ("planned_open","emit_ref","execute_plan","compile_plan")),
        ("universe_subst", ("instantiate","subst_level","specialize_and_open")),
        ("lift_close", ("lift","close")),
        ("app_key", ("keyed_application",)),
        ("app_write", ("append_pair",)),
        ("index", ("match_node","match_const","StructuralIndex::","extend_indices")),
        ("nodes", ("make","pin_term","stable_children")),
        ("inference", ("infer","check_type","check_lambda","sort_of","check_scoped")),
        ("reduction", ("whnf","reduce_","project","prefix_body","apply_normal_head","finish_prefix","fixed_application")),
        ("equality", ("compare","eta_","comparison_","manifest_proof","equality_spine")),
        ("levels", ("max_form","validate_level","validate_uncached_level","level","pin_level")),
        ("environment", ("constant","Environment::")),
        ("limits", ("step",))
    ):
        if key.startswith(prefix) and (category!="single" or key in prefix):
            return category
    return "other"


def summarize(tag, raw):
    translated = Counter()
    for sym, n in raw.items():
        sym = re.sub(r"'\d+$", "", sym)
        k = re.sub(r"\.llvm\.\d+$", "", sym)
        translated[versions[k][0] if k in versions and not tag.startswith("split") else sym] += n
    decoded = subprocess.check_output(["c++filt","-p"],input="\n".join(translated)+"\n",text=True).splitlines()
    counts = Counter()
    names = Counter()
    for name, n in zip(decoded,translated.values(),strict=True):
        counts[group(name)] += n
        names[name] += n
    if counts.total()!=raw.total():
        raise ValueError(tag)
    if tag.endswith("cg"):
        print(tag, [(n[:55],v) for n,v in names.most_common(10)],file=sys.stderr)
    return counts


data = {k:summarize(k,perf(k)) for k in ("200003","317227","split")}
for tag in ("wide","split"):
    data[tag+"_cg"] = summarize(tag+"_cg",cg(tag))
out = csv.writer(sys.stdout, delimiter="\t",lineterminator="\n")
out.writerow(["self", *data])
out.writerow(["total", *[x.total() for x in data.values()]])
for key in sorted(set().union(*data.values())):
    out.writerow([key,*[x[key] for x in data.values()]])
    print(key,*[f"{x[key]/x.total():.2%}" for x in data.values()],file=sys.stderr)
