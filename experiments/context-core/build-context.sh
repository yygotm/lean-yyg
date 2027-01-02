#!/usr/bin/env bash
# Only a newly created experimental source tree is patched.
set -euo pipefail
if [[ $(uname -s) != Linux ]] || (( $# != 4 )); then
    echo 'usage: build-context.sh FIXED_SRC NEW_DIR PROBES REPORT' >&2
    exit 2
fi
src=$(realpath -e "$1")
out=$(realpath -m "$2")
probes=$(realpath -e "$3")
report=$(realpath -e "$4")
here=$(cd "$(dirname "$0")" && pwd)
mkdir -- "$out"
cp "$src"/*.{cpp,hpp,sh,py} "$out/"
cp "$here"/{context.hpp,meter.hpp,attach.py} "$out/"
cd "$out"
ulimit -s 8192
export CPPFLAGS="${CPPFLAGS:-} -mssse3" TMPDIR="$out"
python3 attach.py
python3 build_pgo.py --arena --probes "$probes" "$report" --output "$out/exp"
sha256sum "$out/exp"
