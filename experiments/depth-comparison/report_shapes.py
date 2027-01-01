"""Resolve IDs offline and rank reduced roots in the fixed sample, not in the checker."""
from collections import Counter
from pathlib import Path
import json
import sys

ops = 'Bound Sort Const App Lam Pi Let Proj Nat BigNat Local String Bytes BinaryNat'.split()

def resolve(export,requested):
    labels={-1-i:'<'+name+'>' for i,name in enumerate(ops)}
    last=max(requested)
    names=['']
    with export.open('rb') as source:
        for row in source:
            if row.startswith(b'{"in":'):
                x=json.loads(row)
                assert len(names)==x['in']
                p=x.get('str') or x['num']
                parent=names[p['pre']]
                child=str(p.get('str',p.get('i')))
                names.append(parent+'.'+child if parent else child)
                if x['in'] in requested: labels[x['in']]=names[-1]
                if x['in']==last: break
    assert not requested.difference(labels)
    return labels

def read(log):
    roots=[]
    selected=[]
    data=[]
    for line in log.read_text().splitlines():
        if line.startswith('cost_body '):
            _,name,ok,*_=line.split()
            assert ok=='1'
            selected.append(name)
        if line.startswith('cost_root '):
            _,name,left,right,cls,n,work,delta,*_=line.split()
            if cls in ('1','2'):
                roots.append(tuple(map(int,(name,left,right,work,delta))))
        if line.startswith('shape '):
            _,a,b,w,left,right,made,seen,beta,iota,proj,*ds=map(int,line.replace('shape ','0 ',1).split())
            data.append((a,b,w,left,right,made,seen,beta,iota,proj,ds))
    assert len(roots)==len(data) and len(selected)==len(set(selected))==24
    rows=[]
    for (name,l,r,work,delta),(a,b,w,left,right,made,seen,beta,iota,proj,ds) in zip(roots,data):
        assert (l,r,work,delta)==(a,b,w,len(ds)) and seen<=made
        rows.append((work,name,l,r,left,right,made,seen,beta,iota,proj,ds))
    return sorted(rows,reverse=True)

def main():
    log,export=map(Path,sys.argv[1:])
    rows=read(log)
    top=rows[:10]
    names=resolve(export,{k for _,n,_,_,l,r,*other,ds in top for k in [n,l,r,*ds]})
    for part in [rows,top]:
        work=sum(row[0] for row in part)
        made=sum(row[6] for row in part)
        seen=sum(row[7] for row in part)
        print('B',len(part),work,round(100*work/sum(x[0] for x in rows),2),
              'made',made,'seen',seen,round(100*seen/max(1,made),2),
              'beta/iota/proj/delta',*[sum(row[i] for row in part) for i in (8,9,10)],
              sum(len(row[-1]) for row in part),file=sys.stderr)
    print('work\ttheorem\tactual_id\texpected_id\tactual_head\texpected_head\tcreated\tinspected\tpercent\tbeta\tiota\tprojection\tdelta\tfirst_unfolded\tmost_unfolded')
    for work,n,l,r,left,right,made,seen,beta,iota,proj,ds in top:
        common=', '.join(f'{names[k]} ({v})' for k,v in Counter(ds).most_common(4))
        print(work,names[n],l,r,names[left],names[right],made,seen,
              round(100*seen/made,2) if made else '-',beta,iota,proj,len(ds),
              names[ds[0]] if ds else '-',common or '-',sep='\t')
if __name__=='__main__':
    main()
