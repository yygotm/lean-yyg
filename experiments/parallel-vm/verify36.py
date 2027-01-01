"""Cross-check the language and theorem ownership on independent probes."""
import json, hashlib, subprocess, sys
from pathlib import Path
from compile import parse

if sys.platform != "linux":
    raise SystemExit("Linux only")
spec = Path(__file__).with_name("open.ayu").read_text()
parse(spec)
for bad in [spec.replace("visit b 1","visit b 0",1),
            spec.replace("visit c 1","visit c 0"),
            spec.replace("visit c 0","visit a 0"),
            spec.replace("visit b 0","visit a 0",1),
            spec.replace("  emit","",1),
            spec.replace("rule App","rule Pi"),
            spec.replace("variable","emit")]:
    try:
        parse(bad)
    except ValueError:
        continue
    raise RuntimeError("invalid program compiled")

wrapper,control,workers,vm,only,native,probes,report = [Path(p).resolve(strict=True) for p in sys.argv[1:]]
flags=wrapper.read_text().split('exec "$checker" ',1)[1].replace("\\\n"," ").split('"$input"',1)[0].split()
if not all(x.startswith("--") for x in flags):
    raise ValueError("launcher")
def check(exe,args,path):
    result=subprocess.run([exe,*args,*flags,path],capture_output=True,timeout=180)
    if result.returncode not in (0,1,2):
        raise RuntimeError((path,result.returncode,result.stderr[-100:]))
    return result.returncode,result.stderr

probes_report=json.loads(report.read_text())
if not probes_report:
    raise ValueError("empty report")
agreed=0
for name,meta in probes_report.items():
    path=probes/(name+".ndjson")
    if path.parent != probes or hashlib.sha256(path.read_bytes()).hexdigest()!=meta["sha256"]:
        raise ValueError(name)
    expected,_=check(control,[],path)
    if expected not in (meta["lean"],2):
        raise ValueError(name)
    for prog,args in [(vm,[]),(only,[]),(native,[]),(workers,["--proof-workers=2"]),(workers,["--proof-workers=3"])]:
        rc,log=check(prog,args,path)
        if rc!=expected:
            raise ValueError((prog,name,args,rc,expected))
        if prog==workers and rc==0 and b"workers=" in log:
            agreed+=1
print("7 malformed programs rejected;",len(probes_report),"probes matched in all 5 modes;",agreed,"parallel accepts")
