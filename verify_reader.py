#!/usr/bin/env python3
"""Linux differential tests for the specialized NDJSON reader."""
import argparse
from collections import Counter
import json
from pathlib import Path
import platform
import re
import subprocess
import tempfile

from bench_fragment import generate


def cases(path):
    generate(path, True)
    shared = path.read_bytes()
    yield "typed", shared, 0, 3000
    # An unresolved conversion is a decline in the bare checker.
    yield "wrong type", shared.replace(b'"value":31', b'"value":4', 1), 2, 0
    # Split an application across a 256 KiB input block, omit the last newline.
    start = shared.index(b'{"app"')
    yield "split", b" " * (262144 - start - 16) + shared.rstrip(), 0, 3000
    prefix = shared[:start]
    for info in ["default", "implicit", "strictImplicit", "instImplicit"]:
        for op in ["lam", "forallE"]:
            node = {op: dict(name=4, type=1, body=6, binderInfo=info), "ie": 7}
            canonical = json.dumps(node, separators=(",", ":"), sort_keys=True).encode()
            yield op + info, prefix + canonical, 0, 11
            yield op + " spaces", prefix + json.dumps(node).encode(), 0, 10
            yield op + " info", prefix + canonical.replace(info.encode(), b"invalid"), 1, 0
            yield op + " body", prefix + canonical.replace(b'"body":6', b'"body":7'), 1, 0
    for count in (0, 1, 8, 9):
        levels = b",".join([b"1"] * count)
        yield f"levels {count}", prefix + b'{"const":{"name":1,"us":[' + levels + b']},"ie":7}', 0, 10
    for name in (b'label', b'X\\"Y', b'\\u0394', '自然'.encode(), b''):
        yield "string", prefix + b'{"in":5,"str":{"pre":1,"str":"' + name + b'"}}', 0, 10
    for digits in [b"0", b"4294967296", b"9" * 40] + [b"1234567890"[:i] for i in range(1, 11)]:
        yield "numeric", prefix + b'{"in":5,"num":{"i":' + digits + b',"pre":1}}', 0, 10
    for number in [b"00", b"01", b"1.0", b"1e2", b"-1", b"true", b"", b"1\xff", b"1\x00"]:
        yield "bad number", prefix + b'{"app":{"arg":' + number + b',"fn":5},"ie":7}', 1, 0
    for bad in [
        b'{"app":{"arg":7,"fn":5},"ie":7}', b'{"app":{"arg":6,"fn":5},"ie":6}',
        b'{"app":{"arg":6,"arg":6,"fn":5},"ie":7}', b'{"app":{"arg":6,"fn":5},"ie":7}x',
        b'{"const":{"name":5,"us":[]},"ie":7}', b'{"const":{"name":1,"us":[2]},"ie":7}',
        b'{"const":{"name":1,"us":[1,]},"ie":7}', b'{"in":5,"num":{"i":1,"pre":5}}',
        b'{"in":5,"str":{"pre":0,"str":"\xff"}}', b'{"in":5,"str":{"pre":0,"str":"\x01"}}',
    ]:
        yield "bad record", prefix + bad, 1, 0
    yield "gap", prefix + b'{"app":{"arg":6,"fn":5},"ie":8}', 2, 0
    yield "overflow", prefix + b'{"app":{"arg":4294967296,"fn":5},"ie":7}', None, 0


def main():
    if platform.system() != "Linux":
        raise SystemExit("Run on Linux.")
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("binary", type=Path)
    binary = parser.parse_args().binary.resolve(strict=True)
    counts = Counter()
    with tempfile.TemporaryDirectory() as directory:
        path = Path(directory) / "reader.ndjson"
        for name, data, expected, minimum in cases(path):
            path.write_bytes(data)
            def run(*flags):
                return subprocess.run([binary, "--stats", *flags, path], timeout=10, capture_output=True)
            generic = run("--generic-json")
            fast = run()
            status = fast.returncode
            allowed = (1, 2) if expected is None else (expected,)
            if status != generic.returncode or status not in allowed:
                raise SystemExit(f"{name} generic={generic.returncode} fast={status} {fast.stderr[:160]!r}")
            if status == 0:
                hits = re.search(rb"fast_records=(\d+)", fast.stderr)
                if not hits or int(hits[1]) < minimum or b"fast_records=0 " not in generic.stderr:
                    raise SystemExit(f"{name} missing coverage {fast.stderr[:160]!r}")
            counts[status] += 1
    print(f"matched={sum(counts.values())} accepted={counts[0]} rejected={counts[1]} held={counts[2]}")


if __name__ == "__main__":
    main()
