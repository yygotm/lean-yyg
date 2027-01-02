#!/usr/bin/env bash
set -euo pipefail
test "$(uname -s)" = Linux
here=$(dirname "$(realpath -e "$0")")
ulimit -c 0
for v in packed joint collide online;do
  src=$v-src
  if [[ $v == collide ]];then src=joint-src;fi
  mkdir "$v-test"
  cp "$src"/*.hpp "$v-test/"
  sed -i 's/^class Kernel {$/class Kernel { friend struct TestPlan;/' "$v-test/kernel.hpp"
  if [[ $v == collide ]];then
    sed -i 's/chains\[hash>>48\]/chains[0]/' "$v-test/kernel.hpp"
    grep -Fq 'slot=chains[0]' "$v-test/kernel.hpp"
  fi
  clang --driver-mode=g++ $CPPFLAGS -std=c++20 -DSCOPECHECK_GMP -DSCOPECHECK_ARENA -O1 \
    -I"$v-test" "$here/check-plan.cpp" $LDLIBS -o "$v-test/check" >"$v-test/build.log" 2>&1 || { tail -15 "$v-test/build.log";exit 1; }
  echo "$v"
  "$v-test/check"
done
