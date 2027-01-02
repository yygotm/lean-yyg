"""Differential tests for the experimental core, including fresh negative pairs."""
import hashlib
import json
import re
import subprocess
import sys
import tempfile
from collections import Counter
from pathlib import Path

if sys.platform != "linux":
    raise SystemExit("Linux only")

launcher, base, exp, lean, fixtures, report = [Path(p).resolve(strict=True) for p in sys.argv[1:]]
flags = launcher.read_text().split('exec "$checker" ', 1)[1].replace("\\\n", " ").split('"$input"', 1)[0].split()
if not flags or any(not x.startswith("--") for x in flags):
    raise ValueError("expected the original ayu-fixed launcher")


def run(path, *cmd):
    p = subprocess.run([*cmd, path], capture_output=True, timeout=180)
    if p.returncode not in (0, 1, 2) or b"context-disagreement" in p.stderr:
        raise RuntimeError((path, p.returncode, p.stderr[-500:]))
    return p.returncode, p.stderr


def compare(path, oracle, direct=False):
    old, _ = run(path, base, *flags)
    fast, _ = run(path, exp, "--context=fast", *flags)
    both, log = run(path, exp, "--context=both", *flags)
    if old != fast or both != old or fast not in (oracle, 2):
        raise ValueError((path, oracle, old, fast, both))
    if direct and oracle == 0:
        solved = re.search(rb"context proved n=(\d+)", log)
        if not solved or int(solved[1]) != 2 or fast != 0:
            raise ValueError((path, log[-1800:]))
    return fast


def sample(meta, kind, bad):
    # cid.{u} : (A : Sort u) -> A -> A := fun A x => x
    rows = [meta]
    for i, s in enumerate(["u", "cid", "witness", "a"], 1):
        rows.append({"in": i, "str": {"pre": 0, "str": s}})
    rows.extend([{"il": 1, "param": 1}, {"il": 2, "succ": 0}])
    ids = {}

    def expr(op, value):
        key = json.dumps([op, value], sort_keys=True)
        if key not in ids:
            ids[key] = len(ids)
            rows.append({"ie": ids[key], op: value})
        return ids[key]

    def wrap(op, ds, body):
        for dom in reversed(ds):
            body = expr(op, dict(name=4, binderInfo="default", type=dom, body=body))
        return body

    def apply(u, a, b):
        head = expr("const", {"name": 2, "us": [u]})
        return expr("app", {"fn": expr("app", {"fn": head, "arg": a}), "arg": b})

    def define(name, params, ds, result, value):
        t = wrap("forallE", ds, result)
        v = wrap("lam", ds, value)
        rows.append({"def": dict(name=name, levelParams=params, type=t, value=v,
                                 hints={"regular": name}, safety="safe", all=[name])})

    b0, b1, b2, b3 = [expr("bvar", i) for i in range(4)]
    define(2, [1], [expr("sort", 1), b0], b1, b0)
    prop = expr("sort", 0)
    # fun (P Q : Prop) (p : P) (q : Q) => ...
    ds = [prop, prop, b1, b1]
    if kind == "binder":
        define(3, [], ds, b3, b0 if bad else b1)
    elif kind == "universe":
        define(3, [], ds, b3, apply(2 if bad else 0, b3, b1))
    elif kind == "convert":
        # Expected type reduces by delta and beta. The negative returns
        # a proof of P where the expected type instead reduces to Q.
        define(3, [], ds, apply(2, prop, b2 if bad else b3), apply(0, b3, b1))
    elif kind == "nested":
        # Reuse the very same expression ID under a different binder depth.
        define(3, [], ds, b3, apply(0, b3, apply(0, b2 if bad else b3, b1)))
    return rows


manifest = json.loads(report.read_text())
with (fixtures / "dependent-telescope-valid.ndjson").open() as f:
    meta = json.loads(f.readline())
with tempfile.TemporaryDirectory() as temp:
    for kind in ("binder", "universe", "convert", "nested"):
        for bad in (False, True):
            rows = sample(meta, kind, bad)
            path = Path(temp) / f"{kind}-{int(bad)}.ndjson"
            path.write_text("".join(json.dumps(r, separators=(",", ":")) + "\n" for r in rows))
            ref, detail = run(path, lean, "--from-export")
            if ref != int(bad):
                raise ValueError((path.name, ref, detail[-500:]))
            print(path.name, "Lean", ref, "ayu", compare(path, ref, True), flush=True)

counts = Counter()
for name, case in manifest.items():
    path = fixtures / (name + ".ndjson")
    if path.parent != fixtures or hashlib.sha256(path.read_bytes()).hexdigest() != case["sha256"]:
        raise ValueError(name)
    counts[case["lean"], compare(path, case["lean"])] += 1
print("Training probes (Lean, combined)", counts)
