"""Parse count logs from the instrumented early build, never the optimized binaries."""
from pathlib import Path
import sys
print('input\tdelta\thold\tfamily\tcalls\tsame\tchanged\tinterrupted\tuncertain\twork\tstable_work')
for path in map(Path,sys.argv[1:]):
    total=[0]*7
    eligible=[0]*7
    for line in path.read_text().splitlines():
        if not line.startswith("head "): continue
        _,delta,hold,key,*row=line.split()
        vals=list(map(int,row))
        assert len(vals)==7 and sum(vals[1:5])==vals[0]
        print(path.stem,delta,hold,key,*vals,sep='\t')
        total=[a+b for a,b in zip(total,vals)]
        if key in ("local","axiom","opaque","thm") or (key=="definition" and delta=="0"):
            assert vals[2]==0
            eligible=[a+b for a,b in zip(eligible,vals)]
    assert total[0]
    print(path.stem,'all',total,'eligible before guards',eligible,file=sys.stderr)
    print("stable/all %.3f%%, candidate/all %.3f%%, candidate/stable %.3f%%" %
          (100*total[1]/total[0],100*eligible[1]/total[0],100*eligible[1]/total[1]),file=sys.stderr)
