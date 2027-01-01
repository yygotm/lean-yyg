"""Export the independent Pair example and compare raw, nested projections."""
from pathlib import Path
from collections import Counter
import os,subprocess,shutil,sys,json,re,platform
if platform.system()!='Linux':raise SystemExit('Linux only')
out,lean,base,test=map(lambda x:Path(x).resolve(),sys.argv[1:5])
opts=sys.argv[5:]
out.mkdir()
src=Path(__file__).resolve().parent
fixture=src.parent/'depth-comparison'/'PathExamples.lean'
if not fixture.exists():fixture=src/'PathExamples.lean'
shutil.copyfile(fixture,out/'PathExamples.lean')
os.environ.update(LEAN_PATH=str(out),LEAN_NUM_THREADS="1")
def run(*args):
    return subprocess.run(args,cwd=out,capture_output=True,timeout=90)
run(lean/'lean','-j1','-o','PathExamples.olean','PathExamples.lean').check_returncode()
exp=run(lean/'leanexport','PathExamples','--','PathExamples.first')
exp.check_returncode()
prefix=[json.loads(r) for r in exp.stdout.splitlines()]
last=prefix.pop()['def']
ex={r['ie']:r for r in prefix if 'ie' in r}
right=ex[last['type']]['app']
eq=ex[right['fn']]['app']
refl=ex[last['value']]['app']['fn']
boolean=ex[refl]['app']['arg']
outer=ex[eq['arg']]['app']
inner=ex[outer['arg']]['app']
pack2=ex[inner['arg']]['app']
pack1=ex[pack2['fn']]['app']
lit=(pack2['arg'],pack1['arg'])
assert lit[1]==right['arg']
pair,holder=[r['proj']['typeName'] for r in prefix if 'proj' in r]
n=max(ex)+1
outcomes=Counter()
for mask in range(64):
    rows=[]
    def term(key,body):
        i=n+len(rows)
        rows.append({'ie':i,key:body})
        return i
    def app(f,a): return term('app',{'fn':f,'arg':a})
    def proj(i,x,t): return term('proj',{'typeName':t,'struct':x,'idx':i})
    identity=term('lam',{'binderInfo':'default','body':term('bvar',0),'type':boolean,'name':0})
    def project(x,i,j):
        return proj(j,proj(i,x,holder),pair)
    lhs=project(inner['arg'],mask&1,(mask>>1)&1)
    x,y=(mask>>4)&1,(mask>>5)&1
    pack=app(app(pack1['fn'],app(identity,lit[x])),lit[y])
    rhs=project(pack,(mask>>2)&1,(mask>>3)&1)
    final=dict(last,type=app(app(eq['fn'],lhs),rhs),value=app(refl,lhs))
    file=out/f'fields-{mask}.ndjson'
    file.write_text(''.join(json.dumps(row,separators=(',',':'))+'\n'
                    for row in [*prefix,*rows,{'def':final}]))
    lean_rc=run(lean/'leanchecker','--from-export',file).returncode
    equal=(1^(mask&1)^((mask>>1)&1))==(y if ((mask>>2)^(mask>>3))&1 else x)
    b,t=[run(binary,*opts,'--stats',file) for binary in (base,test)]
    count=re.search(rb'^proj (\d+) (\d+)',t.stderr,re.M)
    if lean_rc!=int(not equal) or b.returncode!=t.returncode or t.returncode not in (lean_rc,2) or (equal and t.returncode):
        raise ValueError((mask,lean_rc,b.returncode,t.returncode,t.stderr[:100]))
    outcomes[lean_rc,t.returncode,bool(count and int(count[2]))]+=1
print(outcomes)
assert outcomes[0,0,True]>0
