#!/bin/sh
# Compiles both on-device UIs to WebAssembly for the site, into public/sim/.
# Needs emcc on the PATH and an LVGL 9.6 checkout; PlatformIO leaves one in
# .pio/libdeps once a Wio Tracker L2 mishmesh env has been built.
#   sh mishmesh/site/sim/build.sh [button|touch]
set -e
cd "$(dirname "$0")/../../.."

SIM=mishmesh/site/sim
OUT=mishmesh/site/public/sim
LVGL=${LVGL_DIR:-.pio/libdeps/Wio_Tracker_L2_companion_radio_ble_mishmesh/lvgl}
OBJ=${SIM_OBJ_DIR:-.pio/build/site-sim}
MM=$(sed -n 's/^#define MISHMESH_VERSION "\(.*\)"/\1/p' mishmesh/Version.h)
MC=$(sed -n 's/^ *#define FIRMWARE_VERSION *"\(.*\)"/\1/p' examples/companion_radio/MyMesh.h)
mkdir -p "$OUT"

COMMON="-Oz -funsigned-char -DSIM_MM_VERSION=$MM -DSIM_MC_VERSION=$MC \
  -I $SIM/shim -I $SIM -I src -I src/helpers -I . -I test/mocks -I mishmesh \
  -I mishmesh/text/mcufont -I mishmesh/text/fonts -I mishmesh/vendor/qrcode \
  -Wno-deprecated-declarations"

# compile <objdir> <flags> <files...>
compile() {
  dir=$1; flags=$2; shift 2
  mkdir -p "$dir"
  for f in "$@"; do
    [ -e "$f" ] || continue
    o="$dir/$(echo "$f" | tr "/." "__").o"
    [ "$o" -nt "$f" ] && [ -z "$FORCE" ] && continue
    case "$f" in *.c) std=-std=gnu11 ;; *) std=-std=gnu++17 ;; esac
    echo "$std $flags -c $f -o $o"
  done | xargs -P 8 -L 1 emcc
}

link() {
  em++ -Oz "$1"/*.o -o "$OUT/$2.js" -sMODULARIZE -sEXPORT_ES6 -sENVIRONMENT=web,node \
    -sALLOW_MEMORY_GROWTH -sSTACK_SIZE=262144 -sFILESYSTEM=0 -sEXPORTED_FUNCTIONS=_malloc,_free \
    -sEXPORTED_RUNTIME_METHODS=ccall,HEAPU8
  ls -l "$OUT/$2.js" "$OUT/$2.wasm"
}

SHARED="mishmesh/core/*.cpp mishmesh/text/*.cpp mishmesh/text/mcufont/*.c mishmesh/text/fonts/*.c \
  mishmesh/vendor/qrcode/*.c mishmesh/sound/RtttlSource.cpp mishmesh/sound/ScoreSource.cpp \
  mishmesh/sound/ToneSequencer.cpp mishmesh/sound/SoundEngine.cpp mishmesh/sound/Sounds.cpp \
  src/helpers/ui/MomentaryButton.cpp"
SHARED=$(ls $SHARED | grep -v ExtraFsMsgBackend)

if [ "$1" != touch ]; then
  compile "$OBJ/button" "$COMMON -I examples/companion_radio/ui-mishmesh -DUI_HAS_JOYSTICK -I mishmesh/arduboy \
    -I mishmesh/arduboy/arduboy2 -I mishmesh/applets/game2048/game" \
    $SHARED mishmesh/widgets/*.cpp mishmesh/applets/*.cpp mishmesh/applets/settings/*.cpp \
    mishmesh/games/*.cpp mishmesh/arduboy/*.cpp mishmesh/arduboy/arduboy2/*.cpp \
    mishmesh/applets/game2048/*.cpp mishmesh/applets/game2048/game/*.cpp \
    examples/companion_radio/ui-mishmesh/MonoShell.cpp $SIM/sim_main.cpp
  link "$OBJ/button" button
fi

if [ "$1" != button ]; then
  TOUCH=$(ls mishmesh/touch/*.cpp mishmesh/touch/emoji/*.cpp mishmesh/touch/fonts/*.c | grep -v -e LvPort.cpp -e ScrollShift.cpp -e ScreenSlide.cpp)
  FLAGS="$COMMON -I examples/companion_radio/ui-mishmesh -DMISHMESH_TOUCH_UI -DLV_CONF_INCLUDE_SIMPLE -DLV_LVGL_H_INCLUDE_SIMPLE -I mishmesh/touch -I $LVGL -I $LVGL/src"
  compile "$OBJ/touch" "$FLAGS" $SHARED mishmesh/games/Board2048.cpp $TOUCH \
    mishmesh/applets/settings/SettingsText.cpp mishmesh/applets/settings/RadioDraft.cpp \
    mishmesh/applets/settings/SetupDraft.cpp mishmesh/applets/settings/RadioFormat.cpp \
    mishmesh/applets/settings/RadioPresets.cpp $SIM/LvPortWeb.cpp $SIM/sim_main.cpp \
    $(find "$LVGL/src" -name '*.c')
  link "$OBJ/touch" touch
fi
