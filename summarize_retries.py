#!/usr/bin/env python3
"""Read the final cumulative --stats --check-attempts snapshot of one accepted input."""

import argparse
from collections import Counter
from pathlib import Path
import sys


def snapshot(path):
    # Checkpoints and the final report may contain the same modes. Do not
    # add their counters, or treat an interrupted run as a full measurement.
    summary = None
    modes = {}
    failures = Counter()
    recoveries = Counter()
    for line in path.read_text().splitlines():
        if line.startswith("lines="):
            if summary is not None:
                raise ValueError("multiple runs in the log")
            summary = dict(item.split("=", 1) for item in line.split() if "=" in item)
            continue
        if summary is None or not line.startswith(("check_attempt ", "check_attempt_failure ", "check_recovery ")):
            continue
        tag, *items = line.split()
        fields = dict(item.split("=", 1) for item in items)
        key = tuple(int(fields[name]) for name in ("mode_bits", "budget", "cache_ways"))
        if tag == "check_attempt":
            if key in modes:
                raise ValueError(f"duplicate final mode {key}")
            modes[key] = fields
        elif tag == "check_attempt_failure":
            failures[key] += int(fields["attempts"])
        else:
            recoveries[key, fields["first_failure"]] += int(fields["accepted"])
    if not modes or not failures.keys() <= modes.keys() or any(k not in modes for k, _ in recoveries):
        raise ValueError("missing final --stats --check-attempts snapshot")
    rescued = Counter()
    for (key, _), n in recoveries.items():
        rescued[key] += n
    for key, fields in modes.items():
        if failures[key] != int(fields["held_or_rejected"]) or rescued[key] > int(fields["accepted"]):
            raise ValueError(f"inconsistent attempts for mode {key}")
    return summary, modes, recoveries


def report(path):
    summary, modes, recoveries = snapshot(path)
    successes = sum(int(m["accepted"]) for m in modes.values())
    held = sum(int(m["held_or_rejected"]) for m in modes.values())
    accepted_cpu = sum(float(m["accepted_cpu"]) for m in modes.values())
    failed_cpu = sum(float(m["unsuccessful_cpu"]) for m in modes.values())
    unused = [m for m in modes.values() if not int(m["accepted"])]
    unused_cpu = sum(float(m["unsuccessful_cpu"]) for m in unused)
    print(f"{path} lines={summary['lines']} declarations={summary['declarations']} "
          f"body_checks_accepted={successes} unsuccessful_attempts={held} "
          f"accepted_cpu={accepted_cpu:.3f} unsuccessful_cpu={failed_cpu:.3f} "
          f"zero_accept_modes={len(unused)}/{len(modes)} zero_accept_cpu={unused_cpu:.3f}")
    if recoveries:
        print("first_failure\taccepted\tbudget\tcache_ways\tmode")
        for (key, reason), n in recoveries.most_common():
            print(reason, n, key[1], key[2], modes[key]["mode"], sep="\t")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("logs", type=Path, nargs="+")
    args = parser.parse_args()
    if sys.platform != "linux":
        parser.error("Run the analysis on Linux.")
    for log in args.logs:
        report(log)
