#!/bin/bash
# Generate the Inter UI fonts in src/fonts from the official Inter release.
# Needs Docker (runs lv_font_conv in a node container). Re-run to change sizes.
set -euo pipefail
REPO="$(cd "$(dirname "$0")/.." && pwd)"
VER=4.1
WORK="$(mktemp -d)"
trap 'rm -rf "$WORK"' EXIT

curl -fsSL -o "$WORK/inter.zip" "https://github.com/rsms/inter/releases/download/v$VER/Inter-$VER.zip"
(cd "$WORK" && unzip -q inter.zip 'extras/ttf/Inter-Regular.ttf' 'extras/ttf/Inter-Medium.ttf' 'extras/ttf/Inter-SemiBold.ttf' 'LICENSE.txt')
cp "$WORK/LICENSE.txt" "$REPO/src/fonts/Inter-LICENSE.txt"

# Basic Latin, Latin-1, Latin Extended-A, Cyrillic, and the punctuation the UI uses
# (non-breaking hyphen, en/em dash, quotes, bullet, ellipsis, middle dot, degree).
RANGE="0x20-0x7E,0xA0-0x17F,0x400-0x45F,0x2010-0x2014,0x2018-0x201D,0x2022,0x2026,0xB7,0xB0"

# weight:size pairs for the design's two type scales: 1920x1080 (Goggle, Goggle 2)
# and 1280x720 (BoxPro). The linker drops sizes a target does not use.
FONTS="Regular:15 Regular:17 Regular:19 Regular:21 Medium:15 Medium:17 Medium:19 Medium:21 SemiBold:26 SemiBold:36
       Regular:16 Regular:18 Medium:13 Medium:18 SemiBold:22"
for f in $FONTS; do
  w="${f%%:*}"; s="${f##*:}"
  name="inter_$(echo "$w" | tr 'A-Z' 'a-z')_$s"
  docker run --rm -v "$WORK:/w" -v "$REPO/src/fonts:/out" node:22-slim \
    npx -y lv_font_conv@1.5.2 --no-compress --bpp 4 --size "$s" --format lvgl \
      --font "/w/extras/ttf/Inter-$w.ttf" -r "$RANGE" \
      --lv-include lvgl/lvgl.h -o "/out/$name.c" >/dev/null
  echo "$name"
done
