#!/bin/bash
# update_payload.sh: takes the PSP program (no game content in it) and our two recordings for its self-test from the last build (../build_psp.sh)
set -e; cd "$(dirname "$0")"; B=../build/obj_psp; mkdir -p payload; cp $B/test.prx payload/DATA.PSP; cp $B/test.SFO payload/PARAM.SFO; cp ../build/psp/IRONLUNG/data/test_*.rec payload/; ls -la payload
