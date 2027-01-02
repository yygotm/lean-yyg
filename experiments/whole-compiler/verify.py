"""Compare each binary to the pinned Lean decision and to the fixed checker."""
from collections import Counter
import hashlib
import json
from pathlib import Path
import subprocess
import sys

if sys.platform != "linux":
    raise SystemExit("Linux only")

wrapper, probes, report, fixed, *candidates = [Path(p).resolve(strict=True) for p in sys.argv[1:]]
flags = wrapper.read_text().split('exec "$checker" ',1)[1].replace("\\\n"," ").split('"$input"',1)[0].split()
if not candidates or not flags or not all(x.startswith("--") for x in flags):
    raise ValueError("provide a launcher, independent inputs, oracle report, reference and candidates")
cases = json.loads(report.read_text())
if len(cases) != 51:
    raise ValueError("unexpected probe count")
if len({p.parent for p in candidates}) != len(candidates):
    raise ValueError("use separate builds")
results = {}
counts = Counter()
for name, meta in cases.items():
    path = probes / (name + ".ndjson")
    if path.parent != probes or hashlib.sha256(path.read_bytes()).hexdigest() != meta["sha256"]:
        raise ValueError(name)
    if meta["lean"] not in (0,1):
        raise ValueError("no Lean decision: "+name)
    row = [meta["lean"]]
    for program in [fixed, *candidates]:
        rc = subprocess.run([program, *flags, path], capture_output=True, timeout=180).returncode
        if rc not in (meta["lean"], 2) or (len(row)>1 and rc != row[1]):
            raise ValueError((name, str(program), row, rc))
        row.append(rc)
    results[name] = row
    counts[tuple(row)] += 1
if not all(any(row[1] == x for row in results.values()) for x in (0,1)):
    raise ValueError("no positive or no negative decisions")
for i, program in enumerate(candidates, 2):
    if {k:r[i] for k,r in results.items()} != json.loads((program.parent/"checks.json").read_text()):
        raise ValueError("launch options differ from training")
print(json.dumps(results, indent=2))
print(sorted(counts.items()), file=sys.stderr)
