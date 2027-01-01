"""Inspect default Ir-only Callgrind files from the whole 1024 run."""
import re,sys,collections
lines=open(sys.argv[1]).readlines()
names={}
for s in lines:
 m=re.match(r'c?fn=\((\d+)\) (.*)',s)
 if m:names[m[1]]=m[2]
def kernel_name(n):
 m=re.search(r'arena::Kernel::([A-Za-z0-9_]+)',n)
 return m[1] if m else n[:25]
cost=collections.Counter()
count=collections.Counter()
for i,line in enumerate(lines):
 m=re.match(r'(c?)fn=\((\d+)\)',line)
 if m:
  if m[1]:callee=kernel_name(names[m[2]])
  else:fn=kernel_name(names[m[2]])
 if line.startswith("calls="):
  cost[fn,callee]+=int(lines[i+1].split()[1])
  count[fn,callee]+=int(line.split()[0][6:])
total=int(next(s.split()[1] for s in lines if s.startswith('totals:')))
part=0
for (x,y),v in cost.most_common():
 if ('infer' in x or 'check_type' in x or 'check_lambda' in x) and ('open' in y or 'instantiate' in y) and v>50000000:
  print(x,y,count[x,y],v)
  if 'open' in y:part+=v
print(part,part/total*100)
