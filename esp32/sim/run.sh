#!/bin/sh
# Builds the UI for the PC and writes screenshots to sim/shots/ (PNG). Usage: sim/run.sh [filter]
# Needs a built PlatformIO tree first (pio run -e full) for LVGL, ArduinoJson and the Arduino core sources.
set -e
cd "$(dirname "$0")"
E=..
LV=$E/.pio/libdeps/full/lvgl
AJ=$E/.pio/libdeps/full/ArduinoJson/src
CORE=${CORE:-$HOME/.platformio/packages/framework-arduinoespressif32/cores/esp32}
mkdir -p obj/lvgl shots
INC="-I shim -idirafter $CORE -I $E/include -I $E/src -I $LV -I $LV/src -I $AJ -I ."
DEF="-DLV_CONF_INCLUDE_SIMPLE -DLV_LVGL_H_INCLUDE_SIMPLE -DSIM"
if [ ! -f obj/lvgl.a ]; then
  for f in $(find $LV/src -name '*.c'); do
    o=obj/lvgl/$(echo ${f#$LV/} | tr / _).o
    gcc -O1 -w $DEF $INC -c $f -o $o &
    [ $(jobs -p | wc -l) -ge 8 ] && wait
  done
  wait
  ar rcs obj/lvgl.a obj/lvgl/*.o
fi
SRC="$E/src/models.cpp $E/src/drills.cpp $E/src/drill_art.cpp $E/src/ui.cpp $E/src/intro.cpp $E/src/kit.cpp $E/src/safe.cpp $E/src/scan_types.cpp $E/src/logbook.cpp $E/src/ui_common.cpp $(ls $E/src/page_*.cpp) $E/src/font_*.c"
mkdir -p obj/core && cp $CORE/WString.cpp $CORE/Print.cpp $CORE/stdlib_noniso.c obj/core/
gcc -O1 -w $DEF $INC -c obj/core/stdlib_noniso.c -o obj/noniso.o
for f in $SRC obj/core/WString.cpp obj/core/Print.cpp stubs.cpp sim_main.cpp; do
  case $f in *.c) gcc -O1 -w $DEF $INC -c $f -o obj/$(basename $f).o & ;;
             *) g++ -std=gnu++17 -O1 -w $DEF $INC -c $f -o obj/$(basename $f).o & ;; esac
  [ $(jobs -p | wc -l) -ge 8 ] && wait
done
wait
g++ -o obj/sim obj/*.o obj/lvgl.a -lm
rm -f shots/*.ppm shots/*.png
./obj/sim shots "$1"
python3 -c "
import glob
from PIL import Image
for p in glob.glob('shots/*.ppm'):
    Image.open(p).save(p[:-4]+'.png')
"
rm -f shots/*.ppm
