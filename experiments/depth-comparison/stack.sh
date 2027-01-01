#!/usr/bin/env bash
# Run on a fresh copy of the depth-1024 source with the same GMP include paths.
set -eu
test "$(uname -s)" = Linux
here=$(cd "$(dirname "$0")" && pwd)
mkdir "$2"
cp "$1"/*.hpp "$2/"
cd "$2"
grep -Fq 'max_depth = 1024;' kernel.hpp
set -euo pipefail
cp "$here/stack_probe.cpp" .
sed -i '/^class Kernel {/i inline unsigned observed_depth=0, observed_kind=0;' kernel.hpp
sed -i '/^    void step(unsigned depth, Work work = Work::Other) {/a\        if (depth>observed_depth){ observed_depth=depth; observed_kind=static_cast<unsigned>(work); }' kernel.hpp
g++ -std=c++20 -O3 -DNDEBUG -DSCOPECHECK_GMP -DSCOPECHECK_ARENA -mssse3 \
    ${CPPFLAGS:-} -pthread stack_probe.cpp ${LDLIBS:--lgmpxx -lgmp} -o probe
ulimit -s 8192
./probe | tee stack.tsv
