#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
mkdir -p build/tests
${CC:-gcc} -O1 -g -I. -Ithird_party -fsanitize=address,undefined -fno-omit-frame-pointer \
 -ffunction-sections -fdata-sections tools/test_meta_corrupt.c \
 -Wl,--gc-sections -o build/tests/test_meta_corrupt
ASAN_OPTIONS=detect_leaks=0 UBSAN_OPTIONS=halt_on_error=1 build/tests/test_meta_corrupt

# Damaged audio must fail to open without a double free (crash in 1.5.1).
D=$(mktemp -d); trap 'rm -rf "$D"' EXIT
printf 'just some text, not music\n' > "$D/text.mp3"
: > "$D/empty.mp3"
i=0; while [ $i -lt 2000 ]; do echo '<p>Not found, sorry</p>'; i=$((i+1)); done > "$D/page.mp3"
head -c 50000 /dev/zero > "$D/zeros.mp3"
for e in wav flac ogg opus; do cp "$D/page.mp3" "$D/page.$e"; done
printf 'RIFF\377\377\000\000WAVEfmt ' > "$D/cut.wav"
${CC:-gcc} -O1 -g -DM2D_HOST -I. -Ithird_party -fsanitize=address,undefined -fno-omit-frame-pointer \
 tools/test_decode_corrupt.c ambient.c decode.c meta.c opus_ogg.c radio.c ffaudio.c netclock.c \
 -o build/tests/test_decode_corrupt -lm -ldl -lpthread -lcurl -lz
ASAN_OPTIONS=detect_leaks=0 UBSAN_OPTIONS=halt_on_error=1 build/tests/test_decode_corrupt "$D"/*
