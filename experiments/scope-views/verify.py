"""Check scoped terms and malformed inputs against the pinned Lean export checker."""
from pathlib import Path
from collections import Counter
import json, os, platform, shutil, subprocess, sys

if platform.system()!='Linux': raise SystemExit('Linux required')
out,lean,baseline,views,oracle=[Path(p).resolve() for p in sys.argv[1:6]]
opts=sys.argv[6:]
out.mkdir()
os.environ.update(LEAN_PATH=str(out),LEAN_NUM_THREADS='1')
os.environ.pop('SCOPECHECK_SAMPLE_IDS',None)

def run(*args):
    return subprocess.run(args,cwd=out,capture_output=True,timeout=60)

shutil.copyfile(Path(__file__).with_name('LexicalExamples.lean'),out/'LexicalExamples.lean')
run(lean/'lean','-j1','-o','LexicalExamples.olean','LexicalExamples.lean').check_returncode()
summary=Counter()
for name in ('direct','nested','binder','crossed','underPi'):
    raw=run(lean/'leanexport','LexicalExamples','--','LexicalExamples.'+name)
    raw.check_returncode()
    for kind in ('original','alpha','invalid'):
        rows=[json.loads(s) for s in raw.stdout.splitlines()]
        nodes={r['ie']:r for r in rows if 'ie' in r}
        body=rows[-1]['def']['value']
        while 'lam' in nodes[body]:
            lam=nodes[body]['lam']
            if kind=='alpha': lam['name']=0
            body=lam['body']
        if kind=='invalid':
            if name=='crossed':
                while 'app' in nodes[body]: body=nodes[body]['app']['fn']
                us=nodes[body]['const']['us']
                assert len(us)==2 and us[0]!=us[1]
                us.reverse()
            else:
                if name=='nested': body=nodes[body]['app']['arg']
                edge=nodes[body]['app']
                assert 'bvar' in nodes[edge['arg']] or name=='binder'
                # Under the last lambda #0 is the other proof, or a function
                # when the intended term is an application.
                edge['arg']=next(i for i in nodes if i<body and nodes[i].get('bvar')==0)
        path=out/f'{name}-{kind}.ndjson'
        path.write_text(''.join(json.dumps(r,separators=(',',':'))+'\n' for r in rows))
        expected=run(lean/'leanchecker','--from-export',path).returncode
        tests=[run(b,*opts,'--stats',path) for b in (baseline,views,oracle)]
        codes=[r.returncode for r in tests]
        print(name,kind,expected,codes)
        assert expected==int(kind=='invalid') and len(set(codes))==1
        if not expected:
            assert codes[0]==0 and b'views ' in tests[1].stderr
        else: assert codes[0] in (1,2)
        summary[expected,codes[0]]+=1
print(summary)
