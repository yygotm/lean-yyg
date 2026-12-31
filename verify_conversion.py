#!/usr/bin/env python3
"""Cross-check substitution, dependent conversion and proof-aware K reduction."""

import argparse
import json
import os
from pathlib import Path
import platform
import re
import subprocess


SOURCE = """
universe u v

def capturedLeft (α : Type u) (x : α) : (α → α) × α :=
  (fun _ => x, x)
def capturedRight (α : Type u) (x : α) : (α → α) × α :=
  (fun _ => x, x)
theorem captureValid (α : Type u) (x _y : α) : capturedLeft α x = capturedRight α x := rfl
axiom captureChanged (α : Type u) (x y : α) : capturedLeft α x = capturedRight α y

def universeLeft (α : Type u) (β : Type v) : Type (max u v) := α × β
def universeRight (α : Type u) (β : Type v) : Type (max u v) := α × β
theorem universeValid (α : Type u) (β : Type v) : universeLeft α β = universeRight α β := rfl
axiom universeChanged (α : Type u) (β : Type v) : universeLeft α β = universeRight β α

structure Witness (α : Type u) where
  anchor : α
  choose : α → α
  verifies : choose anchor = anchor

def dependentLeft (α : Type u) (x : α) : Witness α := ⟨x, fun _ => x, rfl⟩
def dependentRight (α : Type u) (x : α) : Witness α := ⟨x, fun _ => x, rfl⟩
def dependentAlternative (α : Type u) (x : α) : Witness α := ⟨x, fun t => t, rfl⟩
theorem dependentValid (α : Type u) (x : α) : dependentLeft α x = dependentRight α x := rfl
axiom dependentChanged (α : Type u) (x : α) : dependentLeft α x = dependentAlternative α x

def transportNat (α : Type u) (p : α → Prop) (x y : α) (px : p x) (py : p y)
    (h : (⟨x, px⟩ : Subtype p) = ⟨y, py⟩) : Nat :=
  Eq.rec (motive := fun _ _ => Nat) 0 h

theorem sameKValid (α : Type u) (p : α → Prop) (x : α) (px qx : p x)
    (h : (⟨x, px⟩ : Subtype p) = ⟨x, qx⟩) : transportNat α p x x px qx h = 0 := rfl
axiom sameKChanged (α : Type u) (p : α → Prop) (x : α) (px qx : p x)
    (h : (⟨x, px⟩ : Subtype p) = ⟨x, qx⟩) : transportNat α p x x px qx h = 1

theorem distinctKValid (α : Type u) (p : α → Prop) (x y : α) (px : p x) (py : p y)
    (h : (⟨x, px⟩ : Subtype p) = ⟨y, py⟩) : transportNat α p x y px py h = transportNat α p x y px py h := rfl
axiom distinctKChanged (α : Type u) (p : α → Prop) (x y : α) (px : p x) (py : p y)
    (h : (⟨x, px⟩ : Subtype p) = ⟨y, py⟩) : transportNat α p x y px py h = 0
"""

BINARY_SOURCE = """
set_option exponentiation.threshold 100000

theorem binaryPowerValid : Nat.pow 2 39366 = Nat.shiftLeft 1 39366 := rfl
axiom binaryPowerChanged : Nat.pow 2 39366 = Nat.shiftLeft 1 39365

theorem binarySubValid : Nat.sub (Nat.add (Nat.pow 2 65000) 42) (Nat.pow 2 65000) = 42 := rfl
axiom binarySubChanged : Nat.sub (Nat.add (Nat.pow 2 65000) 42) (Nat.pow 2 65000) = 43

theorem binaryUnderflowValid : Nat.sub (Nat.pow 2 16000) (Nat.add (Nat.pow 2 16000) 1) = 0 := rfl
axiom binaryUnderflowChanged : Nat.sub (Nat.pow 2 16000) (Nat.add (Nat.pow 2 16000) 1) = 1

theorem binaryCompareValid : Nat.ble (Nat.sub (Nat.pow 2 64) 1) (Nat.pow 2 64) = true := rfl
axiom binaryCompareChanged : Nat.ble (Nat.sub (Nat.pow 2 64) 1) (Nat.pow 2 64) = false

theorem binaryMulValid :
    Nat.mul (Nat.add (Nat.pow 2 14000) 1) (Nat.add (Nat.pow 2 14000) 1) =
      Nat.add (Nat.add (Nat.pow 2 28000) (Nat.pow 2 14001)) 1 := rfl
axiom binaryMulChanged :
    Nat.mul (Nat.add (Nat.pow 2 14000) 1) (Nat.add (Nat.pow 2 14000) 1) =
      Nat.add (Nat.add (Nat.pow 2 28000) (Nat.pow 2 14001)) 2

theorem divZeroValid : Nat.div (Nat.pow 2 16384) 0 = 0 := rfl
axiom divZeroChanged : Nat.div (Nat.pow 2 16384) 0 = 1
"""

DIVISION_SOURCE = """
set_option exponentiation.threshold 100000

def incorrectLoop (y : Nat) (_hy : 0 < y) (fuel x : Nat) (_hf : x < fuel) : Nat := x
def unrelatedQuotient (x y : Nat) : Nat := Nat.sub x y
theorem unrelatedValid : unrelatedQuotient 35 7 = 28 := rfl
axiom unrelatedChanged : unrelatedQuotient 35 7 = 5

theorem divSymbolic (x : Nat) : Nat.div x 0 = 0 := by
  unfold Nat.div
  simp
theorem modSymbolic (x : Nat) : Nat.modCore x 0 = x := by
  unfold Nat.modCore
  simp
theorem directLoop : Nat.div.go 3 (by decide) 31 30 (by decide) = 10 := rfl

theorem divisionBoundaryValid : Nat.div 30000 7 = 4285 := rfl
axiom divisionBoundaryChanged : Nat.div 30000 7 = 4284
theorem remainderBoundaryValid : Nat.mod 35 7 = 0 := rfl
axiom remainderBoundaryChanged : Nat.mod 35 7 = 1
"""


def export_names(records):
    names = {"": 0}
    by_id = {0: ""}
    for row in records:
        if "in" not in row:
            continue
        record = row.get("str") or row["num"]
        part = str(record.get("str", record.get("i")))
        name = ".".join(filter(None, (by_id[record["pre"]], part)))
        names[name] = row["in"]
        by_id[row["in"]] = name
    return names


def mutate_theorem(records, original, changed):
    names = export_names(records)
    theorem_id, axiom_id = names[original], names[changed]
    theorem = next(row["thm"] for row in records if row.get("thm", {}).get("name") == theorem_id)
    candidate = next(row["axiom"] for row in records if row.get("axiom", {}).get("name") == axiom_id)
    shared = [
        row for row in records
        if row.get("thm", {}).get("name") != theorem_id and row.get("axiom", {}).get("name") != axiom_id
    ]
    return [*shared, {"thm": dict(theorem, type=candidate["type"], levelParams=candidate["levelParams"])}]


def replace_definition(records, original, replacement):
    names = export_names(records)
    target = names[original]
    alternative = names[replacement]
    define = next(index for index, row in enumerate(records) if row.get("def", {}).get("name") == target)
    replace = next(index for index, row in enumerate(records) if row.get("def", {}).get("name") == alternative)
    if replace >= define:
        raise ValueError(f"{replacement} must be defined before {original}")
    value = records[replace]["def"]["value"]
    return [*records[:define], {"def": dict(records[define]["def"], value=value)}, *records[define + 1:]]


def verify_division(run, write_fixture, checker, lean, output, gmp):
    source = output / "DivisionProbes.lean"
    equations = {}
    large_mutations = {}

    def add_pair(name, dividend, divisor, quotient, remainder):
        equations[name + "Quot"] = f"Nat.div ({dividend}) ({divisor}) = ({quotient})"
        equations[name + "Rem"] = f"Nat.mod ({dividend}) ({divisor}) = ({remainder})"

    for x in range(10):
        for y in range(10):
            q, r = divmod(x, y) if y else (0, x)
            add_pair(f"small{x}_{y}", x, y, q, r)
    for bits in (31, 32, 63, 64):
        for delta in (-1, 0, 1):
            n = (1 << bits) + delta
            for divisor in (0, 3, (1 << bits) - 1, (1 << bits) + 1):
                q, r = divmod(n, divisor) if divisor else (0, n)
                add_pair(f"boundary{bits}_{delta + 1}_{divisor}", n, divisor, q, r)
    if gmp:
        big_q = "Nat.add (Nat.pow 2 20000) 1"
        big_d = "Nat.pow 2 30000"
        big_r = "Nat.add (Nat.pow 2 29999) 1"
        large_q_dividend = f"Nat.add (Nat.mul ({big_q}) 97) 96"
        large_r_dividend = f"Nat.add (Nat.mul 7 ({big_d})) ({big_r})"
        add_pair("hugeQuotient", large_q_dividend, 97, big_q, 96)
        add_pair("hugeRemainder", large_r_dividend, big_d, 7, big_r)
        add_pair("hugeZeroDivisor", big_d, 0, 0, big_d)
        large_mutations = {
            "hugeQuotientQuot": f"Nat.div ({large_q_dividend}) 97 = Nat.add ({big_q}) 1",
            "hugeRemainderRem": f"Nat.mod ({large_r_dividend}) ({big_d}) = Nat.add ({big_r}) 1",
        }
    statements = [f"theorem {name} : {equation} := rfl" for name, equation in equations.items()]
    statements += [f"axiom {name}Changed : {equation}" for name, equation in large_mutations.items()]
    source.write_text(DIVISION_SOURCE + "\nset_option exponentiation.threshold 100000\n" +
                      "\n".join(statements) + "\n", encoding="utf-8")
    built = run([lean / "lean", "-j", "1", "-o", source.with_suffix(".olean"), source])
    if built.returncode:
        raise SystemExit(built.stdout.decode() + built.stderr.decode())

    def export(*roots):
        result = run([lean / "leanexport", "DivisionProbes", "--", *roots])
        if result.returncode:
            raise SystemExit(result.stderr.decode())
        return [json.loads(line) for line in result.stdout.splitlines()]

    results = {}

    def check(name, records, expected, cert_to_reject=None):
        fixture = output / f"{name}.ndjson"
        write_fixture(fixture, records)
        official = run([lean / "leanchecker", "--from-export", fixture])
        arguments = ["--native-nat-division", "--stats"]
        if gmp:
            arguments.append("--gmp-nat")
        actual = run([checker, *arguments, fixture])
        log = actual.stderr.decode()
        steps = re.search(r"\bnative_division_steps=(\d+)", log)
        certificates = dict(re.findall(r'\b(div_certificate|mod_certificate)="([^"]*)"', log))
        results[name] = {
            "lean": official.returncode, "scopecheck": actual.returncode,
            "division_steps": int(steps[1]) if steps else 0, "certificates": certificates, "detail": log.strip(),
        }
        allowed = (1, 2) if cert_to_reject else (expected,)
        valid = official.returncode == expected and actual.returncode in allowed
        if cert_to_reject:
            valid &= certificates.get(cert_to_reject, "") not in ("", "verified")
            if cert_to_reject == "div_certificate":
                valid &= results[name]["division_steps"] == 0
        return valid

    valid = check("closed-differential", export(*equations), 0)
    summary = results["closed-differential"]
    valid &= all(summary["certificates"].get(c) == "verified" for c in ("div_certificate", "mod_certificate"))
    valid &= summary["division_steps"] >= len(equations) // 2
    for case in ("divisionBoundary", "remainderBoundary", "unrelated"):
        good, bad = case + "Valid", case + "Changed"
        records = export(good, bad)
        valid &= check(f"{case}-wrong-result", mutate_theorem(records, good, bad), 1)
    for good in large_mutations:
        bad = good + "Changed"
        valid &= check(f"{good}-wrong-result", mutate_theorem(export(good, bad), good, bad), 1)
    valid &= check("unrelated", export("unrelatedValid"), 0)
    valid &= results["unrelated"]["division_steps"] == 0
    records = export("divSymbolic", "divisionBoundaryValid")
    valid &= check("subtraction-as-division", replace_definition(records, "Nat.div", "Nat.sub"), 1, "div_certificate")
    records = export("divSymbolic", "modSymbolic")
    valid &= check("quotient-as-remainder", replace_definition(records, "Nat.modCore", "Nat.div"), 1, "mod_certificate")
    records = export("incorrectLoop", "divSymbolic", "directLoop")
    valid &= check("incorrect-division-loop", replace_definition(records, "Nat.div.go", "incorrectLoop"),
                   1, "div_certificate")
    print(json.dumps({"positive_equations": len(equations), "fixtures": results}, indent=2))
    return int(not valid)


def main():
    if platform.system() != "Linux":
        raise SystemExit("Run the checker probes on Linux.")
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("checker", type=Path)
    parser.add_argument("lean_bin", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("--gmp", action="store_true", help="also verify the optional binary arithmetic backend")
    parser.add_argument("--division", action="store_true", help="verify the division and remainder certificates")
    args = parser.parse_args()
    checker = args.checker.resolve(strict=True)
    lean = args.lean_bin.resolve(strict=True)
    output = args.output.resolve()
    output.mkdir(parents=True, exist_ok=True)
    env = os.environ.copy()
    env["PATH"] = os.pathsep.join((str(lean), env["PATH"]))
    env["LEAN_PATH"] = str(output)
    env["LEAN_NUM_THREADS"] = "1"

    def run(command):
        return subprocess.run(command, cwd=output, env=env, capture_output=True, timeout=40, check=False)

    def write_fixture(path, records):
        path.write_text("".join(json.dumps(row, separators=(",", ":")) + "\n" for row in records), encoding="utf-8")

    if args.division:
        return verify_division(run, write_fixture, checker, lean, output, args.gmp)

    source = output / "ClosureProbes.lean"
    source.write_text(SOURCE + (BINARY_SOURCE if args.gmp else ""), encoding="utf-8")
    built = run([lean / "lean", "-j", "1", "-o", source.with_suffix(".olean"), source])
    if built.returncode:
        raise SystemExit(built.stdout.decode() + built.stderr.decode())

    results = {}
    substitution_cases = ("capture", "universe", "dependent")
    k_cases = ("sameK", "distinctK")
    binary_cases = ("binaryPower", "binarySub", "binaryUnderflow", "binaryCompare", "binaryMul") if args.gmp else ()
    fallback_cases = ("divZero",) if args.gmp else ()
    for case in (*substitution_cases, *k_cases, *binary_cases, *fallback_cases):
        exported = run([lean / "leanexport", "ClosureProbes", "--", case + "Valid", case + "Changed"])
        if exported.returncode:
            raise SystemExit(exported.stderr.decode())
        records = [json.loads(line) for line in exported.stdout.splitlines()]
        fresh_names = {
            row["str"]["str"]: row["in"] for row in records
            if "str" in row and row["str"]["pre"] == 0
        }
        theorem_id, axiom_id = (fresh_names[case + suffix] for suffix in ("Valid", "Changed"))
        theorem = next(row["thm"] for row in records if row.get("thm", {}).get("name") == theorem_id)
        changed = next(row["axiom"] for row in records if row.get("axiom", {}).get("name") == axiom_id)
        shared = [
            row for row in records
            if row.get("thm", {}).get("name") != theorem_id and row.get("axiom", {}).get("name") != axiom_id
        ]
        bad = dict(theorem, type=changed["type"], levelParams=changed["levelParams"])
        results[case] = {}
        for label, signature in (("original", theorem), ("mutated", bad)):
            fixture = output / f"{case}-{label}.ndjson"
            write_fixture(fixture, [*shared, {"thm": signature}])
            official = run([lean / "leanchecker", "--from-export", fixture])
            if case in (*binary_cases, *fallback_cases):
                binary = run([checker, "--gmp-nat", "--stats", fixture])
                binary_hits = re.search(r"\bnative_binary_nat_steps=(\d+)", binary.stderr.decode())
                results[case][label] = {
                    "lean": official.returncode, "binary": binary.returncode,
                    "binary_steps": int(binary_hits[1]) if binary_hits else 0,
                }
                continue
            reference = run([checker, fixture])
            experimental = run([checker, "--compare-suspended-spines", "--stats", fixture])
            shared_binders = run([checker, "--share-comparison-binders", fixture])
            k_reduction = run([checker, "--proof-aware-k", "--stats", fixture])
            hits = re.search(r"\bsuspended_spine_successes=(\d+)", experimental.stderr.decode())
            k_hits = re.search(r"\bproof_aware_k_reductions=(\d+)", k_reduction.stderr.decode())
            results[case][label] = {
                "lean": official.returncode,
                "scopecheck": reference.returncode,
                "suspended": experimental.returncode,
                "shared_binders": shared_binders.returncode,
                "suspended_spine_successes": int(hits[1]) if hits else 0,
                "proof_aware_k": k_reduction.returncode,
                "proof_aware_k_reductions": int(k_hits[1]) if k_hits else 0,
            }

    print(json.dumps(results, indent=2))
    substitution_failed = any(
        test["original"]["lean"] != 0 or test["original"]["scopecheck"] != 0
        or test["original"]["suspended"] != 0 or test["original"]["suspended_spine_successes"] == 0
        or test["original"]["shared_binders"] != 0
        or test["mutated"]["lean"] != 1 or test["mutated"]["scopecheck"] not in (1, 2)
        or test["mutated"]["suspended"] not in (1, 2)
        or test["mutated"]["shared_binders"] not in (1, 2)
        for test in (results[case] for case in substitution_cases)
    )
    k_failed = any(
        test["original"]["lean"] != 0 or test["original"]["proof_aware_k"] != 0
        or test["mutated"]["lean"] != 1 or test["mutated"]["proof_aware_k"] not in (1, 2)
        for test in (results[case] for case in k_cases)
    )
    binary_failed = any(
        test["original"]["lean"] != 0 or test["original"]["binary"] != 0
        or test["original"]["binary_steps"] == 0
        or test["mutated"]["lean"] != 1 or test["mutated"]["binary"] != 1
        for test in (results[case] for case in binary_cases)
    )
    fallback_failed = any(
        test["original"]["lean"] != 0 or test["original"]["binary"] != 0
        or test["mutated"]["lean"] != 1 or test["mutated"]["binary"] != 1
        for test in (results[case] for case in fallback_cases)
    )
    return int(
        substitution_failed or k_failed or binary_failed or fallback_failed
        or results["sameK"]["original"]["proof_aware_k_reductions"] == 0
        or results["distinctK"]["mutated"]["proof_aware_k_reductions"] != 0
    )


if __name__ == "__main__":
    raise SystemExit(main())
