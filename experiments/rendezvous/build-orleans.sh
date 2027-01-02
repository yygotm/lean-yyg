#!/usr/bin/env bash
set -euo pipefail
test "$(uname -s)" = Linux
mkdir "$1"
cd "$1"
url=https://querygraph.github.io/rox/rox-rattle-b7665f92a83a8442.tar.zst
for part in 1 2;do
 curl --retry 2 -fsSL --max-time 100 "$url.$part" -o "part.$part"
done
cat part.1 part.2 > tool.tar.zst
echo '61271a2f4dd96f98f664ed7c5f99656b859fc3d1ad75fe636ee6a3796291854f  tool.tar.zst' | sha256sum -c -
curl -fsSL --retry 2 --max-time 140 https://codeload.github.com/anthropics/rattle/tar.gz/3237c1496bb7566637d2bacf51c67d8c984d4e56 -o rattle.tgz
curl -fsSL --retry 2 --max-time 140 https://codeload.github.com/querygraph/orleans/tar.gz/2a501f2824433749481d142d8c7f271c12ac3201 -o source.tgz
sha256sum rattle.tgz source.tgz
mkdir pkg lib
bwrap --unshare-all --die-with-parent --new-session --ro-bind /usr /usr \
 --symlink usr/bin /bin --symlink usr/lib /lib --symlink usr/lib64 /lib64 \
 --proc /proc --dev /dev --tmpfs /tmp --clearenv --setenv PATH /usr/bin:/bin \
 --setenv LC_ALL C --setenv HOME /tmp --bind "$PWD" /work --chdir /work \
 /bin/bash -ec '
  set -o pipefail
  zstd -dc tool.tar.zst | tar -xOf - rattle/bazel-out/k8-fastbuild/bin/external/rattle+/rattle > compiler
  chmod +x compiler
  tar xzf rattle.tgz -C lib --strip-components=3 rattle-3237c1496bb7566637d2bacf51c67d8c984d4e56/rattle/library
  tar xzf source.tgz -C pkg --strip-components=1
  cd pkg
  RATTLE=/work/compiler RATTLE_LIBRARY=/work/lib sh tools/arena-build.sh
 '
test -x pkg/orleans
sha256sum pkg/orleans
