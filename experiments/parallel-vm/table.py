"""Generate a public table from isolated perf logs without host paths."""
from pathlib import Path
import re, sys

if sys.platform != "linux":
    raise SystemExit("Linux only")
directory=Path(sys.argv[1])
def load(name):
    log=(directory/(name+".log")).read_text()
    ir=re.findall(r"^(\d+);;instructions:u;\d+;100\.00;;",log,re.M)
    timing=re.findall(r"user=([\d.]+) sys=([\d.]+) wall=([\d.]+) rss_kib=(\d+) exit=(\d+)",log)
    if len(ir)!=1 or len(timing)!=1:
        raise ValueError(name)
    u,s,w,m,rc=timing[0]
    if rc!=("2" if name=="reader-full" else "0"):
        raise ValueError((name,rc))
    if name.startswith(("w2-","w3-","w4-")) and "workers=" not in log:
        raise ValueError("serial fallback: "+name)
    return (int(ir[0]),round(float(u)+float(s),2),float(w),int(m),rc)
print("logical_cpus\tinput\tprogram\tinstructions_u\tcpu_s\twall_s\trss_KiB\texit\tinstructions_vs_fixed\tinstructions_vs_leaner8")
def section(cpus,stage,variants,suffix):
    results={n:load(n+suffix) for n in variants}
    for n,(ir,cpu,wall,rss,rc) in results.items():
        print(cpus,stage,n,ir,f"{cpu:.2f}",f"{wall:.2f}",rss,rc,
              f"{ir/results[variants[0]][0]:.6f}",f"{ir/results[variants[1]][0]:.6f}",sep="\t")
for stage in ("middle","full"):
    variants=["fixed","l8","l4","meat","doppio","julia","w2","vm","only","native"]
    if stage=="middle":
        variants.extend(["w1","w4"])
    else:
        variants.extend(["w1","w3","reader"])
        if (directory/"w4-full.log").exists() and "exit=0" in (directory/"w4-full.log").read_text():
            variants.append("w4")
    section("4-7",stage,variants,"-"+stage)
for stage in ("middle","full"):
    section("1-3,8,9,12,14,15",stage,["fixed-eight","leader8","w3-eight"],"-"+stage)
repeat=load("leader8-again")
print("1-3,8,9,12,14,15","full","leader8-repeat",*repeat,
      f"{repeat[0]/load('fixed-eight-full')[0]:.6f}",f"{repeat[0]/load('leader8-full')[0]:.6f}",sep="\t")
