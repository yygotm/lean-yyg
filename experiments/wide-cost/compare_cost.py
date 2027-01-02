"""Verify the diagnostic runs and compare native measurements without sampling."""
from pathlib import Path
from hashlib import sha256
import csv
import re
import sys

if sys.platform != "linux":
    raise SystemExit("Linux only")


def check(ok, tag):
    if not ok:
        raise ValueError(tag)


def read(file, rc=0):
    text = Path(file).read_text()
    n, = re.findall(r"^(\d+);;instructions:u;[0-9]+;100.00;;$", text, re.M)
    times, = re.findall(r"^user=([\d.]+) sys=([\d.]+) wall=([\d.]+) rss_kib=(\d+) exit=(\d+)$", text, re.M)
    check(int(times[-1]) == rc, file)
    return int(n), times[:4]


def stderr(*args):
    print(*args, file=sys.stderr)


def stats(path):
    return [s for s in Path(path).read_text().splitlines()
            if s.startswith(("proj ", "manifest ", "compiled=", "meet ", "groups=", "parents="))]


wide = Path(sys.argv[1])
base = stats("full.middle")
check(len(base) == 5, "baseline")
for f in ("200003.err","317227.err","events.err","split.err","split.cg.log","wide.cg.log"):
    check(base == stats(f), f)
events, = [line.split()[1:] for line in Path("events.err").read_text().splitlines() if line.startswith("counts ")]
p, h, d, f, fresh, eq, eh, er, norm, nh, nr = map(int,events)
check(p == h+f+fresh and d>=f, "creation partition")
stderr("app requests, hits, durable, durable hits, new, hit rate",p,h,d,f,fresh,f"{h/p:.3%}")
for name, probes, hits, repeats in (("compare",eq,eh,er),("whnf",norm,nh,nr)):
    stderr(name,probes,hits,probes-hits,repeats,f"{repeats/(probes-hits):.3%}")
with Path("info.tsv").open() as file:
    rows = {line["self"]:line for line in csv.DictReader(file, delimiter="\t")}
sub = ("batch","single","universe_subst","lift_close","plan")
for key in ("wide_cg", "split_cg"):
    n = int(rows["total"][key])
    for group in (sub, ("app_key","app_write","nodes","index"), ("reduction","equality"), ("inference",)):
        value = sum(int(rows[k][key]) for k in group)
        stderr(key,group,value,f"{value/n:.2%}")
    stderr(key,"without substitution",n-sum(int(rows[k][key]) for k in sub))
output = csv.writer(sys.stdout,delimiter="\t",lineterminator="\n")
output.writerow("sample variant instructions_u user_s sys_s wall_s rss_KiB exit change ratio_orleans probes hits hit_rate".split())
load = read("load.middle",2)
check("lines=7589002 declarations=54893 " in Path("load.middle").read_text(),"load only")
output.writerow(["middle","load",load[0],*load[1],2,*["-"]*5])
for sample in ("short","middle"):
    ref = read("full."+sample)[0]
    target = read("orleans."+sample)[0]
    stderr(sample,"cut",ref-target,f"{1-target/ref:.3%}")
    if sample=="middle":
        stderr("load share, remainder, budget if load unchanged, cut",f"{load[0]/ref:.3%}",
               ref-load[0],target-load[0],f"{(ref-target)/(ref-load[0]):.3%}")
    for tag in ("full","first","latest","orleans"):
        file = tag+"."+sample
        n, times = read(file)
        extra = ["-"]*3
        if tag in ("first","latest"):
            check(stats(file)==stats(tag+"-verify."+sample),file)
            check((Path(tag)/"checks.json").read_bytes()==(wide/"checks.json").read_bytes(),tag)
            digest = sha256((Path(tag)/"ayu").read_bytes()).hexdigest()
            check("ayu "+digest in Path(tag+".log").read_text(),tag)
            (requests,hits), = re.findall(r"^parents=(\d+) hits=(\d+)$",Path(file).read_text(),re.M)
            extra = [requests,hits,f"{int(hits)/int(requests):.3%}"]
        output.writerow([sample,"wide" if tag=="full" else tag,n,*times,0,f"{n/ref-1:+.3%}",f"{n/target:.4f}",*extra])
# Historical full-input comparison, kept separate from the new middle runs.
full = read(str(wide)+".full")[0]
peer = read(wide.parent/"orleans.full")[0]
stderr("historical full", full, peer, full-peer, f"{1-peer/full:.3%}",f"{full/peer:.3f}")
