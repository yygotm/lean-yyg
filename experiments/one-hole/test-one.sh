#!/usr/bin/env bash
set -euo pipefail
test "$(uname -s)" = Linux
here=$(dirname "$(realpath -e "$0")")
ulimit -c 0
for tag in linear forks;do
  work=$(mktemp -d "$PWD/$tag-check.XXXXXXXX")
  cp "$tag-src"/*.hpp "$work/"
  sed -i 's/^class Kernel {$/class Kernel { friend struct OneTest;/' "$work/kernel.hpp"
  clang --driver-mode=g++ $CPPFLAGS -std=c++20 -DSCOPECHECK_GMP -DSCOPECHECK_ARENA -O1 \
    -I"$work" "$here/check-one.cpp" $LDLIBS -o "$work/check" >"$work/build.log" 2>&1 || { tail -18 "$work/build.log";exit 1; }
  echo "$tag"
  "$work/check"
done
