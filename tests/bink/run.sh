#!/usr/bin/env bash
set -euo pipefail

# Host test of the Bink decoder (retro68/third_party/bink): bink_test
# decodes the front-end movies of the user's data (WESTLOGO.BIK from
# movies01.mix, RA2TS_L.BIK and RA2TS_S.BIK from language.mix) and
# compare.py checks every picture byte against FFmpeg's decode of the same
# file and the audio against FFmpeg's (float transform, so a SNR bound).
# Needs ffmpeg on the host. Output goes to $BINK_TEST_OUT (default: a temp
# dir), never into the repository.
#
#   tests/bink/run.sh

ROOT=$(CDPATH= cd -- "$(dirname -- "$0")/../.." && pwd)
. "$ROOT/tools/local-env.sh"
OUT="${BINK_TEST_OUT:-${TMPDIR:-/tmp}/ra2-bink-test}"
mkdir -p "$OUT"
B="$ROOT/retro68/third_party/bink"
DATA="${RA2_INSTALL_DIR:?RA2_INSTALL_DIR not set (local.env)}"

# FFmpeg's files build without warnings flags, as in the Mac build.
gcc -m32 -O2 -std=gnu99 -w -I"$B/compat" -I"$B" -c "$B/bink.c" -o "$OUT/bink.o"
gcc -m32 -O2 -std=gnu99 -w -I"$B/compat" -I"$B" -c "$B/binkdsp.c" -o "$OUT/binkdsp.o"
gcc -m32 -O2 -std=gnu99 -w -I"$B/compat" -I"$B" -c "$B/compat/ffcompat.c" -o "$OUT/ffcompat.o"
gcc -m32 -O2 -std=gnu99 -Wall -Wextra -Wno-unused-parameter -I"$B/compat" -I"$B" \
    "$ROOT/tests/bink/bink_test.c" "$B/bink_api.c" "$B/binkaudio.c" \
    "$OUT/bink.o" "$OUT/binkdsp.o" "$OUT/ffcompat.o" -lm -o "$OUT/bink_test"

mix_of() {
    case "$1" in WESTLOGO.BIK) echo movies01.mix ;; *) echo language.mix ;; esac
}

status=0
for name in WESTLOGO.BIK RA2TS_L.BIK RA2TS_S.BIK; do
    archive=$(find "$DATA" -maxdepth 1 -iname "$(mix_of "$name")" | head -1)
    python3 -I "$ROOT/tools/ra2_mix.py" extract "$archive" "$name" "$OUT" >/dev/null
    file="$OUT/$name"
    echo "== $name"
    "$OUT/bink_test" "$file" "$OUT/$name.yuv" "$OUT/$name.pcm"
    read -r w h < <(ffprobe -v error -select_streams v:0 -show_entries stream=width,height -of csv=p=0 "$file" | tr ',' ' ')
    ffmpeg -v error -y -i "$file" -map 0:v:0 -f rawvideo -pix_fmt yuv420p "$OUT/$name.ref.yuv"
    if ffprobe -v error -select_streams a:0 -show_entries stream=index -of csv=p=0 "$file" | grep -q .; then
        ffmpeg -v error -y -i "$file" -map 0:a:0 -f s16le -acodec pcm_s16le "$OUT/$name.ref.pcm"
    else
        : > "$OUT/$name.ref.pcm"
    fi
    python3 -I "$ROOT/tests/bink/compare.py" "$OUT/$name.yuv" "$OUT/$name.ref.yuv" "$w" "$h" \
        "$OUT/$name.pcm" "$OUT/$name.ref.pcm" || status=1
done
exit $status
