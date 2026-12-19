#!/usr/bin/env bash
set -euo pipefail
root=$(pwd)
out=$root/shots
mkdir -p "$out" "$root/pbw"
cd watchface

names=(globe ringed geodesic dots bands moon)
for p in 1 2 3 4 5 6; do
  pebble clean >/dev/null
  ORBITAL_DEMO=$p pebble build >/dev/null
  cp build/watchface.pbw "$root/pbw/${names[$((p - 1))]}.pbw"
done
pebble clean >/dev/null
pebble build >/dev/null
cp build/watchface.pbw "$root/pbw/live.pbw"
find build -name 'message_keys.auto.c' -exec cat {} \;

jobs=(
  "$root/pbw/globe.pbw=07:42=morning"
  "$root/pbw/globe.pbw=13:52=meeting-soon"
  "$root/pbw/globe.pbw=19:30=free-evening"
  "$root/pbw/globe.pbw=23:17=night"
)
jobs+=("$root/pbw/live.pbw=08:12=live-message=sample")
for n in ringed geodesic dots bands moon; do
  jobs+=("$root/pbw/$n.pbw=07:42=planet-$n-day" "$root/pbw/$n.pbw=21:10=planet-$n-night")
done

qemu=$(find "$HOME/.local/share/pebble-sdk" -name qemu-pebble -type f | head -1)
export PATH="$(dirname "$qemu"):$PATH"
"$(uv tool dir)/pebble-tool/bin/python" "$root/ci/shots.py" "$out" "${jobs[@]}"
pebble kill || true
