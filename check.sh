#!/bin/sh
set -eu
fw=$(realpath "$1")
node build.mjs "$fw"
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
# Only link the firmware routines used by the app, including UI_FormatFreq.
cc -std=c11 -Wall -Wextra -Werror -ffunction-sections -Wl,--gc-sections -I"$fw/src" test.c \
    "$fw/src/ui/font.c" "$fw/src/ui/icons.c" "$fw/src/ui/screen_main.c" -o "$tmp/test"
(cd "$tmp" && ./test)
for page in radio codes radio-rx codes-tx radio-vfo codes-vfo; do
    magick "$tmp/$page.ppm" -strip "$page.png"
done
cp radio.png rally.png
