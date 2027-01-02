#!/usr/bin/env bash
# Arguments: existing ayu-fixed launcher, reader output directory, two inputs.
set -euo pipefail
[[ $(uname -s) == Linux && $# == 4 ]] || exit 2
tools=$(realpath -e "$(dirname "$0")/../parallel-vm")
flags=$(sed -n '/^exec "\$checker"/,$p' "$1" | sed 's/^exec "\$checker" //;s/"\$input"//;s/\\$//')
short=$(realpath -e "$3")
middle=$(realpath -e "$4")
cd "$2"
ulimit -s 8192
for t in short middle; do
  for mode in orig trial; do
    bash "$tools/bench36.sh" ayu "$mode/ayu" "${!t}" --load-only --stats $flags >"$mode/$t.log" 2>&1 && exit 1 || test "$?" = 2
  done
done
test -x orig/pgo && test -x trial/pgo || exit 1
for t in short middle;do
  for mode in trial orig;do
    bash "$tools/bench36.sh" ayu "$mode/pgo" "${!t}" --load-only --stats $flags >"$mode/$t.load" 2>&1 && exit 1 || test "$?" = 2
    bash "$tools/bench36.sh" ayu "$mode/pgo" "${!t}" $flags >"$mode/$t.all" 2>&1 || { tail -c400 "$mode/$t.all";exit 1; }
    echo "$mode $t";tail -2 "$mode/$t.all"
  done
done
python3 - <<'PY'
import re,pathlib
for col in ['log','load','all']:
 for f in ['short','middle']:
  read=lambda folder:pathlib.Path(folder+'/'+f+'.'+col).read_text()
  def count(tag):
   return int(re.search(r'(\d+);;instructions:u',read(tag))[1])
  first=count("orig")
  new=count("trial")
  print(f,col,first,new,round(100*(new/first-1),4))
  if col=='all': assert read('orig').split(';;')[0].splitlines()[:-1]==read('trial').split(';;')[0].splitlines()[:-1]
PY
