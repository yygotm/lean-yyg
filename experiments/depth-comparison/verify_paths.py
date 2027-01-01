"""Change projection bodies, not names. Exercise both equal and unequal results."""
from collections import Counter
import json
import os
from pathlib import Path
import platform
import re
import shutil
import subprocess
import sys

def run(work,*cmd,ok=False):
    return subprocess.run(cmd,cwd=work,capture_output=True,check=ok,timeout=90)

def main():
    if platform.system()!='Linux':
        raise SystemExit('Run on Linux')
    work,lean,base,path=map(lambda s: Path(s).resolve(),sys.argv[1:5])
    flags=sys.argv[5:]
    work.mkdir()
    os.environ.update(LEAN_NUM_THREADS="1",LEAN_PATH=str(work))
    shutil.copyfile(Path(__file__).with_name('PathExamples.lean'),work/'PathExamples.lean')
    run(work,lean/'lean','-j1','-o','PathExamples.olean','PathExamples.lean',ok=True)
    counts=Counter()
    for test,n in [('first',2),('last',2),('nested',3),('under',3),('lifted',3)]:
        raw=run(work,lean/'leanexport','PathExamples','--','PathExamples.'+test,ok=True).stdout
        for mask in range(1<<n):
            rows=[json.loads(line) for line in raw.splitlines()]
            projections=[row['proj'] for row in rows if 'proj' in row]
            assert len(projections)==n
            for i,projection in enumerate(projections):
                projection['idx']^=(mask>>i)&1
            file=work/f'{test}-{mask}.ndjson'
            file.write_text(''.join(json.dumps(row,separators=(',',':'))+'\n' for row in rows))
            expected=run(work,lean/'leanchecker','--from-export',file).returncode
            assert expected==mask.bit_count()%2,(test,mask,expected)
            before,after=[run(work,b,*flags,'--stats',file) for b in (base,path)]
            match=re.search(rb'path_hits=(\d+)',after.stderr)
            used=bool(match and int(match[1]))
            if (before.returncode!=after.returncode or after.returncode not in (expected,2)
                or (not expected and (after.returncode!=0 or not used))):
                raise ValueError((test,mask,expected,before.returncode,after.returncode,used,after.stderr[:160]))
            counts[expected,after.returncode,used]+=1
    print('Lean, Scopecheck, observed path counter',counts)
if __name__=='__main__': main()
