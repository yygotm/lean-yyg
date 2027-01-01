#!/usr/bin/env bash
# Build the field diagnostics and prototype separately so timings exclude the hooks.
set -euo pipefail
test "$(uname -s)" = Linux
if (( $# != 6 )); then
    echo 'usage: bash fields.sh DEPTH_DIR NEW_DIR PROBES REPORT LEAN_BIN FULL_NDJSON' >&2
    exit 2
fi
here=$(cd "$(dirname "$0")" && pwd)
source_dir=$(realpath -e "$1")
out=$(realpath -m "$2")
probes=$(realpath -e "$3")
report=$(realpath -e "$4")
lean=$(realpath -e "$5")
input=$(realpath -e "$6")
mkdir "$out"
cd "$out"
ulimit -s 8192
export CPPFLAGS="${CPPFLAGS:-} -mssse3"
compile_diag(){
    g++ -std=c++20 -O3 -DNDEBUG -DSCOPECHECK_ARENA -DSCOPECHECK_GMP \
        $CPPFLAGS main.cpp ${LDLIBS:--lgmpxx -lgmp} -o "$1"
}
flags=$(sed -n '/^exec "\$checker"/,$p' "$source_dir/deep.sh" | sed 's/^exec "\$checker" //;s/"\$input"//;s/\\$//')
[[ "$flags" == *"--spine-work=16384"* ]]
mkdir profile path
cp "$source_dir"/*.hpp "$source_dir/main.cpp" profile/
cp "$source_dir"/*.{hpp,cpp,py,sh} "$here/select_path.hpp" path/
(
    cd profile
    python3 "$here/field_profile.py"
    compile_diag fieldcost
    ./fieldcost $flags --stats "$input" 2>full.log
    python3 "$here/summarize_fields.py" full.log >fields.tsv
)
cd path
python3 "$here/path.py"
python3 build_pgo.py --arena --output "$PWD/path" --probes "$probes" "$report"
./path $flags --stats "$input" 2>full.log
python3 "$here/verify_paths.py" "$out/tests" "$lean" "$source_dir/deep" "$PWD/path" $flags
# The normal binary prints path counters only on acceptance.
mkdir first-hit
cp *.hpp main.cpp first-hit/
cd first-hit
sed -i '/++path_hits;/a\        if(path_hits==1) std::cerr<<"path_hits=1\\n";' select_path.hpp
compile_diag diag
python3 "$here/verify_paths.py" "$out/diag-tests" "$lean" "$source_dir/deep" "$PWD/diag" $flags
