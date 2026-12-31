"""Check Arena bad-prelude literal use, unused literals and a repaired Nat."""

import argparse
from collections import Counter
import json
import os
from pathlib import Path
import platform
import subprocess
import tempfile


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("checker", type=Path)
    parser.add_argument("leanchecker", type=Path)
    parser.add_argument("bad_prelude", type=Path)
    args = parser.parse_args()
    if platform.system() != "Linux":
        parser.error("Run on Linux.")
    wrapper = Path(__file__).resolve().with_name("run-arena.sh")
    env = dict(os.environ, SCOPECHECK_BINARY=str(args.checker.resolve(strict=True)))
    lean = args.leanchecker.resolve(strict=True)
    raw = Counter()

    def verify(path, expected, message=""):
        check = subprocess.run(["sh", wrapper, path], env=env, capture_output=True,
                               timeout=30, text=True)
        if check.returncode != expected or message not in check.stderr:
            raise RuntimeError(f"{path}: {check.returncode} {check.stderr[:300]}")
        direct = subprocess.run([lean, "--from-export", path], capture_output=True, timeout=30)
        # The Arena reference deliberately skips bad-prelude. Record the raw
        # checker outcome separately and require agreement on valid controls.
        if direct.returncode not in ((0, 1) if expected else (0,)):
            raise RuntimeError(f"{path}: Lean {direct.returncode} {direct.stderr[:300]}")
        return direct.returncode

    with tempfile.TemporaryDirectory() as tmp:
        control = Path(tmp) / "control.ndjson"
        for family, count, key, text in (("nat", 8, "natVal", "natural"),
                                         ("str", 2, "strVal", "string")):
            paths = sorted(args.bad_prelude.glob(f"{family}-*-lit.ndjson"))
            if len(paths) != count:
                raise ValueError(f"expected {count} {family} inputs")
            for path in paths:
                records = [json.loads(line) for line in path.read_bytes().splitlines()]
                position, = (i for i, record in enumerate(records) if key in record)
                if records[position + 2]["def"]["value"] != records[position]["ie"]:
                    raise ValueError(f"unexpected literal use in {path}")
                raw[verify(path, 1, text + " literal conflicts")] += 1

                def write(rows):
                    control.write_text("".join(json.dumps(r, separators=(",", ":")) + "\n"
                                               for r in rows))

                # Keep preceding declarations, then also leave the unused
                # literal in the expression table. Neither causes rejection.
                for end in (position, position + 2):
                    write(records[:end])
                    verify(control, 0)
                if path.stem == "nat-wrong-ctor-names-lit":
                    for row, old, new in zip(records[2:4], ("z", "s"), ("zero", "succ")):
                        if row["str"] != {"pre": 1, "str": old}:
                            raise ValueError("unexpected constructor name")
                        row["str"]["str"] = new
                    write(records)
                    verify(control, 0)
    print(f"10 conflicts rejected, 21 controls accepted, raw Lean on conflicts {dict(raw)}")


if __name__ == "__main__":
    main()
