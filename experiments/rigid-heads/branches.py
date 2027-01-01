"""Vary constructor fields and result equality. Compare with the pinned Lean checker."""
from pathlib import Path
import sys,os,subprocess,json,re,shutil,platform
if platform.system()!='Linux':raise SystemExit("Linux only")
out,lean,base,test=map(lambda x:Path(x).resolve(),sys.argv[1:5])
out.mkdir()
shutil.copyfile(Path(__file__).with_name("Branches.lean"),out/"Branches.lean")
os.environ.update(LEAN_NUM_THREADS="1",LEAN_PATH=str(out))
def run(*args):return subprocess.run(args,cwd=out,capture_output=True,timeout=90)
def emit(*args):
    p=run(*args)
    if p.returncode:raise RuntimeError(p.stdout[:1200],p.stderr[:400])
    return p.stdout
emit(lean/"lean","-j1","-o","Branches.olean","Branches.lean")
for case in ["leaf","fst","snd","tail","swapped","recursive","poly","binary"]:
    rows=list(map(json.loads,emit(lean/"leanexport","Branches","--","Branches."+case).splitlines()))
    last=rows.pop()["def"]
    terms={r["ie"]:r for r in rows if "ie" in r}
    names={0:""}
    for r in rows:
        if "in" not in r:continue
        part=r.get("str",r.get("num"))
        names[r["in"]]=(names[part["pre"]]+"."+str(part.get("str",part.get("i")))).strip(".")
    eq=terms[last['type']]['app']
    rhs=names[terms[eq["arg"]]["const"]["name"]]
    assert rhs in ("Bool.true","Bool.false")
    other=next(i for i,s in names.items() if s==("Bool.false" if rhs=="Bool.true" else "Bool.true"))
    n=max(terms)+1
    for bad in (False,True):
        extra=[{"ie":n,"const":{"name":other,"us":[]}},{"ie":n+1,"app":dict(eq,arg=n)}] if bad else []
        path=out/(case+("-bad" if bad else "-good")+".ndjson")
        result=dict(last,type=n+1) if bad else last
        path.write_text("".join(json.dumps(r,separators=(',',':'))+"\n" for r in [*rows,*extra,{"def":result}]))
        truth=run(lean/"leanchecker","--from-export",path)
        a,b=[run(exe,*sys.argv[5:],"--stats",path) for exe in (base,test)]
        m=re.search(rb'direct_iota_steps=(\d+)',b.stderr)
        print(path.stem,truth.returncode,a.returncode,b.returncode,int(m[1]) if m else "-",flush=True)
        assert truth.returncode==int(bad) and a.returncode==b.returncode
        assert b.returncode in ((1,2) if bad else (0,)),b.stderr[:400]
