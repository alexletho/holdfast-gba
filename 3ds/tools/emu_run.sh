#!/bin/bash
# Usage: emu_run.sh [--fresh] <script-file> <out-dir>
# --fresh: delete the save (save.dat and save.dat.tmp) on the emulator's SD card first, so the app starts with no run.
# Runs the script build (holdfast_script.3dsx, from `3ds/tools/build.sh script`) in the Azahar emulator, waits for the
# script to finish, quits the emulator and copies the screenshots (BMP) into <out-dir>.
set -u
fresh=0
if [ $# -ge 1 ] && [ "$1" = "--fresh" ]; then fresh=1; shift; fi
if [ $# -ne 2 ]; then echo "usage: $0 [--fresh] <script-file> <out-dir>" >&2; exit 2; fi
here="$(cd "$(dirname "$0")" && pwd)"
source "$here/emu.env"
script="$1"; out="$2"
app="$here/../holdfast_script.3dsx"
[ -f "$app" ] || { echo "missing $app (run: 3ds/tools/build.sh script)" >&2; exit 2; }

data="$SDMC/3ds/Holdfast"
mkdir -p "$data/shots" || exit 1
mkdir -p "$out" || { echo "cannot create $out" >&2; exit 1; }
rm -f "$data/errors.txt" "$data/done.txt" "$data/script.txt" "$data/shots/"*.bmp
if [ $fresh -eq 1 ]; then
    rm -f "$data/save.dat" "$data/save.dat.tmp" || exit 1
    [ ! -e "$data/save.dat" ] && [ ! -e "$data/save.dat.tmp" ] || { echo "cannot remove the save in $data" >&2; exit 1; }
fi
cp "$script" "$data/script.txt"

"$AZAHAR" "$app" >/dev/null 2>&1 &
emu=$!
status=1
for _ in $(seq 1 "${EMU_WAIT_TENTHS:-600}"); do   # up to 60 s (EMU_WAIT_TENTHS: tenths of a second, for a long script)
    if [ -f "$data/done.txt" ]; then status=0; break; fi
    sleep 0.1
done
kill "$emu" 2>/dev/null
sleep 1
kill -0 "$emu" 2>/dev/null && kill -9 "$emu" 2>/dev/null
wait "$emu" 2>/dev/null
if [ $status -ne 0 ]; then echo "timed out waiting for done.txt" >&2; exit 1; fi
if [ -f "$data/errors.txt" ]; then
    echo "script mode reported errors:" >&2; cat "$data/errors.txt" >&2; exit 1
fi
# Every distinct shot name in the script must land in <out-dir>.
names=$(grep -v '^#' "$data/script.txt" | tr -s ' \t\r' '\n\n\n' | grep '^shot:' | sed 's/^shot://' | sort -u)
for n in $names; do
    cp "$data/shots/$n.bmp" "$out/" || { echo "failed to copy $n.bmp to $out" >&2; exit 1; }
    [ -f "$out/$n.bmp" ] || { echo "$n.bmp missing from $out" >&2; exit 1; }
done
exit 0
