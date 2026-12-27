#!/bin/bash
# build_mac.sh: build the data viewer (build/viewer) the comparison of the packed data with it (build/compare) the test pilot (build/pilot) and the player of recorded dives (build/replay), and the checks of the rules (build/rules). Needs Homebrew's sdl2.
set -e; cd "$(dirname "$0")"; mkdir -p build; F="-std=c++17 -O3 -ffast-math -fno-finite-math-only -Wall -Wextra -Wno-parentheses -Iruntime"
clang++ $F $(sdl2-config --cflags) viewer/main.cpp runtime/raster.cpp runtime/world.cpp -o build/viewer $(sdl2-config --libs) -lz & a=$!
clang++ $F tests/compare.cpp runtime/shade.cpp runtime/raster.cpp runtime/world.cpp runtime/room.cpp runtime/walk.cpp runtime/photo.cpp -o build/compare -lz & b=$!; 
# the rules (dive, walk) are built without -ffast-math, so that they give the same bits everywhere
clang++ -std=c++17 -O2 -ffp-contract=off -fno-math-errno -Wall -Wextra -Wno-parentheses -Iruntime tests/pilot.cpp runtime/dive.cpp runtime/walk.cpp runtime/room.cpp -o build/pilot & c=$!
clang++ $F tests/terminal.cpp runtime/terminal.cpp -o build/terminal
for f in dive walk; do clang++ -std=c++17 -O2 -ffp-contract=off -fno-math-errno -Wall -Wextra -Wno-parentheses -Iruntime -c runtime/$f.cpp -o build/$f.o; done; clang++ $F tests/replay.cpp build/dive.o build/walk.o runtime/room.cpp runtime/photo.cpp -o build/replay; clang++ $F tests/rules.cpp build/dive.o build/walk.o runtime/room.cpp -o build/rules; clang++ -std=c++17 -O2 -ffp-contract=off -fno-math-errno -Wall -Wextra -Wno-parentheses -Iruntime -I/opt/homebrew/include tests/hear.cpp runtime/sound.cpp runtime/music.cpp build/dive.o build/walk.o runtime/room.cpp -L/opt/homebrew/lib -lmpg123 -o build/hear; wait $a; wait $b; wait $c; echo built
