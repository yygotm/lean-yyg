"""Extract matcher self costs and full input totals. Callgrind 3.26, one event."""
from collections import Counter
import re
from pathlib import Path
import sys

def read(path):
    names={}
    own=Counter()
    events=False
    total=None
    prev=''
    for line in path.read_text().splitlines():
        if line.startswith('events:'):
            if line!='events: Ir': raise ValueError(line)
            events=True
        m=re.match(r'(c?)fn=\((\d+)\)(?: (.+))?',line)
        if m:
            if m[3]: names[m[2]]=m[3]
            if not m[1]: caller=m[2]
        elif line.startswith('totals:'): total=int(line.split()[1])
        elif re.match(r'^[0-9+*-]',line) and not prev.startswith('calls='):
            own[caller]+=int(line.split()[1])
        prev=line
    if not events or sum(own.values())!=total: raise ValueError(path)
    cost=sum(n for i,n in own.items() if re.search(
        r'Kernel::(direct_domain|match_form|match_level_view|deref|read_bound)\(',names[i]))
    return total,cost

if __name__=='__main__':
    root,out=map(Path,sys.argv[1:])
    print('input\tvariant\tIr\tmatcher_self_Ir')
    for name in ('461','20','middle'):
        for dirname,tag in [(root,'trial'),(out,'expect'),(out,'reuse'),(out,'pair'),(out,'direct')]:
            ir,cost=read(dirname/f'{tag}-{name}.cg')
            print(name,tag,ir,cost,sep='\t')
