"""Build flat tables or the experimental shared-ID checker on Linux."""

import argparse
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile


PREFIXES = ("group", "both", "trial", "cold", "app", "plan", "delta", "manifest")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--probes", type=Path, nargs=2, required=True, metavar=("DIRECTORY", "REPORT"))
    parser.add_argument("--shared-ids", action="store_true",
                        help="Index immutable nodes and reuse successful universe substitutions")
    parser.add_argument("--prefix", choices=PREFIXES,
                        help="Build on shared IDs. group batches exposed lambdas, both also "
                             "specializes checked codomains, trial also batches on sequential retries, "
                             "cold also fuses first-use universe and binder substitutions, "
                             "app also specializes application node construction, "
                             "plan compiles repeated simultaneous substitutions on app, "
                             "delta incrementally evaluates plan instructions, "
                             "manifest skips known proofs after checking application prefixes")
    parser.add_argument("--output", type=Path)
    args = parser.parse_args()
    if sys.platform != "linux":
        parser.error("Run on Linux.")
    study = Path(__file__).resolve().parent
    root = study.parents[1]
    default = "scopecheck-shared" if args.shared_ids else "scopecheck-layout"
    if args.prefix:
        default = f"scopecheck-prefix-{args.prefix}"
    output = (args.output or Path(default)).resolve()
    probes = [path.resolve(strict=True) for path in args.probes]
    if output.exists():
        parser.error(f"output already exists: {output}")

    # Keep the production sources and Git index untouched.
    with tempfile.TemporaryDirectory(prefix="scopecheck-layout-") as tmp:
        work = Path(tmp)
        for path in [*root.glob("*.hpp"), root / "main.cpp", root / "build_pgo.py",
                     root / "run-arena.sh", root / "bench_fragment.py"]:
            shutil.copyfile(path, work / path.name)
        patches = ["layout.patch"]
        if args.shared_ids or args.prefix:
            patches.extend(["dual.patch", "shared.patch"])
        if args.prefix:
            for name in PREFIXES:
                patches.append(f"{name}.patch")
                if name == args.prefix:
                    break
        if "cold.patch" in patches:
            # The new patch also edits inductive.hpp. Normalize the private
            # copies so it applies to both LF and CRLF checkouts.
            for name in ("kernel.hpp", "inductive.hpp"):
                source = work / name
                source.write_bytes(source.read_bytes().replace(b"\r\n", b"\n"))
        for patch in patches:
            subprocess.run(["git", "apply", "--no-index", study / patch],
                           cwd=work, check=True)
        subprocess.run([sys.executable, work / "build_pgo.py", "--arena",
                        "--probes", *probes, "--output", output], cwd=work, check=True)


if __name__ == "__main__":
    main()
