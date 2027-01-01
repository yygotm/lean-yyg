"""Corrupt the proof on each worker in turn and require a non-acceptance."""
import json, subprocess, sys, tempfile
from pathlib import Path

if sys.platform != "linux":
    raise SystemExit("Linux only")
wrapper, base, parallel, leanchecker, ndjson = [Path(p).resolve(strict=True) for p in sys.argv[1:]]
flags = wrapper.read_text().split('exec "$checker" ',1)[1].replace("\\\n"," ").split('"$input"',1)[0].split()
if not all(x.startswith("--") for x in flags):
    raise ValueError("launcher")
prefix, indices = [], []
with ndjson.open("rb") as src:
    for line in src:
        if line.startswith(b'{"thm":'):
            indices.append(len(prefix))
        prefix.append(line)
        if len(indices)==6:
            break
if len(indices)!=6:
    raise ValueError("need at least six theorem records")
with tempfile.TemporaryDirectory() as temp:
    path=Path(temp)/"ownership.ndjson"
    for t in [-1,*range(6)]:
        lines=prefix.copy()
        if t>=0:
            i=indices[t]
            rec=json.loads(lines[i])
            rec["thm"]["value"]=rec["thm"]["type"]
            lines[i]=json.dumps(rec,separators=(",",":")).encode()+b"\n"
        path.write_bytes(b"".join(lines))
        records=[]
        for cmd in [[leanchecker,"--from-export"],[base,*flags],
                    *[[parallel,f"--proof-workers={n}",*flags] for n in (2,3,4)]]:
            r=subprocess.run([*cmd,path],capture_output=True,timeout=30)
            records.append(r.returncode)
            if len(records)>2 and (b"worker fallback to serial" in r.stderr)!=(t>=0):
                raise ValueError((t,r.stderr[-150:]))
        print(t,records)
        if (t<0 and any(records)) or (t>=0 and
            (records[0]!=1 or records[1] not in (1,2) or len(set(records[1:]))!=1)):
            raise ValueError("verdict mismatch")
