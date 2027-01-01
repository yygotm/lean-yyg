"""Check CLI conflicts and compare one registered experiment with its baseline."""
import hashlib
import json
from pathlib import Path
import re
import subprocess
import sys

if sys.platform != "linux":
    raise SystemExit("Linux only")
control, test, wrapper, probes, report = [Path(arg).resolve(strict=True) for arg in sys.argv[1:]]
conflicts = {
    "batch-open-after": (64, 0),
    "batch-call-values": (11, 12),
    "batch-cache-bits": (13, 12),
    "spine-work": (4096, 16384),
    "spine-grace": (512, 4096),
    "proof-retry-work": (8000000, 16000000),
    "scoped-retry-work": (8000000, 24000000),
    "wide-cache-bits": (18, 20),
    "diagnose-substitution-cache-ways": (2, 1),
}

def run(cmd):
    return subprocess.run(cmd, capture_output=True, text=True, timeout=120)

for name, (bad, good) in conflicts.items():
    opt = f"--{name}={bad}"
    result = run([test, opt, f"--{name}={good}", "--batch-call-bits=16", "/path/does/not/exist"])
    if result.returncode != 3 or not result.stderr.startswith(opt + ": option unavailable"):
        raise RuntimeError(f"{opt}: {result.returncode} {result.stderr[:180]}")

# Extract the exact flags from the generated launcher's exec line.
body = wrapper.read_text().split('exec "$checker" ', 1)[1].replace("\\\n", " ")
flags = body.split('"$input"', 1)[0].split()
if not all(f.startswith("--") for f in flags):
    raise ValueError("unexpected launcher")
matches = 0
for name, meta in json.loads(report.read_text()).items():
    path = probes / (name + ".ndjson")
    if path.parent != probes or hashlib.sha256(path.read_bytes()).hexdigest() != meta["sha256"]:
        raise ValueError(name)
    results = [run([exe, *flags, "--stats", path]) for exe in (control, test)]
    a, b = results
    if a.returncode != b.returncode or a.returncode not in (meta["lean"], 2):
        raise RuntimeError(f"{name}: {a.returncode}, {b.returncode}")
    if re.sub(r" seconds=\S+", "", a.stderr) != re.sub(r" seconds=\S+", "", b.stderr):
        raise RuntimeError(f"{name}: statistics differ")
    matches += 1
if not matches:
    raise ValueError("empty probe report")
print(f"{len(conflicts)} conflicting options rejected; {matches} matching outcomes and statistics")
