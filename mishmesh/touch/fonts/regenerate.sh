#!/bin/sh
# Rebuilds the LVGL font atlases from the vendored TTFs. Sizes and weights
# follow docs/superpowers/specs/2026-11-25-touch-theme.md.
# Needs Node; run from anywhere.
set -e
cd "$(dirname "$0")"
CONV="npx --yes lv_font_conv@1.5.3"
TEXT="0x20-0x7E,0xA0-0x17F,0x400-0x45F,0x490-0x491,0x2013-0x2026"
DIGITS="0x20,0x2E,0x30-0x3A"
# Lucide 0.460.0 codepoints, in theme Icon order.
ICONS="0xE11A,0xE19F,0xE115,0xE105,0xE072,0xE073,0xE141,0xE060,0xE1B8,0xE059,0xE05B,0xE05A,0xE057,0xE44C,0xE05E,0xE1B2,0xE03A,0xE1A4,0xE409,0xE296,0xE1E0,0xE1AD,0xE1AC,0xE146,0xE08B,0xE038,0xE0E2,0xE158,0xE0FE,0xE071,0xE1B4,0xE156,0xE0EB,0xE0B2,0xE1E4,0xE070,0xE17C,0xE122,0xE1AB,0xE17A,0xE155,0xE0AD,0xE1A2,0xE49C,0xE0A5,0xE1AE,0xE5FC,0xE5FD,0xE5FE,0xE1AF,0xE10F,0xE149,0xE140,0xE132,0xE0D6,0xE14C,0xE05D,0xE29A,0xE20A,0xE61C,0xE15C,0xE4A8,0xE2CB,0xE547,0xE114,0xE183,0xE144,0xE14A,0xE235,0xE186,0xE226"

text() { # name ttf size
  $CONV --bpp 4 --size "$3" --no-compress --format lvgl --font "$2" -r "$TEXT" --lv-font-name "$1" -o "$1.c"
}
text inter_caption Inter-Regular.ttf 11
text inter_small Inter-Regular.ttf 12
text inter_body Inter-Regular.ttf 14
text inter_body_strong Inter-SemiBold.ttf 14
text inter_title Inter-SemiBold.ttf 18
$CONV --bpp 4 --size 52 --no-compress --format lvgl --font Inter-Medium.ttf -r "$DIGITS" --lv-font-name inter_display -o inter_display.c
$CONV --bpp 4 --size 34 --no-compress --format lvgl --font Inter-Medium.ttf -r "$DIGITS" --lv-font-name inter_numeral -o inter_numeral.c
$CONV --bpp 4 --size 10 --no-compress --format lvgl --font Inter-SemiBold.ttf -r "$DIGITS" --lv-font-name inter_badge -o inter_badge.c
for s in 14 16 18 24; do
  $CONV --bpp 4 --size $s --no-compress --format lvgl --font Lucide.ttf -r "$ICONS" --lv-font-name lucide_$s -o lucide_$s.c
done
# 32 px holds only the app icons (Chat, Users, Radio, Clock, Activity, Gamepad, Settings, Info).
APP_ICONS="0xE11A,0xE1A4,0xE146,0xE08B,0xE038,0xE0E2,0xE158,0xE0FE"
$CONV --bpp 4 --size 32 --no-compress --format lvgl --font Lucide.ttf -r "$APP_ICONS" --lv-font-name lucide_32 -o lucide_32.c
