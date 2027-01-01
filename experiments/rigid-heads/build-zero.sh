#!/usr/bin/env bash
# Build the selector once, preserving the old launcher as a control.
set -euo pipefail
if [[ $(uname -s) != Linux ]] || (( $# != 1 && $# != 3 )); then
    echo "usage: bash build-zero.sh NEW_DIR [PROBES REPORT]" >&2
    exit 2
fi
here=$(cd "$(dirname "$0")" && pwd)
bash "$here/build.sh" selector "$@"
test "$(grep -c -- '--batch-open-after=64 ' "$1/selector.sh")" = 1
sed 's/--batch-open-after=64 /--batch-open-after=0 /' "$1/selector.sh" > "$1/selector-zero.sh"
grep -q -- '--batch-open-after=0 ' "$1/selector-zero.sh"
