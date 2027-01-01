#!/usr/bin/env bash
# Take a pristine reader experiment as input. Preserve the original PGO recipe.
set -euo pipefail
test "$(uname -s)" = Linux
if (( $# != 4 )); then
    echo "usage: bash build.sh READER_DIR NEW_DIR PROBES REPORT" >&2
    exit 2
fi
grep -qw ssse3 /proc/cpuinfo
probes=$(realpath -e "$3")
report=$(realpath -e "$4")
mkdir "$2"
cp "$1"/*.{hpp,cpp,py,sh} "$2/"
cd "$2"
test "$(grep -c 'static constexpr unsigned max_depth = 512;' kernel.hpp)" = 1
sed -i 's/static constexpr unsigned max_depth = 512;/static constexpr unsigned max_depth = 1024;/' kernel.hpp
export CPPFLAGS="${CPPFLAGS:-} -mssse3"
python3 build_pgo.py --arena --output "$PWD/deep" --probes "$probes" "$report"
sha256sum deep
sed 's/--spine-work=4096/--bounded-spine-search --spine-work=16384/;s|/scopecheck"|/deep"|' run-arena.sh > deep.sh
grep -q -- '--spine-work=16384' deep.sh
