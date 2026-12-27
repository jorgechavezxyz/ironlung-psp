#!/bin/bash
# build_mac.sh: "Iron Lung PSP Converter.app" for this Mac's processor -> dist/, also as a zip. Needs .venv-build (Python 3.12 with tkinter; pip install -r requirements.txt pyinstaller) and bin/macos-<arm64 or x64>/ffmpeg (a static build with libmp3lame)
set -e; cd "$(dirname "$0")"; A=$(uname -m); [ "$A" = x86_64 ] && A=x64
.venv-build/bin/python -m PyInstaller --noconfirm --clean --log-level WARN --distpath dist --workpath build converter.spec
codesign --force --deep --sign - "dist/Iron Lung PSP Converter.app"      # signed without an Apple account: the first start asks for confirmation
(cd dist && rm -rf IronLungConverter && rm -f "IronLungConverter-macos-$A.zip" && ditto -c -k --keepParent "Iron Lung PSP Converter.app" "IronLungConverter-macos-$A.zip"); du -sh dist/*
