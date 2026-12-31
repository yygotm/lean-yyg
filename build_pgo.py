#!/usr/bin/env python3
"""Build with a fresh GCC profile, using only Scopecheck's own training inputs."""

import argparse
import hashlib
import json
import os
from pathlib import Path
import shlex
import subprocess
import sys
import tempfile

from bench_fragment import generate


def training_inputs(work, probes):
    if not probes:
        for shared in (False, True):
            path = work / ("shared.ndjson" if shared else "tree.ndjson")
            generate(path, shared)
            yield path, 0
        return
    directory, report = probes
    manifest = json.loads(report.read_text())
    if not manifest:
        raise ValueError("empty probe report")
    for name, meta in manifest.items():
        path = directory / (name + ".ndjson")
        if path.parent != directory or hashlib.sha256(path.read_bytes()).hexdigest() != meta["sha256"]:
            raise ValueError(f"unrecognized probe: {name}")
        yield path, meta["lean"]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--probes", type=Path, nargs=2, metavar=("DIRECTORY", "REPORT"),
                        help="Use the independent fixtures and JSON report from verify_kernel_probes.py")
    parser.add_argument("--arena", action="store_true", help="Specialize immutable settings for run-arena.sh")
    parser.add_argument("--output", type=Path)
    args = parser.parse_args()
    if sys.platform != "linux":
        parser.error("Run the build on Linux.")
    root = Path(__file__).resolve().parent
    output = (args.output or Path("scopecheck-arena" if args.arena else "scopecheck")).absolute()
    if output.exists() and (not output.is_file() or not os.access(output, os.X_OK)):
        parser.error("Existing output must be an executable.")

    def flags(key, default=""):
        return shlex.split(os.environ.get(key, default))

    compiler = flags("CXX", "g++")
    subprocess.run([*compiler, "--version"], check=True)
    with tempfile.TemporaryDirectory(prefix=".scopecheck-pgo-", dir=output.parent) as tmp:
        work = Path(tmp)
        binary = work / "scopecheck"
        profile = work / "profile"
        profile.mkdir()
        inputs = list(training_inputs(work, args.probes))

        def build(*options):
            arena_flags = ["-DSCOPECHECK_ARENA"] if args.arena else []
            subprocess.run([*compiler, *flags("CPPFLAGS"), *arena_flags, *flags("CXXFLAGS", "-O3 -DNDEBUG"),
                            "-std=c++20", "-DSCOPECHECK_GMP", *options, str(root / "main.cpp"),
                            *flags("LDFLAGS"), *flags("LDLIBS", "-lgmpxx -lgmp"), "-o", str(binary)],
                           check=True)

        def exercise():
            outcomes = []
            for path, expected in inputs:
                result = subprocess.run(["sh", str(root / "run-arena.sh"), str(path)],
                                        env=dict(os.environ, SCOPECHECK_BINARY=str(binary)),
                                        capture_output=True, timeout=120)
                if result.returncode not in (expected, 2) or (not args.probes and result.returncode != 0):
                    raise RuntimeError(f"{path.name}: {result.returncode} {result.stderr[-500:]!r}")
                outcomes.append(result.returncode)
            return outcomes

        build(f"-fprofile-generate={profile}")
        training = exercise()
        if 0 not in training:
            raise RuntimeError("training did not accept any valid input")
        build(f"-fprofile-use={profile}", "-fprofile-correction", "-Werror=missing-profile")
        if exercise() != training:
            raise RuntimeError("PGO changed the checker results")
        binary.replace(output)
        print(f"Built {output} with {len(training)} matching training and release outcomes")


if __name__ == "__main__":
    main()
