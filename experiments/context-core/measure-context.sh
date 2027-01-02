#!/usr/bin/env bash
# Launch in a 15 GiB Linux scope on CPUs 4-7. Supply the same inputs to each checker.
set -euo pipefail
if [[ $(uname -s) != Linux ]] || (( $# != 8 )); then
    echo 'usage: measure-context.sh FIXED_DIR EXP LEADER JULIA_DIR SHORT MIDDLE OUT TOOLS' >&2
    exit 2
fi
base=$(realpath -e "$1")
exp=$(realpath -e "$2")
leader=$(realpath -e "$3")
julia=$(realpath -e "$4")
short=$(realpath -e "$5")
middle=$(realpath -e "$6")
out=$(realpath -m "$7")
tools=$(realpath -e "$8")
here=$(cd "$(dirname "$0")" && pwd)
mkdir -- "$out"
cd "$out"
export LC_ALL=C TMPDIR=$out
ulimit -s 8192
flags=$(sed -n '/^exec "\$checker"/,$p' "$base/ayu.sh" | sed 's/^exec "\$checker" //;s/"\$input"//;s/\\$//')
sha256sum "$short" "$middle" "$exp" "$base/ayu" "$leader"
for name in short middle; do
    file=${!name}
    bash "$tools/leader36.sh" "$leader" "$file" 8 > "leader.$name" 2>&1
    bash "$tools/julia36.sh" run "$julia" "$file" > "jl.$name" 2>&1
    bash "$tools/bench36.sh" ayu "$base/ayu" "$file" $flags > "fixed.$name" 2>&1
done
for name in short middle; do
    file=${!name}
    "$exp" --context=shadow $flags --stats "$file" > "shadow.$name" 2>&1
    bash "$tools/bench36.sh" ayu "$exp" "$file" $flags > "old.$name" 2>&1
    bash "$tools/bench36.sh" ayu "$exp" "$file" --context=fast $flags > "fast.$name" 2>&1
done
python3 "$here/summarize_context.py"
