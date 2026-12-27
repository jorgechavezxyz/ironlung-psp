#!/bin/bash
# run_ppsspp.sh [seconds]: runs the automatic test in PPSSPP, silently, and prints its log. Pictures: build/run/*.png. RENDER=software (default, exact) or vulkan, opengl; SMALL=1: as a PSP-1000, REPLAY=dive or crash: a recorded dive instead of the speed test. BREAK=file: damages a file in data. BUILT=folder: another finished game than build/psp/IRONLUNG. SEED=folder: files put beside the program first, such as a save
cd "$(dirname "$0")"; R=build/run/${RENDER:-software}${SMALL:+_small}${PAD:+_$(basename "$PAD" .txt)}${REPLAY:+_$REPLAY}${BREAK:+_broken}${SEED:+_$(basename "$SEED")}; INI=$HOME/.config/ppsspp/PSP/SYSTEM/ppsspp.ini
N=$HOME/.config/ppsspp-iron-${R##*/}; C=$N/.config/ppsspp/PSP/SYSTEM; mkdir -p "$C"; case ${RENDER:-software} in software) S=True; B=vulkan;; *) S=False; B=$RENDER;; esac      # an emulator folder of its own for each kind of run
sed "s/^SoftwareRenderer = .*/SoftwareRenderer = $S/;s/^SoftwareRendererJit = .*/SoftwareRendererJit = False/;s/^PSPModel = .*/PSPModel = $([ -n "$SMALL" ] && echo 0 || echo 1)/" "$INI" > "$C/ppsspp.ini"; G=$N/.config/ppsspp/PSP/GAME/IRONLUNG; mkdir -p "$G" "$R"; rsync -a --delete "${BUILT:-build/psp/IRONLUNG}/" "$G/"; if [ -n "$PAD" ]; then cp "$PAD" "$G/pad.txt"; elif [ -n "$REPLAY" ]; then cp "${WORK:-$HOME/port-work/ironlung}/records/$REPLAY.rec" "$G/data/"; else touch "$G/auto"; fi; [ -n "$BREAK" ] && printf X | dd of="$G/data/$BREAK" bs=1 seek=200000 conv=notrunc 2> /dev/null; [ -n "$SEED" ] && cp "$SEED"/* "$G/"; export SDL_AUDIODRIVER=dummy; rm -f "$R"/*.png "$R"/*.raw
HOME=$N /Applications/PPSSPPSDL.app/Contents/MacOS/PPSSPPSDL --graphics=$B "$G/EBOOT.PBP" > "$R/emulator.log" 2>&1 & P=$!; trap "kill $P 2>/dev/null" EXIT
for i in $(seq 1 $((${1:-90} * 2))); do sleep .5; grep -q "^bye\|cannot load" "$G/log.txt" 2>/dev/null && break; kill -0 $P 2>/dev/null || { echo "PPSSPP quit"; break; }; done; kill $P 2>/dev/null; echo "ran $((i / 2)) s"; cat "$G/log.txt"; cp "$G/log.txt" "$R/"
"${PY:-converter/.venv-build/bin/python}" - "$G" "$R" <<'P'
import glob, os, sys
from PIL import Image
for f in glob.glob(sys.argv[1] + "/*.ppm"): Image.open(f).save(sys.argv[2] + "/" + os.path.basename(f)[:-4] + ".png"); os.remove(f)
P
mv "$G"/*.raw "$R/" 2>/dev/null; rm -f "$G/auto"; grep -q "test finished\|script finished" "$G/log.txt"
