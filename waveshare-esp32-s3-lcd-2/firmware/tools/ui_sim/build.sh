#!/bin/sh
# Renders the screen pages on a PC (Linux) into p0..p9.ppm using the firmware's own ui.cpp + LovyanGFX.
# Needs one normal PlatformIO build first (it fetches LovyanGFX into the libdeps folder).
# usage: sh build.sh [path to LovyanGFX/src]
set -e
L=${1:-$HOME/.pio-workspaces/office-air-monitor-ws/libdeps/oam_ws/LovyanGFX/src}
for f in $(find "$L/lgfx" -name "*.c"); do gcc -O1 -c "$f" -I"$L" -o "$(basename "$f").o"; done
g++ -std=c++17 -O1 -DLGFX_LINUX_FB -I"$L" sim.cpp ../../src/app/ui.cpp "$L"/lgfx/v1/*.cpp *.c.o -o ui_sim -lpthread
./ui_sim && rm -f *.c.o
