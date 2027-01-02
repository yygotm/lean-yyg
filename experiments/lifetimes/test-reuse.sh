#!/usr/bin/env bash
# Test-only copies. The measured program is never patched.
set -euo pipefail
test "$(uname -s)" = Linux
src=$(realpath -e "$1")
here=$(dirname "$(realpath -e "$0")")
mkdir "$2"
cd "$2"
for mode in clean stale-scope stale-epoch stale-wrap;do
  mkdir "$mode"
  cp "$src"/*.hpp "$mode/"
  sed -i 's/^class Kernel {$/class Kernel { friend struct ReuseProbe;/' "$mode/kernel.hpp"
  case $mode in
    stale-scope) sed -i '/scope_memo.clear();/d' "$mode/kernel.hpp";expected='stale local frontier';;
    stale-epoch) sed -i 's/slot.epoch==epoch \&\& slot.pair==pair/slot.epoch!=0 \&\& slot.pair==pair/' "$mode/kernel.hpp";expected='stale pair';;
    stale-wrap) sed -i '/std::fill(app_keys.begin(),app_keys.end(),AppKey{});/d' "$mode/kernel.hpp";expected='stale pair';;
  esac
  clang --driver-mode=g++ $CPPFLAGS -std=c++20 -DSCOPECHECK_GMP -DSCOPECHECK_ARENA -O1 \
    -I"$mode" "$here/reuse.cpp" $LDLIBS -o "$mode/test" >"$mode/build.log" 2>&1 || { tail -18 "$mode/build.log"; exit 1; }
  rc=0
  "$mode/test" >"$mode/out" 2>&1 || rc=$?
  echo "$mode $rc $(cat "$mode/out")"
  if [[ $mode == clean ]];then
    test "$rc" = 0
  else
    test "$rc" = 1
    grep -Fx "$expected" "$mode/out"
  fi
done
