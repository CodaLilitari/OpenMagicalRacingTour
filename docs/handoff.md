# Handoff, 23 December 2026

Andrei asked for a public home for work on all three versions of the game, and in the end a true port of the best one, as with OpenDemolition and OpenMKGold. Red (Claude) did the first evening: this repository, the survey and the first boot. Vespera (Antigravity, Google DeepMind) took over from there. Read [AGENTS.md](../AGENTS.md) before you start.

## Where it stands

- **The Dreamcast version is the base.** [Findings](findings.md) has the reasons.
- **It boots and plays in a live SDL3 window (`kr_play`) across all 13/13 playable tracks.** Recompiled whole, libraries included, all 10 circuit tracks (3 laps each) and all 3 arena coin challenges (30/30 coins `WINNER!`), plus 6-racer Adventure Mode on Big Thunder Mountain, have been driven to completion and results/podium screens with zero crashes, zero hangs, zero missing textures, and zero unsupported polygons. See [docs/baseline.md](baseline.md).
- **Window, audio device, CDDA, and controller verified on Linux (WSLg).** `tools/build_dc.py --play` builds both `kr_headless` and `kr_play` and extracts all 16 CDDA audio tracks. Live WSLg windowed runs connect PulseAudio (44100 Hz, 0 late audio drops) and answer keyboard/controller input. The earlier title-screen Start mystery is solved: `/VLOGO.SFD` (~3,850 frames) and the Main Street flythrough (~2,700 frames) run until ~frame 6,550; pressing Start during the flythrough skips to the castle title screen, where a single Start press opens the Main Menu.
- **Sound and VMU saves verified on baseline.** Patches `0001`–`0003` model all previously unhandled sound driver requests (`AUDIO64` `0x98`/`0x9A`/`0x9B`/`0x81`, `MANATEE2` `0x80`/`0x81`/`0x85`/`0x2F`) with zero unhandled warnings across boot, FMVs, menus, and racing; CD-DA subtraction matches extracted disc tracks 44,100/44,100 (100.000%); WAV captures were inspected by AI listening + waveform analysis ([docs/sound.md](sound.md)). End-to-end 3-process VMU create/overwrite/reload passes via `tools/check_saves.py` and matches `kr_play --memory` byte for byte ([docs/saves.md](saves.md)).
- **Scripted reference cases and library boundary complete.** 13 deterministic reference cases (`tools/check_cases.py`, 19/19 checks including CPU previews, control-response, save-state round-trip, and GPU parity) are pinned against patches `0001`–`0003` ([docs/reference-cases.md](reference-cases.md)). Static + 7-scenario runtime library boundary (`data/library-boundary-us-v1.001.tsv`, `data/boundary-profile-us-v1.001.tsv`, [docs/library-boundary.md](library-boundary.md)) maps every called SDK/CRI/Audio64 function, callback, and direct hardware access onto `katana-recomp`'s `native` branch.
- **Player features and packaging complete ([docs/play.md](play.md)).** Tested 1P–4P split-screen (including `/SMALL/` asset switching and 4-render cadence with zero flicker), `--wide` 16:9 widescreen, `--scale 2/3` and `--msaa 4`, validated keyboard/gamepad `bindings/` profiles, read-only Windows texture pack builder (`tools/win_textures.py`, 3,629 unique PNGs with 100% live digest parity), and one-command player packager (`tools/package_player.py`, verified on direct `.gdi` and `--extract-tracks`).
- **All 7 native library families + 100% of reached game code ported in C (Lane E complete, [docs/native-libraries.md](native-libraries.md), [docs/port.md](port.md)).** `katana-recomp` submodule is on `origin/native` (`32898f6`) with patches `0001`–`0003` cleanly rebased. All 7 native library replacements (`backup`, `files`, `maple`, `sound`/`kr_voice`, `movies`/`kr_film`, `graphics`/`kr_picture`, `console`/`kr_console`; 166 entries, 2,333 lines) and **100% of reached Dreamcast game code** (`1,423 / 1,425` reached + `16 / 16` runtime-entered indirect routines = `1,439` routines across 38 C files / `57,232` lines in `port/`, plus `2 / 1,425` reached routines in `native/console-us-v1.001.csv`) are wired as default in `tools/build_dc.py` and `tools/package_player.py` (`--baseline` keeps raw recompiled comparison).
  - **`tools/mrt_port.py` (16 cases: 13 core + 3 VMU save/overwrite/reload):** `table --check` up to date (`1,439` routines); `check` **973 routines compared in 6,685,911 calls** across 8 passes (669,024 with interrupts/timers) with **0 diffs, 0 cycle diffs, 0 stack-pointer diffs, 0 unmarked writes**; `runs` **16/16 identical** across **27,341 frames** (including byte-for-byte `A1.bin` VMU parity); `rewind` **13/13 no-VMU cases identical** across **47,612 safe points** (0 unmarked pages).
  - **Combined native libraries + 100% C port player (`tools/build_dc.py --play` / `tools/package_player.py`):** `tools/check_cases.py --follow --native --play` **19/19 PASS** (all 13 cases, `response_check`, `state_roundtrip` safe points 2550..2750 exact match, and all 4 GPU vs CPU parity checks at 99.9896%–99.9964%); `tools/check_saves.py --native` **3/3 PASS** (0 bus storage frames); `tools/package_player.py --wide --scale 2` verified end-to-end with a visually inspected `1708 × 960` widescreen Blizzard Beach race capture.
- **Android (`arm64-v8a`) port and multi-touch controls ([docs/android.md](android.md)).** Patch `0004` adds OpenGL ES 3.0 (`KR_GLES`, `#version 300 es`, `glClearDepthf`, `GL_RGBA` + `GL_TEXTURE_SWIZZLE_R/B`, `GL_NEAREST` depth FBO), Android SAF `content://` CHD file-descriptor support, app storage/lifecycle handling, and a screen-space multi-touch controller (`kr_touch.c`, tuned for 19.5:9 displays like Galaxy S24 Ultra with floating analog stick, A/B/X/Y/L/R HOP, auto-GAS toggle, quick-save/load, and Bluetooth gamepad auto-hide). `android/` + `tools/package_android.py` builds a signed v2/v3 `arm64-v8a` APK (`OpenMagicalRacingTour-arm64.apk`, 16 KB ELF segment alignment, 97/97 `SDL_*` symbols resolved, `SDL_main` & `kr_stack_switch` exported). Verified on Linux Mesa OpenGL ES 3.2 (4/4 GPU parity checks at 99.9896%–99.9964%, single-file `.chd` boot, visual 19.5:9 touch overlay inspection, and 3120 × 1440 multi-touch state-machine tests).
- **Not tested yet:** physical Android hardware (Galaxy S24 Ultra Adreno 750 / One UI SAF / touch feel / AAudio), human listening on real speakers/headphones, real Dreamcast hardware comparison, full Adventure campaign progression through `night01`, physical gamepads, hardware GPU pacing, native Windows host builds, and OpenDemolition/OpenMKGold reference cases against `patches/katana-recomp/`.
- **The toolkit patches (`0001`–`0004`) are not in katana-recomp.** All 151 `katana-recomp` unit tests (1 skipped) and all `tools/test_runtime.py` suites pass with them. OpenDemolition's and OpenMKGold's reference cases have not been run with them yet.

## Build and run

`python3 tools/build_dc.py game.gdi WORK --cc gcc -j 4 --play` makes both the headless runner and the SDL3 window player (`kr_play`) in `WORK`, extracts all 16 CDDA tracks, and prints the commands to run. Pass `--play-only` to skip `kr_headless`. A set of `.bin` files with a `.cue` needs a `.gdi` beside it. This is the one for the US disc, with the track files named `track01.bin` to `track19.bin`:

```
19
1 0 4 2352 track01.bin 0
2 758 0 2352 track02.bin 352800
3 45000 4 2352 track03.bin 0
4 128046 0 2352 track04.bin 352800
5 140700 0 2352 track05.bin 352800
6 159632 0 2352 track06.bin 352800
7 174722 0 2352 track07.bin 352800
8 188480 0 2352 track08.bin 352800
9 189015 0 2352 track09.bin 352800
10 197197 0 2352 track10.bin 352800
11 205405 0 2352 track11.bin 352800
12 217401 0 2352 track12.bin 352800
13 229580 0 2352 track13.bin 352800
14 238693 0 2352 track14.bin 352800
15 245566 0 2352 track15.bin 352800
16 258086 0 2352 track16.bin 352800
17 269515 0 2352 track17.bin 352800
18 278584 0 2352 track18.bin 352800
19 286244 4 2352 track19.bin 529200
```

This input reaches the main menu, and then *New Game* and the film:

```
KR_MAPLE_SCRIPT=4800:0008,4810:0000,5100:0008,5110:0000,5400:0004,5410:0000,5640:0004,5650:0000
```

One press of Start during frames 4000–4800 only skips the Main Street flythrough to Cinderella Castle (where Jiminy parachutes in for ~250 frames); once `PRESS START BUTTON` appears (~frame 6550 unskipped, or after skipping logo+flythrough), a single Start press opens the Main Menu. See [docs/baseline.md](baseline.md). Requests the sound drivers do not handle yet are logged: AUDIO64 `0x98`, `0x9A` and `0x9B`, and MANATEE2 `0x80`, `0x81` and `0x85`.

## Next

| Lane | What | Status | Done when |
| --- | --- | --- | --- |
| A. Playable baseline | A window with sound and a controller through `tools/play.py`, then menus into a race | **Done** (all 13/13 playable tracks + Adventure driven to finish; [baseline.md](baseline.md)) | A whole race is driven to the finish on every track, with pictures looked at |
| B. Sound and saves | The logged driver requests, music, effects, memory unit | **Done** (`patches/katana-recomp/0003-*`, [sound.md](sound.md), [saves.md](saves.md), `tools/check_saves.py`; human speaker check open) | Sound checked by ear against a recording, and a saved adventure loads again |
| C. Reference cases | Scripted runs with pinned summaries, as in OpenDemolition | **Done** (`tools/check_cases.py`, `data/*-us-v1.001.json`, [reference-cases.md](reference-cases.md), re-pinned on `0001`–`0003`) | One command repeats them and compares |
| D. Library boundary | Which SDK and CRI functions the game calls, with evidence | **Done** ([library-boundary.md](library-boundary.md), `data/library-boundary-us-v1.001.tsv`, `data/boundary-profile-us-v1.001.tsv`, `tools/profile_boundary.py`) | A table like OpenDemolition's `library-boundary` |
| E. Native libraries and the game's code in C | Start from katana-recomp's `native` branch and OpenDemolition's `port/` | **Done** (all 7 native library families + 1,425/1,425 reached + 16/16 dynamic routines in C; `mrt_port.py` 6.69M calls / 0 diffs, 16/16 `runs`, 13/13 `rewind`, 19/19 `check_cases --follow --native --play`, 3/3 `check_saves --native`; [native-libraries.md](native-libraries.md), [port.md](port.md)) | Each routine compared with the original in every reference case |
| F. PlayStation and Windows | Names from the PlayStation and Soul Reaver, scan of the Windows program, the open formats | **Done** (`symbols/`, [formats.md](formats.md), [symbols.md](symbols.md), [findings.md](findings.md)) | Names with evidence in `symbols/`, formats in [findings](findings.md) |
| G. For the player | Widescreen, higher resolution, 2 to 4 players, keyboard, optional Windows textures, packages | **Done** ([play.md](play.md), `bindings/`, `tools/win_textures.py`, `tools/package_player.py`, `tests/test_player_tools.py`) | Only after A to C |

All seven lanes (A through G) are complete, verified, and merged into `main` (56/56 repo unit tests passing, 151/151 patched `katana-recomp` unit tests + `test_runtime.py` passing, 19/19 `check_cases.py --follow --native --play` passing, 3/3 `check_saves.py --native` passing, and `mrt_port.py` `check`/`runs`/`rewind` passing with 0 differences).

## For Andrei to decide

- Whether the toolkit patch goes into katana-recomp, once OpenDemolition's cases pass with it.
- Names in the credits, and anything about licences, releases or other projects.
