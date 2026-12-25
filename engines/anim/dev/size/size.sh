#!/bin/sh
# Size probe (roadmap rule 5). Usage: dev/size/size.sh <build-dir>
# An app that does not call manito_anim must not grow because it links it.
set -e
here=$(cd "$(dirname "$0")" && pwd)
root=$(cd "$here/../.." && pwd)
out=${1:?build dir (already built with cmake)}
for p in none rate timeline; do
  g++ -std=c++17 -Os -ffunction-sections -fdata-sections -Wl,--gc-sections -s \
    -I"$root/include" "$here/probe_$p.cc" "$out/libmanito_anim.a" -o "$out/probe_$p"
  printf '%-10s %s bytes\n' "$p" "$(stat -c %s "$out/probe_$p")"
done
