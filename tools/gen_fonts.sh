#!/usr/bin/env bash
# Regenerates components/ui/fonts/*.c from Inter and JetBrains Mono (both SIL OFL 1.1).
# Needs node. Usage: tools/gen_fonts.sh
set -euo pipefail
cd "$(dirname "$0")/.."
work="$(mktemp -d)"
( cd "$work" && npm init -y >/dev/null && npm i -s lv_font_conv@1.5.3 @fontsource/inter@5.3.1 @fontsource/jetbrains-mono@5.3.1 )
inter="$work/node_modules/@fontsource/inter/files"
mono="$work/node_modules/@fontsource/jetbrains-mono/files"
conv="$work/node_modules/.bin/lv_font_conv"
out=components/ui/fonts

# ASCII plus the typographic characters the UI uses: ° · – ’ “ ” … −
TEXT_RANGE="0x20-0x7E,0xB0,0xB7,0x2013,0x2019,0x201C,0x201D,0x2026,0x2212"
# Quote credits also need é and —
CREDIT_RANGE="$TEXT_RANGE,0xE9,0x2014"
BIG_RANGE="0x20,0x2B-0x3A,0x41-0x5A,0x61-0x7A,0xB0,0x2212"

gen() { # name file size range
  "$conv" --font "$2" --size "$3" --bpp 4 --range "$4" --format lvgl --no-compress \
    --lv-include lvgl.h --lv-font-name "$1" -o "$out/$1.c"
}

gen font_inter_700_72 "$inter/inter-latin-700-normal.woff" 72 "$BIG_RANGE"
gen font_inter_700_40 "$inter/inter-latin-700-normal.woff" 40 "$TEXT_RANGE"
gen font_inter_700_32 "$inter/inter-latin-700-normal.woff" 32 "$TEXT_RANGE"
gen font_inter_700_36 "$inter/inter-latin-700-normal.woff" 36 "$TEXT_RANGE"
gen font_inter_700_20 "$inter/inter-latin-700-normal.woff" 20 "$TEXT_RANGE"
gen font_inter_600_28 "$inter/inter-latin-600-normal.woff" 28 "$TEXT_RANGE"
gen font_inter_600_18 "$inter/inter-latin-600-normal.woff" 18 "$TEXT_RANGE"
gen font_inter_600_13 "$inter/inter-latin-600-normal.woff" 13 "$TEXT_RANGE"
gen font_inter_400_18 "$inter/inter-latin-400-normal.woff" 18 "$CREDIT_RANGE"
gen font_inter_400_15 "$inter/inter-latin-400-normal.woff" 15 "$TEXT_RANGE"
gen font_inter_400_14 "$inter/inter-latin-400-normal.woff" 14 "$TEXT_RANGE"
gen font_mono_400_14 "$mono/jetbrains-mono-latin-400-normal.woff" 14 "$TEXT_RANGE"
rm -rf "$work"
ls -la "$out"
