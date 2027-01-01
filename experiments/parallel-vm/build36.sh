#!/usr/bin/env bash
# Create variants from ayu-fixed's generated sources in separate directories.
set -euo pipefail
if [[ $(uname -s) != Linux ]] || (( $# != 5 )); then
    echo 'bash build36.sh workers|vm|only|native FIXED_SRC NEW_DIR PROBES REPORT' >&2
    exit 2
fi
tag=$1
src=$(realpath -e "$2")
out=$(realpath -m "$3")
probes=$(realpath -e "$4")
report=$(realpath -e "$5")
here=$(cd "$(dirname "$0")" && pwd)
mkdir -- "$out"
cp "$src/"*.{cpp,hpp,sh,py} "$out/"
cd "$out"
export TMPDIR=$out
export CPPFLAGS="${CPPFLAGS:-} -mssse3"
ulimit -s 8192
case $tag in
    workers)
        cp "$here"/{fanout.hpp,worker-main.hpp,proof-workers.py} .
        python3 proof-workers.py
        export CPPFLAGS="$CPPFLAGS -pthread"
        ;;
    vm|only|native)
        cp "$here"/{compile.py,link.py,machine.h,machine.c,open.ayu} .
        python3 compile.py
        python3 link.py "$tag"
        gcc -std=c11 -Wall -Werror -fexceptions -O3 -c machine.c
        export LDFLAGS="$out/machine.o"
        ;;
    *) exit 2;;
esac
python3 build_pgo.py --arena --probes "$probes" "$report" --output "$out/$tag"
sha256sum "$out/$tag"
