#!/usr/bin/env bash
# Run from a prepared ayu-fixed build, without any Arena training data.
set -euo pipefail
if [[ $(uname -s) != Linux || $# != 4 ]];then
  echo 'usage (Linux): bash build-wide.sh AYU_FIXED_DIR NEW_DIR PROBES REPORT' >&2
  exit 2
fi
fixed=$(realpath -e "$1")
out=$(realpath -m "$2")
probes=$(realpath -e "$3")
report=$(realpath -e "$4")
here=$(dirname "$(realpath -e "$0")")
study=$(realpath -e "$here/../whole-compiler")
unset AYU_BINARY SCOPECHECK_BINARY
ulimit -s 8192
mkdir "$out"
export CPPFLAGS="${CPPFLAGS:-} -mssse3" TMPDIR="$out" LC_ALL=C
python3 "$here/../rendezvous/stream.py" "$fixed/ayu-src" "$out/stream-src"
cp "$fixed/ayu.sh" "$out/stream-src/run-arena.sh"
python3 "$here/scopegen.py" "$out/stream-src" "$out/src" wide
python3 "$study/build_whole.py" "$out/src" "$out/bin" "$probes" "$report" "$study/rules.ayu"
python3 "$study/verify.py" "$out/src/run-arena.sh" "$probes" "$report" "$fixed/ayu" "$out/bin/ayu" > "$out/verified.json"
cp "$out/src/run-arena.sh" "$out/bin/ayu.sh"
echo "sh $out/bin/ayu.sh INPUT.ndjson"
