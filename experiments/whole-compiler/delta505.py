"""Check two additional exports and their well-typed prefixes. No training."""
import hashlib
from pathlib import Path
import subprocess
import sys
import tempfile

if sys.platform != "linux":
    raise SystemExit("Linux only")
tests, lean, wrapper, *checkers = [Path(x).resolve(strict=True) for x in sys.argv[1:]]
flags = wrapper.read_text().split('exec "$checker" ',1)[1].replace("\\\n"," ").split('"$input"',1)[0].split()
if not checkers or not flags or not all(x.startswith("--") for x in flags):
    raise ValueError("expected input directory, leanchecker, launcher and checker(s)")

def check(path, oracle):
    ref = subprocess.run([lean, "--from-export",path],capture_output=True,timeout=30)
    marker = b"Lean default kernel " + (b"rejects" if oracle else b"accepts")
    if ref.returncode != oracle or marker not in ref.stdout+ref.stderr:
        raise RuntimeError((path,ref.returncode,ref.stderr[:160]))
    row = [path.name,ref.returncode]
    for binary in checkers:
        proc = subprocess.run([binary,*flags,path],capture_output=True,timeout=30)
        row.append(proc.returncode)
        if proc.returncode not in ((1,2) if oracle else (0,)):
            raise RuntimeError((path,binary,proc.returncode,proc.stderr[:160]))
    print(*row,sep="\t")

with tempfile.TemporaryDirectory() as temp:
    for name,lines,digest in [
        ("forged-list-utf8encode-false",521,"9b01f931ead7eb7a3a7db6442c1960cb0f0f0b07cffc20cf2b91e74ad221e982"),
        ("let-slot-retry",32,"04541933b054a695876291e812e30e75f63d9e4e0efd8a43da2d123ec21d2b9d")
    ]:
        file = tests/(name+".ndjson")
        data = file.read_bytes()
        if hashlib.sha256(data).hexdigest()!=digest:
            raise ValueError(name)
        prefix = Path(temp)/(name+".prefix.ndjson")
        prefix.write_bytes(b"".join(data.splitlines(keepends=True)[:lines]))
        check(prefix,0)
        check(file,1)
