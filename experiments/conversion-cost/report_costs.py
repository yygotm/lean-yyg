"""Summarize disjoint conversion roots. Run on the Linux measurement host."""
import argparse
from collections import defaultdict
from pathlib import Path
import json
import statistics

names = ['A', 'B0', 'Bdelta', 'C0', 'Cdelta', 'unwound']
columns = 'roots work delta failed failed_delta limited cheap identical cutoffs'

def add(rows, size=9):
    out = [0]*size
    for row in rows:
        assert len(row)==size
        for i,x in enumerate(row):
            out[i]+=x
    return out

def report(label, bodies, table):
    n, work, opened, nested = bodies
    total = add(table)
    assert work>=total[1] and opened>=total[2]
    print(label,'attempts',n,'work',work,'delta',opened,'nested',nested)
    print('route',columns,'share_pair_work share_all_work')
    for name,row in list(zip(names,table))+[('total',total)]:
        c,w,d,f,fd,cap,light,same,cuts=row
        assert cap<=f<=w and fd<=d and same<=c
        print(name,*row,f'{100*w/max(1,total[1]):.3f}',f'{100*w/max(1,work):.3f}')
    print('outside_pair',work-total[1],'failed/body%',round(100*total[3]/work,3),
          'limited/failed%',round(100*total[5]/max(1,total[3]),3))
    for start,stop in [(1,3),(3,5)]:
        row = add(table[start:stop])
        print(names[start][0],*row,round(100*row[1]/max(total[1],1),3))
    print('Cdelta roots%',round(100*table[4][0]/max(total[0],1),4),
          'Cdelta work%',round(100*table[4][1]/max(total[1],1),3))

def main():
    ap=argparse.ArgumentParser(description=__doc__)
    ap.add_argument('log', type=Path)
    ap.add_argument('--sample', type=Path)
    ap.add_argument('--save-roots',type=Path)
    args=ap.parse_args()
    rows=defaultdict(list)
    roots=[]
    totals={}
    classes={}
    participants=[]
    for line in args.log.read_text().splitlines():
        if not line.startswith("cost_"): continue
        tag,*rest=line.split()
        i,*r=map(int,rest)
        if tag=='cost_body':
            participants.append((i,*r))
        elif tag=='cost_root':
            left,right,route,*data=r
            assert data[0]==1
            rows[route].append(data)
            roots.append((i,left,right,route,*data))
        elif tag=='cost_all':
            totals[i]=r
        elif tag=='cost_class':
            classes[i,r[0]]=r[1:]
    assert len(participants)==len({b[0] for b in participants})==24
    assert all(b[1]==1 for b in participants)
    assert set(x[0] for x in roots)==set(b[0] for b in participants)
    if args.sample:
        assert set(x['original'] for x in json.loads(args.sample.read_text()))==set(b[0] for b in participants)
    body=add([b[1:] for b in participants],4)
    report("sample",body,[add(rows[j]) for j in range(6)])
    for route in [2,4]:
        values=sorted(r[2] for r in rows[route])
        if values:
            print(names[route],"delta min/median/p95/max",min(values),statistics.median(values),
                  values[(95*len(values)-1)//100],max(values))
    for accepted in (1,0):
        report("success" if accepted else "failed attempt",totals[accepted],
               [classes[accepted,i] for i in range(6)])
    print('all attempt work',totals[0][1]+totals[1][1])
    if args.save_roots:
        with args.save_roots.open('w') as f:
            print('name_id actual expected route',columns,file=f)
            for i,l,r,route,*data in roots:
                print(i,l,r,names[route],*data,file=f)

if __name__=='__main__':
    main()
