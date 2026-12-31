#!/usr/bin/env python3
"""Report the first stopping record in the pinned export for each staged input."""

import argparse
from itertools import islice
import json
from pathlib import Path
import platform
import re
import subprocess


STAGES = ("Init.Prelude", "Init", "Std", "Lean", "mathlib-59eeb892")


def names_at_record(path, number):
    names = {0: ""}
    record = None
    with path.open("rb") as stream:
        for line in islice(stream, number):
            record = json.loads(line)
            if "in" in record:
                component = record.get("str") or record["num"]
                label = component.get("str") if "str" in component else str(component["i"])
                parent = names[component["pre"]]
                names[record["in"]] = f"{parent}.{label}" if parent else label
    if record is None:
        return []
    for key in ("axiom", "def", "thm", "opaque", "quot"):
        if key in record:
            name = record[key]["name"]
            return [names.get(name, str(name))]
    if "inductive" in record:
        return [names.get(item["name"], str(item["name"])) for item in record["inductive"]["types"]]
    return []


def main():
    if platform.system() != "Linux":
        raise SystemExit("Run the staged exports on Linux.")
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("checker", type=Path)
    parser.add_argument("exports", type=Path)
    parser.add_argument("--timeout", type=float, default=30)
    parser.add_argument("--checker-arg", action="append", default=[])
    args = parser.parse_args()
    checker = args.checker.resolve(strict=True)
    outcomes = {}
    for stage in STAGES:
        path = args.exports / f"{stage}.ndjson"
        if not path.is_file():
            outcomes[stage] = {"status": "missing"}
            continue
        try:
            result = subprocess.run([checker, "--stats", *args.checker_arg, path], capture_output=True, text=True,
                                    errors="replace", timeout=args.timeout)
        except subprocess.TimeoutExpired:
            outcomes[stage] = {"status": "timeout"}
            continue
        details = result.stderr.strip()
        outcome = {"exit": result.returncode, "detail": details}
        location = re.match(rf"{re.escape(str(path))}:(\d+): ", details)
        if location:
            number = int(location[1])
            outcome["line"] = number
            try:
                outcome["decls"] = names_at_record(path, number)
            except (ValueError, KeyError):
                outcome["decls"] = []
        outcomes[stage] = outcome
    print(json.dumps(outcomes, ensure_ascii=False, indent=2))
    return int(any(result.get("exit") != 0 for result in outcomes.values()))


if __name__ == "__main__":
    raise SystemExit(main())
