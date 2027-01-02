"""Force reuse, then mutate an input dependency. Requires Linux and leanchecker."""
import json
import re
import subprocess
import sys
import tempfile
from pathlib import Path

if sys.platform != "linux":
    raise SystemExit("Linux only")

wrapper, base, exp, lean, sample = [Path(p).resolve(strict=True) for p in sys.argv[1:]]
flags = wrapper.read_text().split('exec "$checker" ', 1)[1].replace("\\\n", " ").split('"$input"', 1)[0].split()
if not flags or not all(f.startswith("--") for f in flags):
    raise ValueError("launcher")
with sample.open() as src:
    meta = json.loads(src.readline())


def build(width, shape, bad):
    rows = [meta]
    for i, name in enumerate(["u", "cid", "first", "second", "arg", "v"], 1):
        rows.append({"in": i, "str": {"pre": 0, "str": name}})
    rows.extend([{"il": 1, "param": 1}, {"il": 2, "succ": 0}, {"il": 3, "param": 6}])
    ids = {}

    def e(op, a):
        key = json.dumps([op, a])
        if key not in ids:
            ids[key] = len(ids)
            rows.append({"ie": ids[key], op: a})
        return ids[key]

    def wrap(op, ds, body):
        for t in reversed(ds):
            body = e(op, dict(binderInfo="default", body=body, name=5, type=t))
        return body

    def define(i, params, ds, ty, val):
        t = wrap("forallE", ds, ty)
        v = wrap("lam", ds, val)
        rows.append({"def": dict(all=[i], hints={"regular": i}, levelParams=params,
                                 name=i, safety="safe", type=t, value=v)})

    def apply(x, y):
        return e("app", {"arg": y, "fn": x})

    def cid(u, t, x):
        return apply(apply(e("const", {"name": 2, "us": [u]}), t), x)

    b = lambda index: e("bvar", index)
    prop, typ = e("sort", 0), e("sort", 2)
    define(2, [1], [e("sort", 1), b(0)], b(1), b(0))
    for i in [3, 4]:
        # Reuse literally the same expression IDs. Only the enclosing context changes.
        change = bad and i == 4
        if shape == "universe":
            ds = [e("sort", 1), b(0)]
            t = cid(1, b(1), b(0))
            define(i, [1, 6], ds, b(1), cid(3, b(1), b(0)) if change else t)
            continue
        ds = [typ if change else prop] + [prop] * (width - 2) + [prop if i == 3 else typ]
        source = b(width - 1)
        if shape == "pi":
            source = wrap("forallE", [source], b(width))
        if shape == "shadow":
            source = wrap("forallE", [prop], b(width))
        if shape == "twice":
            source = cid(2, prop, cid(2, prop, source))
        define(i, [], ds, prop, cid(2, prop, source))
    return rows


def check(path, cmd):
    p = subprocess.run([*cmd, path], timeout=15, capture_output=True)
    if p.returncode not in [0, 1, 2] or b"context-disagreement" in p.stderr:
        raise ValueError((path, p.returncode, p.stderr[-500:]))
    return p.returncode, p.stderr


with tempfile.TemporaryDirectory() as tmp:
    for shape, n in [("base", 2), ("pi", 4), ("shadow", 7), ("twice", 3),
                     ("base", 32), ("base", 33), ("universe", 2)]:
        for bad in (False, True):
            path = Path(tmp) / f"{shape}-{n}-{int(bad)}.ndjson"
            path.write_text("".join(json.dumps(r, separators=(",", ":")) + "\n"
                                    for r in build(n, shape, bad)))
            ref, msg = check(path, [lean, "--from-export"])
            old, _ = check(path, [base, *flags])
            new, _ = check(path, [exp, "--context=fast", *flags])
            both, stats = check(path, [exp, "--context=both", *flags])
            print(path.name, "Lean", ref, "ayu", old, "new", new, flush=True)
            if ref != int(bad) or old != new or old != both or old not in (ref, 2):
                raise ValueError((msg[-400:], stats[-400:]))
            if not bad:
                row = re.search(rb"^context proved .*", stats, re.M)
                if not row:
                    raise ValueError(stats[:500])
                a = {k: int(v) for k, v in re.findall(r"(\w+)=(\d+)", row[0].decode())}
                print("solved", a["n"], "cross", a["cross"], "different", a["different"])
                if new or a["n"] != 3 or (shape != "universe" and n <= 32 and not a["different"]) or (n > 32 and a["different"]):
                    raise ValueError(a)
