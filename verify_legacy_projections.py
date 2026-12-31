#!/usr/bin/env python3
"""Compare legacy constructor projections with the Lean 4.36 kernel."""

import argparse
import hashlib
import json
import os
from pathlib import Path
import platform
import subprocess

from verify_conversion import export_names


def replace_body(records, family, field):
    expressions = {row["ie"]: row for row in records if "ie" in row}
    definition = records[-1]["def"]
    cursor = definition["value"]
    binders = []
    while "lam" in expressions[cursor]:
        binder = expressions[cursor]["lam"]
        binders.append(binder)
        cursor = binder["body"]
    if not binders:
        raise ValueError("the fixture is missing its projected argument")

    first = max(expressions) + 1
    projection = {"idx": field, "struct": first, "typeName": export_names(records)[family]}
    changed = [*records[:-1], {"ie": first, "bvar": 0}, {"ie": first + 1, "proj": projection}]
    cursor = first + 1
    for binder in reversed(binders):
        changed.append({"ie": cursor + 1, "lam": dict(binder, body=cursor)})
        cursor += 1
    return [*changed, {"def": dict(definition, value=cursor)}]


def main():
    if platform.system() != "Linux":
        raise SystemExit("Run the checker probes on Linux.")
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("checker", type=Path)
    parser.add_argument("lean_bin", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("--checker-arg", action="append", default=[])
    args = parser.parse_args()
    checker = args.checker.resolve(strict=True)
    lean = args.lean_bin.resolve(strict=True)
    output = args.output.resolve()
    output.mkdir(parents=True, exist_ok=True)
    environment = dict(os.environ, LEAN_PATH=str(output), LEAN_NUM_THREADS="1")
    environment["PATH"] = os.pathsep.join((str(lean), environment["PATH"]))

    def run(*command, required=False):
        return subprocess.run(command, cwd=output, env=environment, capture_output=True,
                              timeout=60, check=required)

    module = "LegacyProjectionProbes"
    source = output / (module + ".lean")
    source.write_bytes(Path(__file__).with_name(source.name).read_bytes())
    run(lean / "lean", "-j", "1", f"--root={output}", "-o", source.with_suffix(".olean"), source, required=True)

    namespace = "ScopecheckLegacyProjection."
    cases = (
        ("proofField", "Exists", 1, 0),
        ("invalidDataField", "Exists", 0, 1),
        ("invalidDependentProofField", "Exists", 1, 1),
        ("indexedField", namespace + "Indexed", 1, 0),
    )
    results = {}
    passed = True
    for name, family, field, expected in cases:
        exported = run(lean / "leanexport", module, "--", namespace + name, required=True)
        records = [json.loads(line) for line in exported.stdout.splitlines()]
        header = records[0]["meta"]
        if header["format"]["version"] != "3.1.0" or header["lean"]["version"] != "4.36.0":
            raise SystemExit("Use the pinned Lean 4.36.0 / lean4export 3.1.0 toolchain.")
        data = "".join(json.dumps(row, separators=(",", ":")) + "\n"
                       for row in replace_body(records, family, field)).encode()
        path = output / (name + ".ndjson")
        path.write_bytes(data)
        reference = run(lean / "leanchecker", "--silent", "--from-export", path)
        scopecheck = run(checker, "--legacy-inductives", *args.checker_arg, path)
        detail = scopecheck.stderr.decode(errors="replace").strip()
        passed &= reference.returncode == scopecheck.returncode == expected
        if expected == 1:
            passed &= "projection extracts data from a proof" in detail
        results[name] = {"sha256": hashlib.sha256(data).hexdigest(), "lean": reference.returncode,
                         "scopecheck": scopecheck.returncode, "detail": detail}
    print(json.dumps(results, indent=2))
    return int(not passed)


if __name__ == "__main__":
    raise SystemExit(main())
