# Iron Lung on PSP

An unofficial port of Iron Lung to the Sony PSP. It runs on a real PSP and holds the whole game.
**You need your own copy of the game (Windows).** Nothing of the game is in this project; the converter makes the PSP version out of your copy, on your computer.

## Make the PSP version from your copy
1. Download the converter from the [releases](../../releases) (Windows, or Mac with Apple or Intel chip), unpack the zip completely and open it (or from source: see below).
2. *Game folder*: the folder that has `Iron Lung.exe` in it.
3. *Save to*: your PSP's memory card (PSP connected in USB mode, or the card in a reader), or any folder.
4. *Convert*. It takes about a minute and needs about 330 MB of free space while it works, 30 MB on the card.
5. Saved to a folder instead of the card? Copy the folder `PSP` from there to the card and let it merge with the one already there.
6. Eject the card. On the PSP: Game > Memory Stick > Iron Lung. The PSP needs custom firmware, as for all homebrew.

Your game folder is only read. Converting again to the same card replaces the game and keeps saves and settings.
The first start of the Mac app: right-click > Open, since it is not signed with an Apple account; if there is no such button: System Settings > Privacy & Security > Open Anyway. On Windows: More info > Run anyway.
Please do not pass on the folder it makes: that is the game itself.

**If it does not work:** the message says why. "Another version": the port was made for the version built with Unity 2021.1; the lines in the window's log say which step stopped.

### From source, or without a window
Python 3.12 with tkinter, a C++ compiler (Mac: `xcode-select --install`), and ffmpeg with libmp3lame:

    python3 -m venv converter/.venv-build
    converter/.venv-build/bin/pip install -r converter/requirements.txt
    converter/.venv-build/bin/python converter/converter.py
    converter/.venv-build/bin/python converter/converter.py --game "path/to/Iron Lung" --out "path/to/card"

`converter/build_mac.sh` makes the Mac app (needs `pyinstaller` too); `.github/workflows/converter.yml` makes the ones for Windows and Intel Macs.
After changing the PSP program: `./build_psp.sh`, then `converter/update_payload.sh`.
A new release: raise the version in `converter/converter.py` and `converter/converter.spec`, bring `converter/RELEASE.md` up to date, push, then push a tag such as `v1.1`. It is published only when all three versions were built and passed their self-test.

# For work on the port
Plan: [PLAN.md](PLAN.md). Findings and measurements: [RESULTS.md](RESULTS.md).
What is taken out of the game stays in `~/port-work/ironlung` and is never committed. `python` below: `converter/.venv-build/bin/python -B`.

## Commands
| | |
|---|---|
| `python tools/extract.py "<game folder>" ~/port-work/ironlung` | The installed game -> `~/port-work/ironlung/game` (scenes, meshes, pictures, sounds, texts) |
| `python tools/export_data.py` | These -> `~/port-work/ironlung/data` |
| `python tests/check_data.py` | Is the exported data complete and sensible? (`--map file.png` also draws the ground next to the game's map) |
| `./build_mac.sh` | Build the viewer |
| `./view.command` | Open the viewer |
| `./tests/check_viewer.sh` | Pictures, memory checks, window loop |
| `python tools/pack_psp.py` | Exported data -> files for the PSP (baked light with corner shading, 256-colour textures, walls, photo world) |
| `python tools/pack_dive.py` | Places, triggers, walls, story, letters, map, briefing -> `dive.bin`; title, introduction, note, terminal, ending -> `screens.bin`; menu icon |
| `python tools/pack_sound.py` | Sounds -> `sound.bin`, music -> mp3 |
| `python tools/squeeze.py` | All of these -> the same, smaller, for the memory card (`data/card`), without losing a bit; `build_psp.sh` runs it when needed. Better with `7zz` installed; `QUICK=1` without it, half a minute faster and 1.4% larger |
| `./build_psp.sh` | Build the game into `build/psp/IRONLUNG`, with all steps above where needed (`GAME=folder` of the installed game) |
| `./copy_to_card.command` | Copy it to a connected PSP or memory card |
| `./run_ppsspp.sh` | Automatic test in the emulator, silent (`RENDER=vulkan`, `SMALL=1`, `PAD=tests/play.txt`, `REPLAY=dive`) |
| `./tests/check_all.sh` | Every check side by side, about three minutes |
| `python tests/check_converter.py "<game folder>" [program]` | The converter with good, damaged and wrong folders, small and locked cards, stopped half way; two minutes (`program`: the one inside the app) |
| `python tests/check_places.py [program]` | Where the game goes on a card, and drives that are not there. Needs no game; GitHub runs it on Windows and both Macs |
| `python tests/check_window.py "<game folder>"` | Presses the buttons of its window |

## Viewer keys
Mouse looks, WASD moves, Q/E down/up, SHIFT faster. TAB submarine/outside, L light (normal, emergency, fires), B bright, Z triggers,
V dark edges, P photo look, F see far, ESC quit.

## Keys on the PSP
Stick looks, D-pad walks, hold X or R on a console button to use it. While holding R on a drive button, X locks it (second layout: D-pad right): the submarine keeps going until the next use, Circle, or looking away. L looks closer (enlarges the map), Square map, Triangle briefing,
Circle closes, START skips the opening and later asks whether to leave (Triangle there: settings), SELECT shows the speed.
On the map the D-pad jumps from place to place. Settings has a second layout: the stick walks, the four buttons look, R uses, D-pad up is the map, D-pad down the briefing.
Terminal: D-pad and X type, Square deletes, Triangle is a space, R enters, L finishes the word with one already seen (nothing typed: goes through all of them), the stick scrolls, Circle closes.
Extras has the achievements; holding L, R and Square there starts the self-test (about 2 minutes, result in `log.txt`).

## Recorded dives
`build/pilot <data/psp> <file.rec> all|crash` plays the dive with the real buttons only and writes down every input (`~/port-work/ironlung/records`).
Record again after any change to the rules or to `dive.bin`. `tests/check_dive.sh dive` compares the Mac with PPSSPP.

## Scripts for the emulator
`PAD=file` plays a script: frames, buttons, stick. `shot name` keeps a picture, `power 10000` and `power 40000` announce sleep and waking, `rm file` removes a file, `cut 1` to `4` ends the program in the middle of the next write, `block 1` and `block 0` make the card full and free again, `die` ends it as a dead battery does, `home` as the HOME button does, `wait 7000` waits so many milliseconds.
The program only looks for a script in a file `pad.txt` beside it.

## Sound
`build/hear <data/psp> <file.rec> <out.wav>` plays a recorded dive into a sound file and counts errors.

## Files beside the program on the card
`save.*`, `settings.*`: saves and settings (`.bin` the newest, `.old` the one before, `.new` just being written). `resume.bin`: a dive left by sleep or HOME. `log.txt`: what happened, `log.old` the part before.
An empty file `soft` makes the music play without the mp3 chip.

## Folders
`psp/` the PSP program.
`runtime/` shared by Mac and PSP: the rules of the dive (`dive`, `walk`), photos, room, and the Mac-only reference renderer, `viewer/`, `tools/` from the game to the PSP's files (`native.cpp`: their slow parts), `tests/`, `converter/` the converter for everyone.
