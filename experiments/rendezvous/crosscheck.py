"""Test joins of definitional aliases with Lean's kernel as oracle. Linux only."""
import itertools
import json
from pathlib import Path
import re
import subprocess
import sys
import tempfile

if sys.platform != "linux":
    raise SystemExit("Linux only")

def example(aliases, change, shape, under_lambda):
    records = [{"meta":{"exporter":{"name":"lean4export","version":"3.2.0"},
                        "format":{"version":"3.2.0"},
                        "lean":{"githash":"4b0b4e960f459d46bcc702df65fcda065cba602f","version":"4.38.0-rc1"}}}]
    names = {}
    def name(label):
        if label not in names:
            names[label] = len(names)+1
            records.append({"in":names[label],"str":{"pre":0,"str":label}})
        return names[label]
    records.extend([{"il":1,"succ":0}])
    u = name("u")
    records.append({"il":2,"param":u})
    ids={}
    def term(op,value):
        key=json.dumps([op,value])
        if key not in ids:
            ids[key]=len(ids)
            records.append({"ie":ids[key],op:value})
        return ids[key]
    def const(label,us=()):
        return term("const",dict(name=name(label),us=list(us)))
    def declare(label,ty,value=None,params=()):
        data=dict(name=name(label),levelParams=list(params),type=ty)
        if value is None:
            records.append({"axiom":dict(data,isUnsafe=False)})
        else:
            records.append({"def":dict(data,all=[name(label)],value=value,hints="abbrev",safety="safe")})
    def apply(f,*args):
        for a in args:
            f=term("app",dict(fn=f,arg=a))
        return f
    sort=term("sort",1)
    declare("Carrier",sort)
    ty=const("Carrier")
    def binder(op,body):
        return term(op,dict(name=name("p"),type=ty,body=body,binderInfo="default"))
    def pi(body):
        return binder("forallE",body)
    def lam(body):
        return binder("lam",body)
    declare("East",ty)
    declare("West",ty)
    x,y=const("East"),const("West")
    outer,inner=term("bvar",1),term("bvar",0)
    if shape=="sort":
        records.append({"il":3,"succ":2})
        family=pi(pi(term("sort",3)))
        declare("Family",family,lam(lam(term("sort",2))),[u])
    else:
        family=pi(pi(sort))
        declare("Family",family,params=[u])
    if shape in ("parts","localparts"):
        declare("Map",pi(ty))
    head="Family"
    for i in range(aliases):
        a,b=outer,inner
        if i==0 and shape=="reverse":
            a,b=b,a
        if i==0 and shape=="discard":
            b=a
        if i==1 and shape=="parts":
            b=apply(const("Map"),a)
        rhs=apply(const(head,[2]),a,b)
        head="Layer"+str(i)
        declare(head,family,lam(lam(rhs)),[u])
    actual_x=inner if under_lambda else x
    actual=apply(const(head,[0]),actual_x,y)
    if shape in ("local","localparts"):
        # A function argument supplies the inner lambda. Its parameters
        # must keep their order under the outer binder.
        g=term("bvar",2)
        def abstract(op,body):
            return term(op,dict(name=name("f"),type=family,body=body,binderInfo="default"))
        first=apply(const("Map"),inner) if shape=="localparts" else inner
        declare("Relay",abstract("forallE",family),
                abstract("lam",lam(lam(apply(g,first,outer)))))
        target=lam(lam(apply(const("Family",[0]),outer,inner)))
        actual=apply(const("Relay"),target,actual_x,y)
    declare("Source",pi(actual) if under_lambda else actual)
    a,b=actual_x,y
    if shape in ("reverse","local","localparts"):
        a,b=b,a
    if shape=="localparts":
        a=apply(const("Map"),a)
    if shape=="discard":
        b=a
    if shape=="parts":
        b=apply(const("Map"),a)
    if change=="left":
        a=x if a==y else y
    if change=="right":
        b=x if b==y else y
    expected=apply(const("Family",[int(change=="universe")]),a,b)
    if under_lambda:
        declare("Target",pi(expected),lam(apply(const("Source"),inner)))
    else:
        declare("Target",expected,const("Source"))
    return "".join(json.dumps(r,separators=(",",":"))+"\n" for r in records)

forward=sys.argv[1:2]==["--forward"]
lean,wrapper,*programs=[Path(p).resolve(strict=True) for p in sys.argv[1+int(forward):]]
flags=wrapper.read_text().split('exec "$checker" ',1)[1].replace("\\\n"," ").split('"$input"',1)[0].split()
if not programs or not flags or not all(x.startswith("--") for x in flags):
    raise ValueError("arguments")
counts=[[0,0,0,0] for p in programs]
joins=[[0,0,0] for p in programs]
with tempfile.TemporaryDirectory() as tmp:
    path=Path(tmp)/"case.ndjson"
    for spec in itertools.chain(
            itertools.product([1,3,7],["none","left","right","universe"],
                              ["pass","reverse","discard"],[False,True]),
            itertools.product([1,3,7],["none","universe"],["sort"],[False,True]),
            itertools.product([2],["none","left","right","universe"],
                              ["local","parts","localparts"] if forward else [],[False,True])):
        path.write_text(example(*spec))
        expected=int(spec[1]!="none")
        ref=subprocess.run([lean,"--from-export",path],capture_output=True,timeout=30)
        msg=ref.stdout+ref.stderr
        if ref.returncode!=expected or (b"Lean default kernel rejects" if expected else b"Lean default kernel accepts") not in msg:
            raise ValueError((spec,msg[:400]))
        baseline=None
        for p,c,j in zip(programs,counts,joins):
            result=subprocess.run([p,*flags,path],capture_output=True,timeout=30)
            if result.returncode not in (expected,2):
                raise ValueError((spec,p,result.returncode,result.stderr[:400]))
            if baseline is None:
                baseline=result.returncode
            if result.returncode!=baseline:
                raise ValueError((spec,p,baseline,result.returncode))
            c[result.returncode]+=1
            hit=re.search(rb"meet trials=\d+ steps=\d+ exact=(\d+) aligned=(\d+)",result.stderr)
            if hit and any(int(x) for x in hit.groups()):
                c[3]+=1
            stats=re.search(rb"forward hits=(\d+) links=\d+ parts=(\d+) local=(\d+)",result.stderr)
            if forward and stats:
                for i,n in enumerate(stats.groups()):
                    j[i]+=int(int(n)>0)
    for p,c in zip(programs,counts):
        print(p.parent.name,c)
    if any(c[:3]!=counts[0][:3] for c in counts):
        raise ValueError("decision counts differ")
    if forward:
        for p,j in zip(programs,joins):
            print(p.parent.name,"forward/parts/local",j)
        if not all(any(values) for values in zip(*joins)):
            raise ValueError("missing coverage")
