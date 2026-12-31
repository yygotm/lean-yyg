#!/usr/bin/env python3
"""Exercise an extracted Lean Kernel Arena good/ and bad/ corpus."""

import argparse
from collections import Counter
import json
from pathlib import Path
import platform
import subprocess
import time


def main():
    if platform.system() != "Linux":
        raise SystemExit("Run the checker corpus on Linux.")
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("binary", type=Path)
    parser.add_argument("corpus", type=Path)
    parser.add_argument("--group", default="*", help="Top-level Arena test group glob")
    parser.add_argument("--timeout", type=float, default=0.5, help="Seconds allowed per file")
    parser.add_argument("--checker-arg", action="append", default=[], help="Pass one option to the checker")
    parser.add_argument("--filewise", action="store_true", help="Include each input's exit status and reason")
    args = parser.parse_args()
    binary = str(args.binary.resolve(strict=True))
    counts = {}
    mismatches = []
    declines = {}
    file_results = {}
    start = time.monotonic()
    for label, expected in (("good", 0), ("bad", 1)):
        outcomes = {"expected": 0, "wrong": 0, "declined": 0, "error": 0, "timeout": 0}
        reasons = Counter()
        files = sorted((args.corpus / label).glob(f"{args.group}/**/*.ndjson"))
        if args.group == "*":
            files.extend(sorted((args.corpus / label).glob("*.ndjson")))
        if not files:
            raise SystemExit(f"No {label} files found in {args.corpus} for {args.group}.")
        for path in files:
            name = str(path.relative_to(args.corpus))
            try:
                result = subprocess.run([binary, *args.checker_arg, str(path)], capture_output=True,
                                        timeout=args.timeout)
            except subprocess.TimeoutExpired:
                outcomes["timeout"] += 1
                if args.filewise:
                    file_results[name] = {"status": 124, "reason": "timeout"}
                continue
            code = result.returncode
            detail = result.stderr.decode("utf-8", errors="replace").strip()
            reason = detail.partition(": ")[2] or detail
            if args.filewise:
                file_results[name] = {"status": code, "reason": reason}
            if code == expected:
                outcomes["expected"] += 1
            elif code == 2:
                outcomes["declined"] += 1
                reasons[reason] += 1
            else:
                category = "wrong" if code in (0, 1) else "error"
                outcomes[category] += 1
                mismatches.append({
                    "file": name,
                    "exit": code,
                    "detail": detail,
                })
        counts[label] = outcomes
        declines[label] = dict(reasons.most_common())
    report = {
        "seconds": round(time.monotonic() - start, 3),
        "counts": counts,
        "decline_reasons": declines,
        "mismatches": mismatches,
    }
    if args.filewise:
        report["files"] = file_results
    print(json.dumps(report, indent=2))
    return int(any(group["wrong"] or group["error"] or group["timeout"] for group in counts.values()))


if __name__ == "__main__":
    raise SystemExit(main())
