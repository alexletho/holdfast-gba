#!/bin/bash
# Usage: stress_run.sh <out-dir>
# Runs the stress build (holdfast_stress.3dsx, from `3ds/tools/build.sh stress`) in the Azahar emulator, waits for it to write
# stress.txt (about 80 s of game time plus the setup), quits the emulator and copies stress.txt into <out-dir>.
# EMU_WAIT_TENTHS: how long to wait, in tenths of a second (default 2400 = 240 s).
set -u
if [ $# -ne 1 ]; then echo "usage: $0 <out-dir>" >&2; exit 2; fi
here="$(cd "$(dirname "$0")" && pwd)"
source "$here/emu.env"
out="$1"
app="$here/../holdfast_stress.3dsx"
[ -f "$app" ] || { echo "missing $app (run: 3ds/tools/build.sh stress)" >&2; exit 2; }
data="$SDMC/3ds/Holdfast"
mkdir -p "$data" "$out" || exit 1
rm -f "$data/stress.txt" "$data/stress.txt.tmp"
"$AZAHAR" "$app" >/dev/null 2>&1 &
emu=$!
status=1
for _ in $(seq 1 "${EMU_WAIT_TENTHS:-2400}"); do
    if [ -f "$data/stress.txt" ]; then status=0; break; fi
    sleep 0.1
done
sleep 3   # let the done message be drawn
kill "$emu" 2>/dev/null
sleep 1
kill -0 "$emu" 2>/dev/null && kill -9 "$emu" 2>/dev/null
wait "$emu" 2>/dev/null
if [ $status -ne 0 ]; then echo "timed out waiting for stress.txt" >&2; exit 1; fi
cp "$data/stress.txt" "$out/" || exit 1
exit 0
