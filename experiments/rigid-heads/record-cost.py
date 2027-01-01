"""Linux only. Measure marginal instructions in uniform canonical record streams."""
import os
from pathlib import Path
import re
import subprocess
import sys
import tempfile

if sys.platform != "linux":
    raise SystemExit("Linux only")

exe, source, *flags = sys.argv[1:]
with open(source, "rb") as stream:
    header = stream.readline()
assert header.startswith(b'{"meta":')
initial = header + b'{"in":1,"str":{"pre":0,"str":"a"}}\n{"ie":0,"sort":0}\n'
patterns = {
    "app": '{"app":{"arg":%d,"fn":%d},"ie":%d}',
    "lam": '{"ie":%d,"lam":{"binderInfo":"default","body":%d,"name":1,"type":%d}}',
    "forallE": '{"forallE":{"binderInfo":"default","body":%d,"name":1,"type":%d},"ie":%d}',
    "const": '{"const":{"name":1,"us":[]},"ie":%d}',
    "const1": '{"const":{"name":1,"us":[0]},"ie":%d}',
    "bvar": '{"bvar":0,"ie":%d}',
    "sort": '{"ie":%d,"sort":0}',
    "name": '{"in":%d,"str":{"pre":0,"str":"var%d"}}',
}

def measure(file, rows):
    p = subprocess.run(["perf", "stat", "-x", ";", "-e", "instructions:u", "--",
                        exe, *flags, "--load-only", str(file)], env=dict(os.environ, LC_ALL="C"),
                       capture_output=True, text=True, timeout=60)
    m = re.search(r"^(\d+);;instructions:u;\d+;100\.00;", p.stderr, re.M)
    if not (m and p.returncode == 2 and f"lines={rows} declarations=0 " in p.stderr):
        raise RuntimeError(p.stderr[:500])
    return int(m[1])

with tempfile.TemporaryDirectory() as td:
    file = Path(td) / "records.ndjson"
    print("kind", "instructions_200k", "instructions_600k", "delta_per_row", sep="\t")
    for name, fmt in patterns.items():
        file.write_bytes(initial)
        fmt += "\n"
        samples = []
        start = 1
        for end in (200001, 600001):
            with file.open("a", encoding="ascii") as out:
                for i in range(start, end):
                    if name == "name":
                        ids = (i+1, i)
                    elif name in ("app", "forallE"):
                        ids = (i-1, i//2, i)
                    elif name == "lam":
                        ids = (i, i-1, i//2)
                    else:
                        ids = (i,)
                    out.write(fmt % ids)
            samples.append(measure(file, end + 2))
            start = end
        print(name, *samples, round((samples[1]-samples[0])/400000, 2), sep="\t", flush=True)
