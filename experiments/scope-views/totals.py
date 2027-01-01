from pathlib import Path
import sys

ids=None
columns=[]
for tag in ('base','views'):
    rows=[list(map(int,line.split()[1:])) for line in Path(tag+'-count.log').read_text().splitlines()
          if line.startswith('lex ')]
    selected=[r[0] for r in rows]
    assert len(set(selected))==len(rows)==24
    if ids is None:
        ids=selected
        columns.append([r[1] for r in rows])
    else:
        assert ids==selected
        columns.extend(zip(*[r[1:] for r in rows]))
print('name_id\tbaseline_nodes\tview_nodes\tcalls\tstructural_matches\tforced_roots\tforce_nodes')
for row in zip(ids,*columns): print(*row,sep='\t')
print('total',*[sum(x) for x in columns],sep='\t')
a,b=[int(next(line.split()[1] for line in Path(tag+'.cg').read_text().splitlines()
              if line.startswith('totals:'))) for tag in ('base','views')]
print('Ir',a,b,round(100*(b/a-1),3),'nodes',round(100*(sum(columns[1])/sum(columns[0])-1),3),file=sys.stderr)
