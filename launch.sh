#!/bin/sh
cd "$(dirname "$0")" || exit 1
export PATCH_SAVE="${SHARED_USERDATA_PATH:-/mnt/SDCARD/.userdata/shared}/PATCH.dat"

# every LED solid red while PATCH runs; the previous settings come back on exit
L=/sys/class/led_anim
OLD=/tmp/patch-leds
if [ -d $L ]; then
  : > $OLD
  for z in lr l r m f1 f2 rear; do             # lr first: writing it also sets l and r
    for f in $L/effect_rgb_hex_$z $L/effect_$z; do
      [ -f $f ] && echo "$f $(cat $f)" >> $OLD
    done
  done
  for z in l r lr m f1 f2 rear; do
    echo "FF0000 " > $L/effect_rgb_hex_$z 2>/dev/null
    echo 4 > $L/effect_$z 2>/dev/null          # 4 = static
  done
fi

./patch.elf --fullscreen > log.txt 2>&1

if [ -f $OLD ]; then                           # "lr" again at the end: it is what sets both sticks
  { cat $OLD; grep '_lr ' $OLD; } | while read f v; do echo "$v" > $f 2>/dev/null; done
fi
