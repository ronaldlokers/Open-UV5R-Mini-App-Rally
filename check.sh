#!/bin/sh
set -eu
fw=$(realpath "$1")
node build.mjs "$fw"
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
cc -std=c11 -Wall -Wextra -Werror -I"$fw/src" test.c "$fw/src/ui/font.c" "$fw/src/ui/icons.c" -o "$tmp/test"
(cd "$tmp" && ./test)
for page in radio codes radio-rx codes-tx; do
    magick "$tmp/$page.ppm" -strip "$page.png"
done
