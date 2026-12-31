#!/usr/bin/env python3
"""Summarize one completed Scopecheck run without adding cumulative snapshots."""

import argparse
from collections import Counter
import json
from pathlib import Path
import sys


WORK = ("other", "whnf", "beta", "open", "close", "lift", "batch_substitute",
        "iota", "infer", "defeq", "universe", "universe_compare")


def summarize(lines):
    attempts, failures, recoveries = {}, {}, {}
    final, boundary, work, declarations, phases = {}, {}, {}, {}, {}
    checkpoint = None
    top = {}
    for line in lines:
        kind, _, tail = line.strip().partition(" ")
        fields = dict(item.split("=", 1) for item in tail.split() if "=" in item)
        if kind == "phase_checkpoint":
            boundary = fields
            work = {}
            attempts, failures, recoveries = {}, {}, {}
        elif kind == "checkpoint_work":
            work = {k: int(fields[k]) for k in WORK}
        elif kind == "declaration_profile":
            declarations = fields
        elif kind == "declaration_top":
            top[int(fields["count"])] = {k: float(v) for k, v in fields.items() if k != "count"}
        elif kind == "cpu_seconds":
            phases = fields
        elif kind.startswith("lines="):
            if final:
                raise ValueError("Provide one run per input log")
            final = dict(fields, lines=kind.split("=")[1])
            # --stats prints the full cumulative attempt table after this row.
            checkpoint = attempts, failures, recoveries
            attempts, failures, recoveries = {}, {}, {}
        elif kind in ("check_attempt", "check_attempt_failure", "check_recovery"):
            key = (int(fields["mode_bits"]), int(fields["budget"]), int(fields["cache_ways"]))
            if kind == "check_attempt":
                attempts[key] = fields
            elif kind == "check_attempt_failure":
                failures[key, fields["reason"]] = fields
            else:
                recoveries[key, fields["first_failure"]] = int(fields["accepted"])
    if not (final and final["lines"] == boundary.get("lines") and
            final["declarations"] == boundary.get("declarations") and work and
            declarations and phases and attempts and top):
        raise ValueError("Require --stats --declaration-times --check-attempts "
                         "--progress-work --phase-checkpoint=<last line> and a complete log")
    if checkpoint != (attempts, failures, recoveries):
        raise ValueError("Attempt table differs from final checkpoint, possible truncated log")
    good = sum(float(row["accepted_cpu"]) for row in attempts.values())
    bad = sum(float(row["unsuccessful_cpu"]) for row in attempts.values())
    lost = sum(int(row["held_or_rejected"]) for row in attempts.values())
    reasons, cost = Counter(), Counter()
    for (_, reason), row in failures.items():
        reasons[reason] += int(row["attempts"])
        cost[reason] += float(row["cpu"])
    if sum(reasons.values()) != lost:
        raise ValueError("Failure count does not match attempt totals")

    def mode(key):
        return f"{attempts[key]['mode']}@{key[1]}/ways={key[2]}"

    result = {
        "lines": int(final["lines"]), "declarations": int(final["declarations"]),
        "declaration_checks": int(declarations["count"]),
        "check_cpu": float(declarations["check_cpu"]),
        "phase_cpu": {k: float(v) for k, v in phases.items()},
        "top": top, "work": work, "total_work": sum(work.values()),
        "accepted_attempts": sum(int(row["accepted"]) for row in attempts.values()),
        "failed_attempts": lost, "accepted_cpu": good, "failed_cpu": bad,
        "failed_fraction": bad / (good + bad) if good + bad else None,
        "reasons": {k: dict(attempts=reasons[k], cpu=v) for k, v in cost.most_common()},
        "modes": {mode(k): {field: float(v) if field.endswith("_cpu") else int(v)
                            for field, v in r.items() if field.startswith(("accepted", "unsuccessful"))
                            or field == "held_or_rejected"}
                  for k, r in sorted(attempts.items(), key=lambda item: -float(item[1]["unsuccessful_cpu"]))},
        "recovered": {reason: {mode(k): count for (k, r), count in recoveries.items()
                               if r == reason} for reason in sorted({r for _, r in recoveries})},
    }
    return result


if __name__ == "__main__":
    if sys.platform != "linux":
        raise SystemExit("Run on Linux.")
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("log", type=Path)
    with parser.parse_args().log.open() as stream:
        print(json.dumps(summarize(stream), indent=2))
