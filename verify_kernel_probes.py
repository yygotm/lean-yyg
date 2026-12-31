#!/usr/bin/env python3
"""Cross-check nested inductives and arithmetic conversion against Lean."""

import argparse
import hashlib
import json
import os
from pathlib import Path
import platform
import subprocess

from verify_conversion import export_names, mutate_theorem


def nested_fixtures(records):
    names = export_names(records)
    owner = names["ScopecheckProbe.Nested"]
    branch = names["ScopecheckProbe.Nested.branch"]
    axiom = names["ScopecheckProbe.negativeDomain"]
    changed_type = next(row["axiom"]["type"] for row in records if row.get("axiom", {}).get("name") == axiom)
    group = next(row["inductive"] for row in records
                 if any(item["name"] == owner for item in row.get("inductive", {}).get("types", [])))
    valid = [row for row in records if row.get("axiom", {}).get("name") != axiom]
    # Move the block after the expression records of the replacement type.
    dependencies = [row for row in valid if row.get("inductive") is not group]
    ctors = [dict(ctor, type=changed_type) if ctor["name"] == branch else ctor for ctor in group["ctors"]]
    recursors = [dict(rec, rules=[dict(rule, rhs=changed_type) if rule["ctor"] == branch else rule
                                  for rule in rec["rules"]]) for rec in group["recs"]]
    return {
        "nested-valid": (valid, 0, ""),
        "nested-negative-domain": ([*dependencies, {"inductive": dict(group, ctors=ctors)}], 1,
                                   "recursive occurrence in a field domain"),
        "nested-wrong-rule": ([*dependencies, {"inductive": dict(group, recs=recursors)}], 1,
                              "recursor rule differs from derived computation"),
    }


def change_dependent_argument(records):
    """Apply the function at b while keeping the argument of type family a."""
    names = export_names(records)
    expressions = {row["ie"]: row for row in records if "ie" in row}
    target = records[-1]["def"]
    assert target["name"] == names["ScopecheckProbe.applyDependentTail"]
    binders = []
    cursor = target["value"]
    while "lam" in expressions[cursor]:
        binder = expressions[cursor]["lam"]
        binders.append(binder)
        cursor = binder["body"]
    arguments = []
    while "app" in expressions[cursor]:
        app = expressions[cursor]["app"]
        arguments.append(app["arg"])
        cursor = app["fn"]
    arguments.reverse()
    assert len(binders) == 5 and len(arguments) == 4
    assert expressions[cursor]["const"]["name"] == names["ScopecheckProbe.useDependentTail"]
    assert expressions[arguments[2]]["bvar"] == 2

    changed = [*records[:-1]]
    next_id = max(expressions) + 1
    changed.append({"ie": next_id, "bvar": 1})
    arguments[2] = next_id
    for argument in arguments:
        next_id += 1
        changed.append({"ie": next_id, "app": {"fn": cursor, "arg": argument}})
        cursor = next_id
    for binder in reversed(binders):
        next_id += 1
        changed.append({"ie": next_id, "lam": dict(binder, body=cursor)})
        cursor = next_id
    return [*changed, {"def": dict(target, value=cursor)}]


def main():
    if platform.system() != "Linux":
        raise SystemExit("Run the checker probes on Linux.")
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("checker", type=Path)
    parser.add_argument("lean_bin", type=Path)
    parser.add_argument("mathlib", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("--checker-arg", action="append", default=[])
    args = parser.parse_args()
    checker = args.checker.resolve(strict=True)
    lean = args.lean_bin.resolve(strict=True)
    mathlib = args.mathlib.resolve(strict=True)
    output = args.output.resolve()
    output.mkdir(parents=True, exist_ok=True)
    sources = Path(__file__).resolve().parent
    env = os.environ.copy()
    env["PATH"] = os.pathsep.join((str(lean), env["PATH"]))
    env["LEAN_PATH"] = str(output)
    env["LEAN_NUM_THREADS"] = "1"

    def run(command, cwd=output):
        return subprocess.run(command, cwd=cwd, env=env, capture_output=True, timeout=120, check=False)

    def build(module, in_mathlib=False):
        path = output / (module + ".lean")
        path.write_bytes((sources / path.name).read_bytes())
        command = ["lean", "-j", "1", f"--root={output}", "-o", path.with_suffix(".olean"), path]
        result = run(["lake", "env", *command], mathlib) if in_mathlib else run(command)
        if result.returncode:
            raise SystemExit(result.stdout.decode(errors="replace") + result.stderr.decode(errors="replace"))

    def export(module, *declarations, in_mathlib=False):
        command = ["leanexport", module, "--", *("ScopecheckProbe." + name for name in declarations)]
        result = run(["lake", "env", *command], mathlib) if in_mathlib else run(command)
        if result.returncode:
            raise SystemExit(result.stdout.decode(errors="replace") + result.stderr.decode(errors="replace"))
        return [json.loads(line) for line in result.stdout.splitlines()]

    build("NestedConversionProbes")
    fixtures = nested_fixtures(export("NestedConversionProbes", "Nested", "negativeDomain"))
    fixtures["transitive-nested"] = (export("NestedConversionProbes", "TransitiveNested"), 0, "")
    for case, family, invalid in (
        ("telescope-alias", "AliasFamily", "aliasWrongConstructor"),
        ("erased-parameter", "ErasedUniform", "erasedWrongParameter"),
    ):
        records = export("NestedConversionProbes", family, invalid)
        names = export_names(records)
        owner = names["ScopecheckProbe." + family]
        invalid_ctor = names["ScopecheckProbe." + invalid]
        invalid_type = next(row["axiom"]["type"] for row in records if row.get("axiom", {}).get("name") == invalid_ctor)
        group = next(row["inductive"] for row in records
                     if any(item["name"] == owner for item in row.get("inductive", {}).get("types", [])))
        valid = [row for row in records if row.get("axiom", {}).get("name") != invalid_ctor]
        dependencies = [row for row in valid if row.get("inductive") is not group]
        changed = dict(group, ctors=[dict(group["ctors"][0], type=invalid_type)])
        fixtures[case + "-valid"] = (valid, 0, "")
        fixtures[case + "-wrong-constructor"] = ([*dependencies, {"inductive": changed}], 1,
                                                  "nonuniform inductive parameter in constructor type")
    build("RealConversionProbes", in_mathlib=True)
    build("IntegerConversionProbes")
    fixtures["natOffsetHuge-valid"] = (export("IntegerConversionProbes", "natOffsetHugeValid"), 0, "")
    build("LiteralProjectionProbes")
    build("UniverseLevelProbes")
    dependent = export("UniverseLevelProbes", "applyDependentTail")
    fixtures["dependent-telescope-valid"] = (dependent, 0, "")
    fixtures["dependent-telescope-changed"] = (change_dependent_argument(dependent), 1, "")
    for case in ("wideGuard", "wideOffset", "affineLevels"):
        records = export("UniverseLevelProbes", case + "Valid", case + "Changed")
        names = export_names(records)
        definition = names["ScopecheckProbe." + case + "Valid"]
        axiom = names["ScopecheckProbe." + case + "Changed"]
        original = next(row["def"] for row in records if row.get("def", {}).get("name") == definition)
        changed = next(row["axiom"] for row in records if row.get("axiom", {}).get("name") == axiom)
        valid_rows = [row for row in records if row.get("axiom", {}).get("name") != axiom]
        shared = [row for row in valid_rows if row.get("def", {}).get("name") != definition]
        fixtures[case + "-valid"] = (valid_rows, 0, "")
        fixtures[case + "-changed"] = ([*shared, {"def": dict(original, type=changed["type"],
                                                                levelParams=changed["levelParams"])}], 1, "")
    group_records = export("UniverseLevelProbes", "compilerGroupAlias")
    group_names = export_names(group_records)
    alias_id = group_names["ScopecheckProbe.compilerGroupAlias"]
    base_id = group_names["ScopecheckProbe.compilerGroupBase"]
    alias = next(row["def"] for row in group_records if row.get("def", {}).get("name") == alias_id)
    prefix = [row for row in group_records if row.get("def", {}).get("name") != alias_id]
    renamed = dict(alias, all=[base_id])
    fixtures["compilerGroup-valid"] = ([*prefix, {"def": renamed}], 0, "")
    fixtures["compilerGroup-changed"] = ([*prefix, {"def": dict(renamed, value=alias["type"])}], 1, "")
    unknown_name = max(group_names.values()) + 1
    fixtures["compilerGroup-undefined-name"] = ([*prefix, {"def": dict(renamed, all=[unknown_name])}], 1, "")
    fixtures["constructor-proof-irrelevance"] = (export("NestedConversionProbes", "differentProofConstructors"), 0, "")
    for case, module, valid, in_mathlib in (
        ("addPow", "RealConversionProbes", "addPowValid", True),
        ("instance", "RealConversionProbes", "instanceValid", True),
        ("iteration", "RealConversionProbes", "iterationValid", True),
        ("int32Bound", "IntegerConversionProbes", "int32Bound", False),
        ("uintBound", "IntegerConversionProbes", "uintBound", False),
        ("natOffset", "IntegerConversionProbes", "natOffsetValid", False),
        ("natShiftHuge", "IntegerConversionProbes", "natShiftHugeValid", False),
        ("natMulStep", "IntegerConversionProbes", "natMulStepValid", False),
        ("natSubStep", "IntegerConversionProbes", "natSubStepValid", False),
        ("pairRoseEta", "NestedConversionProbes", "pairRoseEtaValid", False),
        ("directRecursor", "NestedConversionProbes", "directRecursorValid", False),
        ("constructorTag", "NestedConversionProbes", "constructorTagValid", False),
        ("emptyBytes", "LiteralProjectionProbes", "emptyBytesValid", False),
        ("utf8Bytes", "LiteralProjectionProbes", "utf8BytesValid", False),
        ("tagged", "UniverseLevelProbes", "taggedValid", False),
    ):
        changed = case + "Changed"
        records = export(module, valid, changed, in_mathlib=in_mathlib)
        axiom = export_names(records)["ScopecheckProbe." + changed]
        fixtures[case + "-valid"] = ([row for row in records if row.get("axiom", {}).get("name") != axiom], 0, "")
        reason = ("disjoint constructors in equality types"
                  if case == "constructorTag" and "--reject-disjoint-constructors" in args.checker_arg else "")
        fixtures[case + "-changed"] = (mutate_theorem(records, "ScopecheckProbe." + valid,
                                                      "ScopecheckProbe." + changed), 1, reason)

    results = {}
    passed = True
    for case, (records, expected, reason) in fixtures.items():
        path = output / (case + ".ndjson")
        data = "".join(json.dumps(row, separators=(",", ":")) + "\n" for row in records).encode()
        path.write_bytes(data)
        digest = hashlib.sha256(data).hexdigest()
        try:
            reference = run([lean / "leanchecker", "--from-export", path])
            actual = run([checker, *args.checker_arg, path])
        except subprocess.TimeoutExpired as failure:
            results[case] = {"sha256": digest, "timeout": str(Path(failure.cmd[0]).name)}
            passed = False
            continue
        detail = actual.stderr.decode(errors="replace").strip()
        allowed = (1, 2) if expected else (0,)
        passed &= reference.returncode == expected and actual.returncode in allowed and reason in detail
        results[case] = {"sha256": digest, "lean": reference.returncode,
                         "scopecheck": actual.returncode, "detail": detail}
    print(json.dumps(results, indent=2))
    return int(not passed)


if __name__ == "__main__":
    raise SystemExit(main())
