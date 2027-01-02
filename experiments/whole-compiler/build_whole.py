"""Reproducible full-checker compilation. No arena exports in training."""
import hashlib
import json
import os
from pathlib import Path
import shlex
import subprocess
import sys

if sys.platform != "linux":
    raise SystemExit("Linux only")
src, dest, probes, report, policy = sys.argv[1:]
root = Path(__file__).resolve().parent
src = Path(src).resolve(strict=True)
out = Path(dest).resolve()
out.mkdir()
manifest = json.loads(Path(report).read_text())
if len(manifest) != 51:
    raise ValueError("expected 51 independent probes")
cc = ["clang", "--driver-mode=g++"]
os.environ["TMPDIR"] = str(out)
os.environ["LC_ALL"] = "C"
def run(*args):
    subprocess.run(args, check=True, cwd=out)

run(*cc, "--version")
run(*cc, *shlex.split(os.environ.get("CPPFLAGS", "")), "-std=c++20", "-DSCOPECHECK_GMP",
    "-DSCOPECHECK_ARENA", "-DNDEBUG", "-march=x86-64-v3", "-O1", "-fno-discard-value-names",
    "-S", "-emit-llvm", str(src / "main.cpp"), "-o", "input.ll")
if policy == "control":
    (out / "checker.ll").write_bytes((out / "input.ll").read_bytes())
else:
    run(sys.executable, str(root / "whole.py"), str(Path(policy).resolve(strict=True)),
        "input.ll", "checker.ll", "report.json")

def link(profile):
    run(*cc, "-march=x86-64-v3", "-O3", profile, "-Werror=profile-instr-out-of-date",
        "checker.ll", *shlex.split(os.environ.get("LDLIBS", "-lgmpxx -lgmp")), "-o", "ayu")

def test(training):
    results = {}
    env = dict(os.environ, AYU_BINARY=str(out / "ayu"))
    if training:
        env["LLVM_PROFILE_FILE"] = str(out / "train-%m.profraw")
    for name, data in manifest.items():
        path = Path(probes).resolve() / (name + ".ndjson")
        if path.parent != Path(probes).resolve() or hashlib.sha256(path.read_bytes()).hexdigest()!=data["sha256"]:
            raise ValueError(name)
        p = subprocess.run(["sh", str(src / "run-arena.sh"), str(path)], env=env,
                           capture_output=True, timeout=180, cwd=out)
        if p.returncode not in (data["lean"], 2):
            raise ValueError((name,p.returncode,p.stderr[-400:]))
        results[name]=p.returncode
    return results

link("-fprofile-generate")
before=test(True)
run("llvm-profdata", "merge", "-o", "train.profdata", *sorted(out.glob("train-*.profraw")))
link("-fprofile-use=train.profdata")
after=test(False)
if after!=before or 0 not in after.values():
    raise ValueError("training and release disagree")
(out / "checks.json").write_text(json.dumps(after, indent=2)+"\n")
for name in ("input.ll","checker.ll","ayu"):
    print(name,hashlib.sha256((out/name).read_bytes()).hexdigest())
print("release matches training",len(after))
