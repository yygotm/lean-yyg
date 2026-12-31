"""Build the optional flat input tables on Linux, without cross-declaration reuse."""

import argparse
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--probes", type=Path, nargs=2, required=True, metavar=("DIRECTORY", "REPORT"))
    parser.add_argument("--output", type=Path, default=Path("scopecheck-layout"))
    args = parser.parse_args()
    if sys.platform != "linux":
        parser.error("Run on Linux.")
    study = Path(__file__).resolve().parent
    root = study.parents[1]
    output = args.output.resolve()
    probes = [path.resolve(strict=True) for path in args.probes]
    if output.exists():
        parser.error(f"output already exists: {output}")

    # Apply only the layout change to an isolated copy. Leave the regular
    # checker, its build products and the caller's Git index untouched.
    with tempfile.TemporaryDirectory(prefix="scopecheck-layout-") as tmp:
        work = Path(tmp)
        for path in [*root.glob("*.hpp"), root / "main.cpp", root / "build_pgo.py",
                     root / "run-arena.sh", root / "bench_fragment.py"]:
            shutil.copyfile(path, work / path.name)
        subprocess.run(["git", "apply", "--no-index", study / "layout.patch"],
                       cwd=work, check=True)
        subprocess.run([sys.executable, work / "build_pgo.py", "--arena",
                        "--probes", *probes, "--output", output], cwd=work, check=True)


if __name__ == "__main__":
    main()
