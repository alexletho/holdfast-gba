#!/bin/bash
# Fails if the 3DS copy of the GBA sound tables (3ds/source/sfx_data.c) differs from source/sfx.c, or the copy of the
# music tables (3ds/source/music_data.c) differs from source/music.c (every `static const Step` array, SONGS, PITCH, SINE_ROM).
# Compared: every `static const Note` line, the pitch enum, the END/P1/NONE macros, the EFFECTS[] table
# (the 3DS copy is non-static, so a leading `static ` is ignored) and the wave bytes.
# Run from anywhere; `make test3ds` runs it.
set -eu
root="$(cd "$(dirname "$0")/../.." && pwd)"
gba="$root/source/sfx.c"
dst="$root/3ds/source/sfx_data.c"

extract() {
    awk '
        /^static const Note/ { print; next }
        /^enum \{ G2/ { e = 1 }
        e { print; if (/\};/) e = 0; next }
        /^#define (END|P1|NONE)/ { print; next }
        /^(static )?const Effect EFFECTS\[SFX_COUNT\] = \{/ { t = 1; sub(/^static /, "") }
        t { print; if (/^\};/) t = 0; next }
        /^(static )?const (u8|uint8_t) (WAVE|SFX_WAVE)\[16\]/ { sub(/^.*= /, ""); print "WAVE " $0 }
    ' "$1"
}

a="$(extract "$gba")"
b="$(extract "$dst")"
n=$(printf '%s\n' "$a" | grep -c '^static const Note' || true)
if [ "$n" -lt 40 ] || ! printf '%s\n' "$a" | grep -q '^WAVE '; then
    echo "check_tables: found only $n Note arrays (or no wave) in $gba: extraction is broken" >&2
    exit 1
fi
if [ "$a" != "$b" ]; then
    echo "check_tables: 3ds/source/sfx_data.c differs from source/sfx.c:" >&2
    diff <(printf '%s\n' "$a") <(printf '%s\n' "$b") >&2 || true
    exit 1
fi
echo "check_tables: sfx tables match ($n Note arrays)"

# ---- music: source/music.c -> 3ds/source/music_data.c ----
mgba="$root/source/music.c"
mdst="$root/3ds/source/music_data.c"

# The 3DS copy exports SONGS, PITCH and SINE_ROM (no `static`) and spells the types with stdint names.
mextract() {
    awk '
        /^static const Step/ { print; next }
        /^(static )?const (Song SONGS|u32 PITCH|uint32_t PITCH|s8 SINE_ROM|int8_t SINE_ROM)/ { sub(/^static /, ""); gsub(/u32/, "uint32_t"); gsub(/s8 /, "int8_t "); b = 1 }
        b { print; if (/\};/) b = 0 }
    ' "$1"
}

ma="$(mextract "$mgba")"
mb="$(mextract "$mdst")"
m=$(printf '%s\n' "$ma" | grep -c '^static const Step' || true)
if [ "$m" -lt 9 ] || ! printf '%s\n' "$ma" | grep -q '^const Song SONGS' || ! printf '%s\n' "$ma" | grep -q '^const uint32_t PITCH' \
   || ! printf '%s\n' "$ma" | grep -q '^const int8_t SINE_ROM'; then
    echo "check_tables: found only $m Step arrays (or no SONGS/PITCH/SINE_ROM) in $mgba: extraction is broken" >&2
    exit 1
fi
if [ "$ma" != "$mb" ]; then
    echo "check_tables: 3ds/source/music_data.c differs from source/music.c:" >&2
    diff <(printf '%s\n' "$ma") <(printf '%s\n' "$mb") >&2 || true
    exit 1
fi
echo "check_tables: music tables match ($m Step arrays, SONGS, PITCH, SINE_ROM)"
