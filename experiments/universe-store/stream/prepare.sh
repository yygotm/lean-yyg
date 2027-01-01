#!/usr/bin/env bash
# Materialize a stand-alone source tree for the cold substitution experiment.
set -euo pipefail
test "$(uname -s)" = Linux
if (( $# != 2 )); then
    echo "usage: bash prepare.sh baseline|chain|capped|demand NEW_DIR" >&2
    exit 2
fi
case $1 in
    baseline) patch= ;;
    chain) patch=stream ;;
    capped) patch=prefix ;;
    demand) patch=demand ;;
    *) exit 2 ;;
esac
here=$(cd "$(dirname "$0")" && pwd)
study=$(dirname "$here")
root=$(cd "$study/../.." && pwd)
mkdir -- "$2"
git -C "$root" archive a72684b | tar -x -C "$2"
cd "$2"
sed -i 's/\r$//' kernel.hpp inductive.hpp
for name in layout dual shared group both trial cold app plan delta manifest; do
    tr -d '\r' < "$study/$name.patch" | git apply --no-index -
done
if [[ ${WALK_ONLY:-1} == 1 ]]; then
    tr -d '\r' < "$here/walk.patch" | git apply --no-index --unidiff-zero -
fi
if [[ -n $patch ]]; then
    tr -d '\r' < "$here/$patch.patch" | git apply --no-index --unidiff-zero -
fi
cp "$here/prefix_check.cpp" "$study/plan_probe.cpp" .
