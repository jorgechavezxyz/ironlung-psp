#!/bin/bash
# check_dive.sh dive|crash: the recorded dive must give the same state on the Mac and in PPSSPP, bit for bit, and the same photos
cd "$(dirname "$0")/.."; D=${WORK:-$HOME/port-work/ironlung}; PY=${PY:-converter/.venv-build/bin/python}; n=$1; mkdir -p build/mac; rm -f build/mac/$n*; build/replay "$D/data/psp" $n "$D/records/$n.rec" build/mac > build/mac/$n.txt || exit 1
REPLAY=$n ./run_ppsspp.sh 100 > build/mac/$n.psp.txt || { tail -5 build/mac/$n.psp.txt; exit 1; }; grep "^=" build/mac/$n.txt > build/mac/$n.a; grep "^=" build/mac/$n.psp.txt > build/mac/$n.b; [ -s build/mac/$n.a ] || exit 1; diff build/mac/$n.a build/mac/$n.b | head -8; cmp -s build/mac/$n.a build/mac/$n.b || exit 1
echo "$(wc -l < build/mac/$n.a) states the same;$(grep rules: build/mac/$n.psp.txt)"; [ $n = crash ] || "$PY" tests/compare_photos.py build/mac build/run/software_$n $n
