# Iron Lung on PSP: port plan

Written 2026-12-22. **Phase 0 is done** (see [RESULTS.md](RESULTS.md)). **Phase 1 passed on the real PSP** (2026-12-23). Facts marked **measured** come from the game's own files (version 2.3, Unity 2021.1.15f1,
Mono). PSP speed and looks of the room and the photos were measured on the real console in Phase 1; the rest is still an expectation.

## 1. Goal and scope

- The whole game, start to finish, on a PSP-3000 with custom firmware: menu, intro text, the dive, all ten photos, the ending.
- Native C++, translated from the decompiled C#. No Unity on the PSP.
- 60 fps in the submarine. The same rules, timings, distances and trigger places as the original.
- In: map, briefing, note, terminal with all entries, all seven cheats, checkpoints, settings.
- Out: Steam and web links, Steam trading cards, resolution/vsync/fullscreen settings, the `Goodies` folder.
- PSP-1000 (32 MB): not a target, but nothing in the plan should rule it out. Checked in the emulator at the end.

## 2. What we know (measured)

| | |
|---|---|
| Code | About 4,400 lines of the game's own C#. The rest is Rewired, menus and screen-effect packages we don't need |
| Scenes | Menu (1,200 triangles + a terrain), Intro (text only), MainScene |
| Submarine | 72 visible objects, 6,547 triangles. 3,072 of those are four small indicator spheres |
| Outside | 93 objects, 13,512 triangles; terrain 1 km x 1 km, 513x513 heights, 1.95 m apart; 15,303 placed "trees" |
| Photo camera | 512x512 picture, 60° view, sees 50 m, 2.6 s delay before the photo appears |
| Light | One bulb at a time (normal or emergency), a few small fixed lights, ten fires. **No light casts shadows** |
| Sound | 54 clips, 21.3 min; 287 s of that is clips under 30 s. 56 sound sources, 42 of them placed in 3D |
| Physics | Player: a capsule in one room. Sub: a sphere of radius 0.5 m, four distance rays of 15 m |
| Text | 720 characters of intro, longest page 1,348 characters, 15 terminal entries |

### Screen effects: simpler than first thought
The first look suggested noise, grain and jitter everywhere. The settings in the scene say otherwise. Only these are on:

| Where | Effects that are on |
|---|---|
| Submarine view | Colour bleed (sideways smear), dark edges, slight contrast and desaturation, soft corner shading |
| Near the anomaly (within 29.6 m) | Picture twist, a random angle up to 4°, 50 times a second |
| Photos | Black and white, lower contrast, strong corner shading, the CRT effect |
| `chnoir` cheat | Black and white, high contrast, bloom, grain |

### Things in the original to keep, or decide on
- Rising water and fire are **not** in the save, but their triggers are marked as used. After loading, they don't come back.
- The checkpoints' own "used" marks are not saved either, so a checkpoint can save again after a load.
- Default: keep the original's behaviour, and list each case in RESULTS.md. Change one only if it traps the player.

## 3. The two real unknowns

1. **Does the room keep its mood** with light baked into the corners of triangles, on the PSP's dim screen?
2. **How do the photos look and how long do they take** on the real console?

Phase 1 answers both before anything else is written.

## 4. Technical design

### Structure
- One C++17 code base, two programs: a Mac build for fast testing, and the PSP build (sceGu for graphics).
- `game/` rules and events, `runtime/` drawing, sound, input, saves, `tools/` Python converters, `tests/` replays and checks.
- The converter reads the extracted project in `~/port-work/ironlung/rip` and writes packed data for the PSP.
- Trigger positions, speeds and timings are **exported from the scene**, never typed in by hand.

### Timing
- Unity runs part of this game 50 times a second (`FixedUpdate`) and part once per frame (`Update`).
- We keep both: a 50 Hz step for walking, friction, blinkers and rays, and a 60 Hz step for the rest.
- Random numbers come from one seeded source, so a recorded run gives the same result on the Mac and the PSP.

### The room
- **Baked vertex light.** Large faces are cut smaller where the light changes quickly. This suits the game because nothing casts
  shadows. Corner shading is baked in too.
- Light is stored in **layers**: the bulb (normal and emergency share place and colour), fixed lights, one per fire. Colour = the sum of layers times their
  current strength. It is recalculated only when a strength changes.
- That gives emergency flicker, growing fires and the `chrave` colours without new data. `chvest` uses the PSP's own spot light.
- **Fallback** if vertex light looks poor: a small light texture drawn as a second pass.
- Textures become 8-bit with a palette, 512x512 at most.
- Indicator spheres get far fewer triangles.

### Screen effects
- Dark edges: one overlay picture. Contrast and desaturation: baked into textures and light.
- Colour bleed: a few faint, shifted copies of the finished picture. Kept only if it fits the time budget and looks right.
- Twist: the finished picture drawn again on a bent grid, only near the anomaly.

### Photos
- **Plan A: draw them on the CPU**, one slice per frame, during the 2.6 s the original waits anyway. That allows true per-pixel
  light, the lamp's cookie pattern and corner shading, and the same code gives the same picture on the Mac.
- Size 320x180: the original sends photos through a TV effect at that size.
- **Plan B:** the graphics chip, with light calculated per corner. Faster, less exact.
- Only the ground and trees near the camera are touched: both are sorted into a grid.
- `chview` needs a live picture. It uses Plan B at a lower rate, decided in Phase 4.

### Physics
- Written by hand, no library. Room: capsule against boxes and triangles. Sub: sphere and rays against the height grid and the
  outside objects. Triggers: boxes.

### Sound
- Start from the mixer in `hotline-psp` (compressed short sounds, up to 24 at once, one music stream).
- To add: changing pitch and volume smoothly, left/right and distance, loops that skip work while silent.
- **Two long tracks play together at the start** (music and radio chatter). One is streamed; the other is kept compressed in memory.
- Estimate: about 6 MB for short sounds at 44.1 kHz, half that at 22 kHz. Long tracks as MP3, about 12 MB on the card.

### Memory (estimate, 64 MB models)
| Program | Room and outside | Ground and trees | Textures | Short sounds | Photo work space |
|---|---|---|---|---|---|
| 2 MB | 2 MB | 1 MB | 4 MB | 6 MB | 1 MB |

About 16 MB. A PSP-1000 gave our other ports 19 to 24 MB, so it may fit there as well.

### Taken from the earlier ports
- `class09-psp`: safe saves, sleep and wake, font baking, system save data, logging.
- `hotline-psp`: sound thread and mixer, build and emulator scripts, recorded runs, control presets.
- `renpy-psp-kit/docs/04-psp-findings.md`: read before each phase. Most of it cost days to learn.

## 5. Controls

| Button | Action |
|---|---|
| Analog stick | Look |
| D-pad | Walk |
| Cross or R | Use; hold for the steering buttons |
| Square / Triangle | Map / briefing |
| Circle | Close, cancel |
| START | Leave prompt and settings |

- Second preset: stick walks, the four face buttons look, L and R do the rest.
- **Light aim help:** looking slows down over something usable. On by default, can be turned off.
- **Map:** the D-pad jumps between markers, the stick moves the cursor. Coordinates stay on screen for the chosen marker.
- **Terminal:** an on-screen keyboard in the game's style. Words that appeared in entries you have read are offered as shortcuts, so
  nothing is given away early. Cheats are typed the same way.
- **Settings:** volume, look speed, invert, field of view, brightness, aim help, preset.

## 6. Phases

Each phase ends with something to run. The next one starts only when its check passes.

**Phase 0: data.** Export meshes, textures, lights, triggers, ground and trees. Write a viewer on the Mac.
*Done when:* the room and the outside show up complete, and object and triangle counts match section 2.

**Phase 1: the test that decides.** On the PSP: the baked room, walking and looking, normal and emergency light, one photo.
*Done when:* on the **real PSP-3000** it holds 60 fps, a photo is ready within 2.6 s, and you are happy with the look.
*If not:* light texture for the room, Plan B for photos, then 30 fps drawing as the last resort.

**Phase 2: the dive.** Steering, coordinates, distance lights, crashing, taking photos, map with ten markers, briefing, checkpoints.
*Done when:* a recorded run visits all ten places and takes every photo, with equal results on the Mac and in PPSSPP.
**Done 2026-12-23** in PPSSPP; the try on the real PSP is pending.

**Phase 3: events and sound.** Oxygen, steam, water, fire and extinguisher, teleports, the eye, the attack, the anomaly, the ending;
all sounds and music.
*Done when:* a recorded run goes from New Game to the end credits, and every trigger in the scene has fired in a test.

**Phase 4: around the game.** Menu, intro, note, terminal, cheats, settings, presets, saves, sleep and wake, menu icon.
*Done when:* every screen can be reached and left with buttons only, and a save survives power loss while writing.

**Phase 5: polish and proof.** Comparison with the PC version, speed, long session, PSP-1000 in the emulator, your play-through.
*Done when:* you have finished the game on the real PSP and the log is clean.

**Phase 6 (only if you want to share it): converter.** See section 9.

## 7. Testing

- **Recorded runs** replayed on the Mac and in PPSSPP, compared by checksum at every step.
- **Reference pictures** from the PC version: the room in both lights, all ten photos, map, briefing, terminal. Source: screenshots
  from your Windows PC. Until then, the developer's screenshots in `Goodies` and the extracted project opened in Unity 2021.3.
- **Real PSP early and often.** Its CPU took 1.6 to 3 times as long as PPSSPP reported in our other ports, and PPSSPP does not time
  the graphics chip at all.
- Test in both PPSSPP renderers. Emulator tests run silently.
- Every test script should finish in about a minute. Longer ones are split and run side by side.

## 8. Risks

| Risk | Chance | Answer |
|---|---|---|
| Baked light looks flat or blotchy | Medium | Cut faces finer; then a light texture |
| Too dark to play on the PSP screen | High | Brightness setting, tested on the console in Phase 1 |
| Photos too slow or unclear at 256x256 | Medium | Plan B; sharpen; 192 lines |
| Large faces near the camera vanish (PSP clipping) | Medium | Smaller faces; cut them on the CPU |
| Colour bleed costs too much drawing time | Medium | Fewer copies, half size, or leave it out |
| Text too small at 480x272 | Medium | Larger font, pages instead of one sheet |
| Six pitch-changing loops plus music load the CPU | Low | 22 kHz for loops, skip silent ones |
| Crashes only on the real console | Medium | Findings document, logs synced to the card |

## 9. Rules for files and sharing

- Your copy in Downloads is only ever read.
- Extracted code and assets stay in `~/port-work/ironlung`. They never go into a repository.
- The port is a translation of the game's own code, so a repository for it starts **private**. Check visibility before every push:
  `hotline-psp` was public when checked on 2026-12-22.
- If you share it later: a converter that needs the player's own copy, with no game files inside. Whether to publish the
  translated code is your decision; asking David Szymanski first would be the safe route.
- No Claude attribution in commits.

## 10. Defaults, unless you say otherwise

1. Looking is on the stick and walking on the D-pad.
2. The original's save quirks stay.
3. Achievements become a small list inside the game, added last.
4. The brightness default is 1.15, chosen by the user on the real PSP in Phase 1.

## 11. Next step
Phases 0 to 5 are built and pass every check in PPSSPP (2026-12-23). Open from Phase 5: the self-test, sleep and a play-through on the real PSP, with a clean `log.txt`.
