#!/bin/sh
# Size probe (roadmap rule 5) for manito_path.
# Usage: dev/size/size.sh <build-dir>
# <build-dir> must be configured with -DMANITO_SIZE_PROBES=ON. An app that
# links manito_path but does not call it must not grow: compare each probe with
# the "none" baseline.
set -e
out=${1:?build dir configured with -DMANITO_SIZE_PROBES=ON}
probes="none flatten svg"
targets=""
for p in $probes; do targets="$targets size_path_$p"; done
cmake --build "$out" --target $targets >/dev/null
bin=$(dirname "$(find "$out" -name size_path_none -type f | head -n 1)")
for p in $probes; do
  printf '%-10s %s bytes\n' "$p" "$(stat -c %s "$bin/size_path_$p")"
done
