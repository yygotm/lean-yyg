"""Construct independent deep spines on a checked natural-number declaration prefix."""
from pathlib import Path
import json,sys,subprocess,platform
if platform.system()!="Linux": raise SystemExit("Linux only")
source,out,lean,checker=map(lambda x: Path(x).resolve(),sys.argv[1:5])
opts=sys.argv[5:]
out.mkdir()
records=[json.loads(x) for x in source.read_text().splitlines()]
thm=records.pop()['thm']
expr={row["ie"]:row for row in records if "ie" in row}
names={row["in"]:row["str"] for row in records if "str" in row}
def nat_member(label):
    return next(i for i,s in names.items() if s["str"]==label and
                names.get(s["pre"],{}).get("str")=="Nat")
eq_nat=expr[expr[thm["type"]]["app"]["fn"]]["app"]["fn"]
nat=expr[eq_nat]["app"]["arg"]
refl=expr[thm["value"]]["app"]["fn"]
# Keep the declarations, discard the source theorem and its deep term.
cut=max(i for i,r in enumerate(records) if "def" in r)
prefix=records[:cut+1]
base=max(r["ie"] for r in prefix if "ie" in r)+1
prefix.extend(r for r in records[cut+1:] if "in" in r)
for case in ("outer","capture","twice","type","chain"):
    for bad in (False,True):
        rows=[]
        def emit(key,value):
            result=base+len(rows)
            rows.append({"ie":result,key:value})
            return result
        def app(a,b):return emit("app",{"fn":a,"arg":b})
        def literal(i):return emit("natVal",str(i))
        def const(s):return emit("const",{"name":nat_member(s),"us":[]})
        def bound(i):return emit("bvar",i)
        def copy(i):
            e=expr[i]
            if "const" in e:return emit("const",e["const"])
            a=e["app"]
            return app(copy(a["fn"]),copy(a["arg"]))
        eq=copy(eq_nat)
        rf=copy(refl)
        n=1280
        zero=literal(0)
        if case=="chain":
            succ=const("succ")
            lhs=zero
            rhs=literal(1) if bad else const("zero")
            for i in range(n):
                lhs=app(succ,lhs)
                rhs=app(succ,rhs)
        else:
            add=const("add")
            one=literal(1)
            # Outermost argument 1, then zero. Innermost can depend on
            # the first argument or the second. Every body gets typechecked.
            lhs=bound(n-1) if case in ("outer","type") else bound(0)
            if case=="twice":lhs=app(app(add,lhs),lhs)
            for i in reversed(range(n)):
                fn=emit("lam",{"binderInfo":"default","name":0,"type":nat,"body":lhs})
                arg=one if i==0 else zero
                if case=="type" and bad and i==n//2:arg=nat
                if case in ("capture","twice") and i==n-1:arg=bound(i-1-int(bad))
                lhs=app(fn,arg)
            rhs=literal(2 if case=="twice" else 1+int(case=="outer" and bad))
        final=dict(thm,type=app(app(eq,lhs),rhs),value=app(rf,rhs))
        path=out/(case+("-bad" if bad else "-good")+".ndjson")
        path.write_text("".join(json.dumps(r,separators=(',',':'))+"\n"
                        for r in [*prefix,*rows,{"thm":final}]))
        def check(args):
            p=subprocess.run([*args,path],timeout=150,capture_output=True)
            if p.returncode not in (0,1,2):raise RuntimeError(p.stderr[:300])
            return p
        truth=check([lean,"--from-export"])
        if truth.returncode!=int(bad):raise RuntimeError((case,bad,truth.returncode,truth.stderr[:300]))
        result=check([checker,*opts,"--stats"])
        print(path.name,truth.returncode,result.returncode,flush=True)
        if result.returncode not in (truth.returncode,2):
            raise RuntimeError(result.stderr[:300])
