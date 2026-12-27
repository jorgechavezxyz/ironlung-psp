#!/bin/bash
# Copies the game to a connected PSP (USB mode) or memory card. Touches only PSP/GAME/IRONLUNG; log, save and settings there are kept. CARDS=folder: look there instead of /Volumes (for tests)
cd "$(dirname "$0")"; S=build/psp/IRONLUNG; C=(); for v in "${CARDS:-/Volumes}"/*; do [ -d "$v/PSP/GAME" ] && C+=("$v"); done
[ ${#C[@]} = 1 ] || { echo "Found ${#C[@]} memory cards with a PSP/GAME folder; connect exactly one."; exit 1; }; [ -f $S/EBOOT.PBP ] || { echo "Build first: ./build_psp.sh"; exit 1; }
D="${C[0]}/PSP/GAME/IRONLUNG"; mkdir -p "$D/data/music" && cp -X $S/data/*.bin $S/data/*.rec "$D/data/" && cp -X $S/data/music/* "$D/data/music/" && cp -X $S/EBOOT.PBP "$D/" || { echo "COPYING FAILED"; exit 1; }
find "$D" -name "._*" -type f -delete      # helper files that macOS puts beside every copy; the PSP has no use for them
sync; (cd $S; find . -type f) | while read -r f; do cmp "$S/$f" "$D/$f" || exit 1; done || { echo "THE COPY IS DIFFERENT"; exit 1; }; echo "Copied and compared: $D"; echo "Eject the card before unplugging it."
