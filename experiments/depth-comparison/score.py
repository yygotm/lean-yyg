"""Combine the small filewise results with individually checked large exports.
Run on Linux, using the same checker and flags for every input.
The SHA table belongs to this reporting script only.
"""
from collections import Counter
import hashlib
import json
from pathlib import Path
import platform
import sys

if platform.system()!='Linux': raise SystemExit('Linux required')
manifest,corpus,small,extra=map(Path,sys.argv[1:5])
tests={r['name']:r for r in json.loads(manifest.read_text())['tests'] if r['outcome'] in ('accept','reject')}
if Counter(r['outcome'] for r in tests.values())!={'accept':268,'reject':235}:
    raise ValueError("Expected the pinned 503 scored cases")
outcomes={}
def record(name,path,code):
    if name in outcomes or type(code) is not int or code not in (0,1,2):
        raise ValueError((name,code))
    entry=tests[name]
    if entry['size']!=path.stat().st_size: raise ValueError('size: '+name)
    with path.open('rb') as file:
        digest=hashlib.file_digest(file,'sha256').hexdigest()
    if digest!=entry['sha256']: raise ValueError('SHA-256: '+name)
    outcomes[name]=('accept','reject','decline')[code]

small_rows=json.loads(small.read_text())['files']
if len(small_rows)!=493: raise ValueError("Expected 493 small cases")
for rel,row in small_rows.items():
    folder,case=rel.split('/',1)
    name=case.removesuffix('.ndjson')
    if tests[name]['outcome']!={'good':'accept','bad':'reject'}[folder]: raise ValueError(name)
    record(name,corpus/rel,row['status'])
for row in extra.read_text().splitlines():
    name,path,status=row.split('\t')
    record(name,Path(path),int(status))
summary=Counter()
print('test\texpected\tactual\tlines\tsha256')
for name,entry in sorted(tests.items()):
    actual=outcomes.get(name,'not-run')
    summary[entry['outcome'],actual]+=1
    print(name,entry['outcome'],actual,entry['lines'],entry['sha256'],sep='\t')
print(summary,file=sys.stderr)
if len(outcomes)!=len(tests): raise SystemExit("Missing inputs reported as not-run")
if summary['accept','reject'] or summary['reject','accept']: raise SystemExit("Wrong result")
