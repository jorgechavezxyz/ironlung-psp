# Results

## Phase 0: data (2026-12-22, done)
Exported: three scenes, 435 objects of the main scene with all their settings, 27 textures, 41 materials, 67 meshes, 18 lights,
31 triggers, the ground and 15,303 trees. Checks: `tests/check_data.py` (16) and `tests/check_viewer.sh`, all pass.

**How we know places and axes are right**
- Object and triangle counts equal the first count, made by a separate script: 72 / 6,547 inside, 93 / 13,512 outside.
- "Where is the ground below the submarine", worked out from the exported heights, gives the same shape as the game's own map picture.
- All ten photo places, seen from the game's coordinates and angles, show their subject.
- All 31 triggers lie across open water at the submarine's depth. Both teleports end in open water.

**Found on the way**
- The game uses gamma lighting: light is added directly to the stored colours, as the PSP's graphics chip does it.
- 111 of 136 textures are drawn without smoothing (the blocky look is intended). The PSP does that for free.
- Unity's "Standard" material keeps 22 % of the light for highlights in this mode, so such surfaces are darker than their texture.
- Emergency and normal light stand in the same place with the same colour. Only the flicker (strength 1.1 to 2.09) differs, so
  **one baked layer serves both**.
- The room is dark: average brightness about 16 of 255 in the sample view. The brightness setting matters.

**Not shown by the viewer yet**
- Particles: steam, fire, blood, dust, and the anomaly itself (photo place 6 shows only the rock behind it).
- Texts in the world: coordinates, labels on the console.
- Highlights, soft corner shading, contrast, colour bleed, the twist.

**Assumed, to be settled in Phase 1**
- ~~The game's own shader is taken as texture x tint x light.~~ Confirmed in Phase 1 from the compiled shader.
- Light falloff is a formula close to Unity's table, not the table.
- **Fires are too bright in the viewer.** It adds all ten at full quality; the game's settings allow five such lights per object and
  treat the rest more roughly. This rule has to be copied before fires are judged.
- Colours have not been compared with the current PC version. The developer's screenshots show older builds.

## Phase 1: the test on the PSP (passed on the real PSP, 2026-12-23)
The program `IRONTEST`: walk through the submarine, switch normal and emergency light, set the brightness, take all ten photos, run a
speed test. The log is `log.txt` next to the program.

| | Real PSP | PPSSPP | Limit |
|---|---|---|---|
| Room | 60 fps, 0 of 384 pictures late | the same | 60 fps |
| Picture finished, graphics chip included | 4.8 ms, worst 7.6 | not measurable | 16.7 |
| Processor per picture | 2.8 ms, worst 5.3 | 1.2 ms, worst 2.0 | - |
| Photo ready (room keeps running) | 0.43 s, worst 0.63, no picture late | 0.26 s, worst 0.38 | 2.6 s |
| New light after a flicker | 2.5 ms | 1.2 ms | - |
| Loading | 0.9 s | 0.15 s | - |
| Memory | 6.4 MB | 6.4 MB | 24 MB on a PSP-1000 |

**Look:** judged by the user on the real screen: no flickering, nothing missing, "perfect". Brightness chosen after trying every level: **1.15**,
now the default. None of the fallbacks (light texture, Plan B for photos, 30 fps) is needed.

**For planning:** the real processor took 2.3 times as long as PPSSPP for the room and 1.7 times for photos. At the worst view about 9 ms per picture are
left for the game's rules, sound and effects.

**Learned from the game's compiled shaders** (`tools/dxbc.py` lists them)
- The game's own shader is texture x tint x light, exactly as assumed. No ambient light.
- It ignores Unity's cheaper light for lamps beyond the fifth: such lamps do not light these surfaces at all. Needed for the fires.
- **Photos are 320 x 180**, not 512 x 512: they go through a simulated TV aerial at a sixth of the screen (on a 1920 x 1080 screen).
  Snow, sharpening and false colours come from there. The snow is the same in every photo. We run the same formulas.
- Contrast is a power curve, so it is baked into textures and light and costs nothing. The dark edges were too strong in Phase 0; fixed.
- Trees have their own brightness each (0.64 to 1).

**Differences from the reference renderer:** room 1.8 of 255 on average (256 colours per texture, light worked out at corners: 7,636
triangles instead of 6,233), photos up to 4.3 in unsmoothed textures.

**Left out on purpose, for later:** corner shading (room 0.45, photo 1.64), colour bleed, highlights, glass reflections, numbers and labels
on the console, particles. They need PC screenshots to compare with.

## Phase 2: the dive (done in PPSSPP 2026-12-23, real PSP pending)
Steering, coordinates, compass, distance lights, crashing, photos, map, briefing, checkpoints with a real save file, hatch, depth and oxygen display,
both forced moves of the story.

**Recorded run:** a test pilot plays with the real buttons only (walk, look, hold). 21 minutes of game time, all ten places photographed, all 31 triggers
touched, both moves, 12 checkpoints. **Every state is the same on the Mac and in PPSSPP, bit for bit** (46 points compared), and the ten photos agree
(0.03 of 255 at most). A second run crashes into a wall: also the same.

| | PPSSPP | Expected on the PSP (Phase 1 factor 2.3) |
|---|---|---|
| Rules, per step of 1/60 s | 0.51 ms, worst 1.5 | 1.2 ms, worst 3.4 |
| Room with moving parts and numbers | 1.2 ms, worst 2.0 | 2.8 ms, worst 4.6 |
| Memory | 7.0 MB | the same |

**How equal bits are reached:** `dive.cpp` and `walk.cpp` are built without -ffast-math and without joined multiply-add, with sine and cosine of their own.

**Details taken from the Steam store screenshots** (store.steampowered.com/app/1846170): layout of the console, colour of the numbers, look of the map, and
the nearly colourless snow in photos. For the snow, the colour bleed of the player's camera is now applied to photos. The room itself has none: at 480 points
wide it would hardly show.

**Different from the PC version, on purpose**
- L looks closer, and the look slows down over something usable: small buttons, small screen, no mouse.
- The map shows the submarine's numbers beside it. Like the original it does not show where you are on the map itself.
- START skips the opening (50 seconds without control) and the black start after loading.
- The console numbers lie 3 mm higher than in the scene, or they would sink into their boxes on the PSP.
- The start screen stands in for the menu of Phase 4.

**Not there yet:** sound; oxygen running out, steam, fire, water, eye, attack, anomaly, ending (Phase 3: their triggers are noticed but do nothing); note, terminal,
extinguisher. After the tenth photo nothing more happens. Saves from this test do not hold the marks of Phase 3 events.

## Phases 3 to 5: story, sound, everything around the dive (done in PPSSPP 2026-12-23, real PSP pending)
Steam, oxygen, fire and extinguisher, water, both moves, eye, attack, anomaly, ending and credits; 47 sounds and 7 pieces of music; title, introduction, note,
terminal with all 15 entries and 7 cheats, settings, two control layouts, achievements, menu icon.

**Recorded run:** 22.8 minutes from the start of the dive through the credits to the title, with real buttons only: 9 places photographed, the tenth reached (that begins
the ending, as in the original), all 31 triggers. The same on the Mac and in PPSSPP, bit for bit. The menus before it are covered by a script of their own (`tests/menu.txt`).

| | PPSSPP | Expected on the PSP (factor 2.3) |
|---|---|---|
| Rules, per step | 0.49 ms, worst 1.5 | 1.1 ms, worst 3.5 |
| Room | 1.2 ms, worst 2.1 | 2.8 ms, worst 4.8 |
| Water / creature / foam | 2.3 / 3.1 / 2.1 ms | 5.3 / 7.1 / 4.8 ms |
| Mixing, for 11.6 ms of sound | 0.5 ms, worst 1.3 | 1.2 ms, worst 3 |
| Longest piece of a photo | 1.6 ms | 2.7 ms (factor 1.7) |
| Memory with the self-test | 20 MB | the same |

**Tests:** `tests/check_all.sh`, 23 checks (35 since the review below): also half-written and damaged saves, a damaged settings file, every word of the terminal, burning to death, PSP-1000.

**Only a real PSP can show:** sound without gaps from the memory card, sleep and waking, the speed near the anomaly (the picture is copied and turned), the feel of the controls.

**Different from the PC version, on purpose**
- The terminal keeps its text when it is opened again, and offers words already seen.
- No link buttons, trading cards, resolution or full screen. Field of view (50 to 100), sensitivity (0.1 to 10), volume and invert are as in the game; aim help, layout and brightness are new.
- The last achievement comes on reaching the tenth place. In the original it hangs on the photo of one particular place.
- The camera cheat shows a still picture several times a second, not a moving one.

**Still left out:** colour bleed in the room, highlights, glass reflections. (Corner shading: see the last part.)

## Review (2026-12-23): accuracy, bugs and speed, controls, saves and sleep
Four reviews; every finding was checked in the code or in the original before anything was changed. Tested in PPSSPP only.

**Corrected against the original:** the note lies over the room and walking puts it away; the grey cheat has the original's contrast and brightness, also for smoke and fire; the colour cheat fades between random colours
every half second; the picture cheat also changes the photos, its pictures were upside down in the room; cheats end with the dive; the ranges of the settings.
**Looked wrong, is right:** two readouts beside the photo screen exist in the scene, but their renderer is off. They stay out.

**Saves and sleep:** a save that cannot be read no longer starts a new dive; the last whole save is never removed before the new one was read back (tested with the program ended at each step of writing);
the program lets the PSP sleep only when no file is open; after waking in a dive it waits for a button; music that could not be opened is tried again.

**Speed:** new particles find their place at once (before, the breach searched the whole list 300 times); the light of the fires is kept while only the lamp flickers (same corners in 3000 random cases);
smaller particle data; clear points skipped; a photo always gets some time. The achievement for the end shows during the credits.

**Controls:** steering lock, settings during a dive, stick centre measured at the start, eight even walking directions in the second layout, a button that closed a map does nothing else until let go, brighter hints.

**Open:** the flashlight cheat may be weaker than in the original (needs a picture from the PC). With all ten fires burning the estimate for a real PSP was 20 to 25 ms a picture before these changes, over the 16.6 for 60 a second; not measured since.

## Corner shading and the look of the photos (2026-12-23)
The game shades corners with Unity's "multi scale volumetric obscurance", strength 0.45 in the submarine and 1.64 in photos. Formula read from the game's own compute shaders (`runtime/shade.cpp`, Mac only).

**Submarine:** the shading depends a little on where one stands. It is worked out from 300 places a player can reach and the mean is baked into the light (`tools/shade.cpp`, used by `pack_psp.py`). No cost when playing.
**Photos:** the PSP works it out for real, a row at a time (`Photo::corners`).
**Order of the photo effects:** TV first, then the grey filter, then the colour curves (the order of the components on the camera, not of their numbers). We had the grey filter first, which left coloured snow.

| Difference from the reference with shading | before | now |
|---|---|---|
| Room, mean of 24 views | 3.11 | 1.70 |
| Photos, worst of ten | 34.3 | 4.3 |
| Room triangles | 8,602 | 8,514 |

**Checked against real pictures:** wallpaper 1 of the game's extras is a photo of the skeleton (mirrored; camera about 614.1, 200.6, yaw 62, 1 m higher than today's). Mean brightness 30.8; ours 29.5, before 40.8.
Random colour in the snow about 1 in the wallpaper and in a Steam store picture, ours about 1, before 10 to 18. Bright parts are still a little cooler than in the real pictures.

**Lesson:** the reference renderer kept a shared list and gave wrong pictures when used by several threads at once; it has one list per thread now.

## Smaller, faster, checked again (2026-12-23)
**Size: 36.3 MB -> 27.6 MB on the card, nothing lost.** (The program itself grew by 38 KB, the unpacker.) Data files: each picture is stored as the difference to what its neighbours let expect, the smaller copies of a texture as the difference to the mean of the larger one, then deflate (`tools/squeeze.py`, `runtime/unpack.cpp`).
Music: the mp3 frames held 1 MB of padding; it is out, the music bits are the same (`tools/mp3_squeeze.py`).

| | before | now |
|---|---|---|
| photo.bin | 7.34 MB | 2.68 MB |
| room, dive, screens, sound | 6.35 MB | 3.22 MB |
| music | 21.76 MB | 20.79 MB |

Checked: every data file comes back byte for byte, every song decodes to the same samples (also after looping), 204 damaged files are refused.
**Loading** takes 1.1 s in PPSSPP (before 0.26 s, but PPSSPP's card needs no time; a real card has 8 MB less to read and is read while the PSP unpacks). To be measured on the PSP: `log.txt`, "loaded in".

**Speed:** new part of the self-test, the room with all ten fires, steam and foam: processor 4.7 ms a picture before, 4.3 now (of 16.7), worst 4.7. Particles are turned by the vector unit, their corner lists are made once. Pictures the same but for 0.04% of the points of one view, by 1 of 255.
Not done: decoding music takes 7% of the processor for each song. The PSP's own mp3 chip could take that over, but only a real PSP can show whether it is reliable, and there is time to spare.

**Bugs found and fixed:** a photo on the screen kept the old brightness when it was changed during the dive; with a missing or damaged file the program ended without a word (now it names the file for ten seconds).
Checked without a finding: limits of all fixed tables (longest list of drawing orders 85 of 256 KB; batches 360 of 4096 corners), rules, walking, terminal, saves, mixer, photos.

## Saves, sleep, light on glass, mp3 chip (2026-12-27)
The user played the build of 2026-12-23 on the real PSP: it works.

**Saves** (`runtime/keep.h`): every small file exists as `.new`, `.bin` and `.old`. A save is written, read back, compared, then moved into place; the one before stays as `.old`. If the card is full or does not answer, the game keeps the save in memory, says so on the screen and tries again every 2 seconds.
Tried on a pretend card with power cuts, full and silent cards and spoiled files: 2,428,800 situations, none lost a finished save.
**Sleep:** before sleeping in a dive, the whole dive goes to `resume.bin`. If the battery dies, or HOME is pressed, "continue" goes on at the very place, looking the same way. If the PSP never says that it is awake again, the game notices after 5 seconds and wakes by itself.
**Program size:** `-fno-threadsafe-statics` saves 137 KB.

**Light on glass:** the original has highlights only on Unity's "Standard" materials: the two screens, the labels, the note, the porthole; in photos the bones and rocks. The two screens are worked out while playing (`veil` in `room.cpp`), the rest is baked in. Each lamp's part is kept until the player moves, and in a burning room only two lamps are renewed in a picture.

| | before | now |
|---|---|---|
| Photos, worst of ten, against the reference | 4.77 | 4.31 |
| Room, mean of 24 views | 1.77 | 1.73 |
| Room, processor in PPSSPP | 1.2 ms, worst 2.1 | 1.3 ms, worst 2.1 |
| All on fire, in PPSSPP (before: standing still, now: walking, the harder case) | 4.3 ms, worst 4.6 | 4.8 ms, worst 5.9 |

("before": measured against the reference that already has the highlights.)
**Not there in the original:** reflections in the glass (reflection strength 0, no probes).
**Left out: colour bleed.** Its code was read from the compiled shader (22 points, colour runs 22 pixels to the right at 1920). At 480 points it changes the picture by 0.6 of 255. The PSP's graphics chip cannot move colour without brightness; the nearest it can do leaves 0.5 and costs two passes over the whole screen. Photos have it, they are made by the processor.

**Music on the mp3 chip** (`runtime/chip.h`, `music.cpp`): the first song is played by software while the chip decodes the same beside it. After two seconds that are not silent and sound the same, the chip takes over. If it ever fails, the software goes on at the same sample. After sleep the chip starts again ten frames back.
With another decoder in its place, all seven songs come out as before (1 of 32768 may differ after a restart). In PPSSPP the music takes 6.7% of the time instead of 12.1%, and its decoder differs from ours by 0.25 of 32768 on average.
An empty file `soft` beside `EBOOT.PBP` keeps the chip out of it. `log.txt` says at the end "mp3 chip on" or why not.
**Estimate for the real PSP (2.3 times PPSSPP):** worst about 14 of 16.7 ms.
**Only the real PSP can show:** whether its chip passes the comparison, how much time it saves, and how much memory its driver takes ("largest free piece").
**Checks:** 60 of 60 pass on this build (`tests/check_all.sh`), the recorded dives run as on the Mac.

## Converter for everyone (2026-12-27)
`converter/`: a window or a command, from an installed copy of the game to `PSP/GAME/IRONLUNG` in about 30 seconds on this Mac. The game folder is only read, AssetRipper and ilspycmd are no longer needed (`tools/extract.py`, with UnityPy), and nothing of the game is in the project or the app.

**Same result as before?** Given the old order of corners in Unity's own shapes, `room.bin` is identical byte for byte; otherwise only that order, signs of zeros and 25 of 130,560 points of the title picture differ. All 136 pictures are identical. 52 of 54 sounds are; the other two now have exactly the length the game states. The seven songs are identical with the same ffmpeg; the app's own is as close to the game's songs (0.02 to 0.35 dB better).
**Size:** 28.0 MB instead of 27.6: the app packs without 7-Zip, which takes half a minute more.
**Two faults in the library that reads the scripts** (TypeTreeGeneratorAPI 0.0.10), put right in `layouts()`: the empty bytes after `m_Enabled`, and lists of texts taken for one text. Every object is now read to its last byte or refused.
**Left out on purpose:** FMOD, which UnityPy brings for sounds and which may not be passed on. The sounds are put together without it.
**Checked:** 60 of 60 checks on the new data; the packaged Mac app without this Mac's tools: 21 of 21 (damaged and wrong folders, accents in names, full and locked cards, saves kept, stopping); its window 5 of 5; its result in PPSSPP: self-test, dive, terminal.
**The Intel version** converted the game on this Mac (through Rosetta, 46 seconds): the same 47 sounds, room and screens apart from rounding, songs by another encoder; its result passes the self-test in PPSSPP.
**Not checked:** a whole conversion on Windows (GitHub builds it and runs its self-test, without the game), copies of another version than the one here, the result on a real PSP.

## Audit before release 1.0 (2026-12-27)
The converter, its tools, the PSP program and the shared code were read again from start to end. Found and fixed:

- **The cheat of changing colours lit the room with garbage.** The light of the room is worked out in parts over about four pictures; the cheat set the lamp to -1 in each of them, so all parts but the first read from memory in front of the colour table (9,014 of 25,380 values). Now the whole room is worked out at once. `tests/rave.txt`, `tests/one_light.py`.
- **A memory card that is itself called "PSP"** was taken for the folder PSP on it: the game landed in `GAME/IRONLUNG`, where the PSP does not look. Only real folders count now. `tests/check_places.py`.
- **A drive that is not there** (card unplugged, Windows): the converter searched for ever for the folder above it. Now it says so, before the conversion begins.
- **The guard against saving into the game's own folder** could be passed by writing the path in other letters (small instead of capital).
- **The space needed on the card** was worked out too low when a small file is written before a large one is replaced.
- Leaving the settings without keeping them could take back an achievement that had just been read from a slow card.
- A release appears only when all three versions were built; before, each would have made it by itself.

The self-test of the finished app (`--check`) now also covers helper processes, the window's toolkit, and mp3 files of the ffmpeg that comes with it, squeezed and played again.
