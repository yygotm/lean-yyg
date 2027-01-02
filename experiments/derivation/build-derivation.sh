#!/usr/bin/env bash
# Two independent studies, built from fresh copies of ayu-fixed.
set -euo pipefail
if [[ $(uname -s) != Linux ]] || (( $# != 5 )); then
  echo "usage: build-derivation.sh core|reader FIXED_SRC NEW_DIR PROBES REPORT" >&2
  exit 2
fi
mode=$1
src=$(realpath -e "$2")
out=$(realpath -m "$3")
probes=$(realpath -e "$4")
report=$(realpath -e "$5")
here=$(cd "$(dirname "$0")" && pwd)
ctx=$(dirname "$here")/context-core
reader=$(dirname "$here")/record-reader
mkdir -- "$out"
cd "$out"
ulimit -s 8192
export TMPDIR="$out" CPPFLAGS="${CPPFLAGS:-} -mssse3"
case "$mode" in
  core)
    mkdir src
    cp "$src"/*.{hpp,cpp,py,sh} src/
    cp "$ctx"/{attach.py,context.hpp,meter.hpp} "$here"/{derive.py,reuse.inc} src/
    cd src
    python3 derive.py
    python3 attach.py
    python3 build_pgo.py --arena --probes "$probes" "$report" --output "$out/exp"
    sha256sum "$out/exp"
    ;;
  reader)
    grep -qw avx2 /proc/cpuinfo
    mkdir orig trial
    cp "$src"/*.{hpp,cpp,py,sh} orig/
    cp "$src"/*.{hpp,cpp,py,sh} trial/
    cd trial
    sed 's/read_app_record(/read_app_general(/' record.hpp > scalar_record.hpp
    cp "$here/app_layout.hpp" record.hpp
    cp "$reader"/verify_{record,stream}.cpp .
    export CPPFLAGS="$CPPFLAGS -mavx2"
    g++ -std=c++20 -O3 -mavx2 verify_record.cpp -o rec
    ./rec
    g++ -std=c++20 -O2 $CPPFLAGS -DSCOPECHECK_ARENA -DSCOPECHECK_GMP verify_stream.cpp ${LDLIBS:--lgmpxx -lgmp} -o stream
    ./stream
    cd ..
    for version in orig trial; do
      g++ -std=c++20 -O3 $CPPFLAGS -DSCOPECHECK_ARENA -DSCOPECHECK_GMP -DNDEBUG "$version/main.cpp" ${LDLIBS:--lgmpxx -lgmp} -o "$version/ayu"
      if [[ ${READER_PGO:-0} = 1 ]]; then
        (cd "$version" && python3 build_pgo.py --arena --probes "$probes" "$report" --output "$PWD/pgo")
      fi
    done
    ;;
  *) exit 2;;
esac
