"""Compare both checker builds on independent exports and test fixed options."""

import argparse
from collections import Counter
import hashlib
import json
import os
from pathlib import Path
import platform
import subprocess


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("diagnostic", type=Path)
    parser.add_argument("fixed", type=Path)
    parser.add_argument("probes", type=Path)
    parser.add_argument("report", type=Path)
    args = parser.parse_args()
    if platform.system() != "Linux":
        parser.error("Run on Linux.")
    wrapper = Path(__file__).resolve().with_name("run-arena.sh")
    binaries = (args.diagnostic.resolve(strict=True), args.fixed.resolve(strict=True))
    manifest = json.loads(args.report.read_text())
    if not manifest:
        raise ValueError("empty probe report")

    def run(cmd, **kwargs):
        return subprocess.run(cmd, text=True, capture_output=True, timeout=120, **kwargs)

    conflicts = [
        "--uncached", "--full-walk", "--no-open-cache", "--no-conversion-cache",
        "--no-universe-cache", "--structural-spine-levels", "--no-native-nat",
        "--no-wide-retry", "--no-beta-retry", "--no-eta-proof-field-retry",
        "--no-recursive-proof-retry", "--no-intern-temporary", "--diagnose-line=1",
        "--progress-work", "--open-lengths", "--search-stats", "--phase-times",
        "--diagnose-on-decline", "--batch-visit-stats", "--no-share-universes",
    ]
    for option in conflicts:
        # A later compatible setting must not hide a conflicting one.
        result = run([binaries[1], option, "--share-universes", "unused.ndjson"])
        if result.returncode != 3 or not result.stderr.startswith(option + ": option unavailable"):
            raise RuntimeError(f"expected an explicit conflict for {option}: {result.stderr[:300]}")

    statuses = Counter()
    for name, meta in manifest.items():
        path = args.probes / (name + ".ndjson")
        if path.parent != args.probes or hashlib.sha256(path.read_bytes()).hexdigest() != meta["sha256"]:
            raise ValueError(f"unexpected probe {name}")
        codes = []
        for binary in binaries:
            result = run(["sh", wrapper, path], env=dict(os.environ, SCOPECHECK_BINARY=str(binary)))
            if result.returncode not in (meta["lean"], 2):
                raise RuntimeError(f"{binary} {name}: {result.returncode} {result.stderr[:300]}")
            codes.append(result.returncode)
        if codes[0] != codes[1]:
            raise RuntimeError(f"{name}: inconsistent exit codes {codes}")
        statuses[codes[0]] += 1
    print(f"{len(conflicts)} conflicts rejected, {len(manifest)} matching probes: {dict(statuses)}")


if __name__ == "__main__":
    main()
