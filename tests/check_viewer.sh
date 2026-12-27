#!/bin/bash
# check_viewer.sh [port-work folder]: draws the same pictures with the normal and with a memory-checking build; both must finish clean. The window loop runs three seconds without a screen.
cd "$(dirname "$0")/.."; D=${1:-$HOME/port-work/ironlung}/data; T=$(mktemp -d); trap 'rm -rf "$T"' EXIT; mkdir -p build "$T/a" "$T/b" "$T/c"; bad=0
printf 'room room 69 -9.608 -123.53 90 10 65 normal 480 272\nfires room 70.71 -9.608 -123.53 270 0 65 fires 480 272\nnear room 70.9 -10.3 -122.9 200 40 65 emergency 480 272\n' > "$T/list"; cat "$D/shots_photos.txt" >> "$T/list"
printf 'menu far 0 30 0 0 20 55 normal 480 272\n' > "$T/menu"
clang++ -std=c++17 -O1 -g -fsanitize=address,undefined -fno-sanitize-recover=undefined -Iruntime $(sdl2-config --cflags) viewer/main.cpp runtime/raster.cpp runtime/world.cpp -o build/viewer_checked $(sdl2-config --libs) -lz -Wl,-rpath,/opt/homebrew/lib || exit 1
build/viewer "$D" --shots "$T/list" "$T/a" > "$T/a.txt" & p=$!; build/viewer_checked "$D" --shots "$T/list" "$T/b" > "$T/b.txt" 2> "$T/b.err" & q=$!; build/viewer_checked "$D" --scene Menu --shots "$T/menu" "$T/c" > "$T/c.txt" 2> "$T/c.err" & m=$!
SDL_VIDEODRIVER=dummy SDL_RENDER_DRIVER=software build/viewer "$D" > "$T/w.txt" 2>&1 & w=$!
wait $p || { echo "FAILED normal build"; bad=1; }; wait $q || { echo "FAILED checked build"; tail -20 "$T/b.err"; bad=1; }; wait $m || { echo "FAILED menu scene"; tail -20 "$T/c.err"; bad=1; }
sleep 3; if kill -0 $w 2>/dev/null; then kill $w; echo "ok     window loop"; else echo "FAILED window loop"; cat "$T/w.txt"; bad=1; fi; wait $w 2>/dev/null
n=$(ls "$T/a" | wc -l | tr -d ' '); [ "$n" = 13 ] || { echo "FAILED $n of 13 pictures"; bad=1; }; awk '{for(i=1;i<=NF;i++) if($i=="mean" && $(i+1)<1) {print "FAILED black picture:", $1; b=1}} END{exit b}' "$T/a.txt" || bad=1
[ $bad = 0 ] && echo "ok     $n pictures, no memory errors"; exit $bad
