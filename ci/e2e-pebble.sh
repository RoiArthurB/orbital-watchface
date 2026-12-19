#!/usr/bin/env bash
set -euo pipefail
qemu=$(find "$HOME/.local/share/pebble-sdk" -name qemu-pebble -type f | head -1)
export PATH="$(dirname "$qemu"):$PATH"
pebble install --emulator basalt "$1"
sleep 5
python3 - <<'PY' >> "$GITHUB_ENV"
import json, os, signal, tempfile
info = json.load(open(os.path.join(tempfile.gettempdir(), "pb-emulator.json")))["basalt"]
emu = next(iter(info.values()))
os.kill(emu["pypkjs"]["pid"], signal.SIGTERM)
print("PEBBLE_PORT=%d" % emu["qemu"]["port"])
print("PEBBLE_MONITOR=%d" % emu["qemu"]["monitor"])
PY
cat "$GITHUB_ENV"
