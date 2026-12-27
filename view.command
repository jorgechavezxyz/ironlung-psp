#!/bin/bash
cd "$(dirname "$0")"; [ -x build/viewer ] || ./build_mac.sh; exec ./build/viewer "$HOME/port-work/ironlung/data" "$@"
