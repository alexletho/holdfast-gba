#!/bin/bash
# Builds the 3DS app; accepts make targets, e.g. `3ds/tools/build.sh script` or `build.sh stress`.
# `build.sh cia` builds the normal game and packs it as 3ds/holdfast.cia (installable with FBI): the home-menu banner
# (3ds/cia/banner.png, drawn by `ART3DS_BANNER=... Art3DS`) and its jingle (rendered here by 3ds/tools/jingle.c with the
# game's synth) go through bannertool, then makerom packs the ELF, the icon (holdfast.smdh), the banner and romfs/ with
# 3ds/cia/holdfast.rsf. bannertool and makerom are looked for in $HOLDFAST_3DS_TOOLS (default
# ~/Library/Application Support/holdfast-3ds-tools), then on the PATH.
# devkitPro's make cannot handle spaces in paths, so a repo path with spaces is built from a space-free mirror.
set -u
root="$(cd "$(dirname "$0")/../.." && pwd)"
export DEVKITPRO="${DEVKITPRO:-/opt/devkitpro}"
export DEVKITARM="${DEVKITARM:-$DEVKITPRO/devkitARM}"

cia=0
if [ "${1:-}" = "cia" ]; then cia=1; shift; fi

case "$root" in
*" "*)
    tmp="${TMPDIR:-/tmp}"
    mirror="${tmp%/}/holdfast-3ds-build"
    mkdir -p "$mirror"
    rsync -a --delete --exclude build --exclude build-script --exclude build-stress --exclude '*.3dsx' --exclude '*.smdh' --exclude '*.elf' \
        --exclude '*.cia' --exclude '*.bnr' \
        "$root/3ds" "$root/source" "$root/tests" "$mirror/" || exit 1
    work="$mirror/3ds"
    (cd "$work" && make "$@") || exit $?
    # Only after a successful make: copy back what it left (none after `clean`), and report a failed copy.
    shopt -s nullglob
    out=("$work/"*.3dsx "$work/"*.smdh)
    if [ ${#out[@]} -gt 0 ]; then cp -f "${out[@]}" "$root/3ds/" || exit 1; fi
    ;;
*)
    work="$root/3ds"
    (cd "$work" && make "$@") || exit $?
    ;;
esac
[ "$cia" = 1 ] || exit 0

# --- The .cia ---
tools="${HOLDFAST_3DS_TOOLS:-$HOME/Library/Application Support/holdfast-3ds-tools}"
find_tool() { if [ -x "$tools/$1" ]; then echo "$tools/$1"; elif command -v "$1" >/dev/null; then command -v "$1"; else return 1; fi; }
bannertool="$(find_tool bannertool)" || { echo "build.sh cia: bannertool not found (in $tools or on the PATH)" >&2; exit 1; }
makerom="$(find_tool makerom)" || { echo "build.sh cia: makerom not found (in $tools or on the PATH)" >&2; exit 1; }
for f in "$work/holdfast.elf" "$work/holdfast.smdh" "$work/romfs" "$root/3ds/cia/banner.png" "$root/3ds/cia/holdfast.rsf"; do
    [ -e "$f" ] || { echo "build.sh cia: missing $f" >&2; exit 1; }
done
stage="$work/build-cia"
mkdir -p "$stage" || exit 1
cc -std=c99 -O2 -Wall -DHOLDFAST_3DS -I"$root/source" -I"$root/3ds/source" "$root/3ds/tools/jingle.c" "$root/3ds/source/synth.c" \
    "$root/3ds/source/sfx_data.c" "$root/3ds/source/music_data.c" -lm -o "$stage/jingle" || exit 1
"$stage/jingle" "$stage/jingle.wav" || exit 1
cp -f "$root/3ds/cia/banner.png" "$root/3ds/cia/holdfast.rsf" "$stage/" || exit 1
"$bannertool" makebanner -i "$stage/banner.png" -a "$stage/jingle.wav" -o "$stage/banner.bnr" || exit 1
# makerom reads RomFs RootPath (romfs) relative to its working directory, so it runs in the build folder.
(cd "$work" && "$makerom" -f cia -o "$stage/holdfast.cia" -target t -exefslogo -elf holdfast.elf -rsf "$stage/holdfast.rsf" \
    -icon holdfast.smdh -banner "$stage/banner.bnr") || exit 1
cp -f "$stage/holdfast.cia" "$root/3ds/holdfast.cia" || exit 1
echo "built $root/3ds/holdfast.cia"
