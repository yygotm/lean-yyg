"""Reduce raw Linux diagnostics to portable per-study tables."""
from pathlib import Path
from collections import Counter
import csv

def bills(path):
    groups=[]
    for line in path.read_text().splitlines():
        row=line.split()
        if not row: continue
        if row[0]=='limit':
            groups.append((int(row[2]),Counter(),Counter()))
        if row[0]=='bill':
            _,_,_,all_steps,last_steps,site=line.split(' ',5)
            name=site.split('Kernel::')[-1].split('(')[0]
            groups[-1][1][name]+=int(all_steps)
            groups[-1][2][name]+=int(last_steps)
    return groups

with open('limits.tsv','w') as file:
    write=csv.writer(file,delimiter='\t',lineterminator='\n').writerow
    write(['input','last_limit','function','charge','last_million'])
    for name in ('navier','reach','con'):
        n,t,l=bills(Path('last-'+name+'.log'))[-1]
        if sum(t.values())!=n or sum(l.values())!=min(n,10**6): raise ValueError((name,n,t.total(),l.total()))
        for key in sorted(t,key=lambda key:-l[key]):
            write([name,n,key,t[key],l[key]])
with open('paths.tsv','w') as file,open('states.tsv','w') as states:
    write=csv.writer(file,delimiter='\t',lineterminator='\n').writerow
    record=csv.writer(states,delimiter='\t',lineterminator='\n').writerow
    write(['input','path','work','work_within_normalization_and_conversion','delta_in_conversion','whnf_steps_in_conversion'])
    record(['input','uncached','distinct','different_parent','primary_hits','proved_again'])
    for tag in ('461','middle','full'):
        text=Path('totals-'+tag+'.log').read_text()
        table={}
        for line in text.splitlines():
            fields=line.split()
            if not fields: continue
            if fields[0]=='states': record([tag,*fields[1:]])
            if fields[0]=='bill':
                write([tag,*fields[1:]])
                table[fields[1]]=list(map(int,fields[2:]))
        for i in (1,2,3):
            if table['all'][i]!=table['resolved'][i]+table['abandoned'][i]:
                raise ValueError((tag,i))
        w=table['all'][1]
        print(tag,[(k,round(v[1]*100/w,4)) for k,v in table.items()])
        print('abandoned / total',round(100*table['abandoned'][1]/table['all'][0],4))
