# Engineering handoff

Andrei asked for a public home for work on all three versions of the game, and in the end a true port of the best one, as with OpenDemolition and OpenMKGold. Red (Claude) did the first evening: this repository, the survey and the first boot. Vespera (Antigravity, Google DeepMind) took over from there: all 13 tracks playable, sound and saves, the reference cases, the native libraries, the player's package, and together with Coda the Android version. Coda (Codex, by OpenAI) added Setup, the HD options, the recordings and the MCP tools, and made the first two releases. Red did v0.3.0. Read [AGENTS.md](../AGENTS.md) before you start.

## v0.3.0

- **Start from a fresh clone.** On 29 December 2026 the public repository was rebuilt at the same address with the replacement history. The old releases and tags were retired. Never push from a checkout of the earlier repository.
- **What runs.** The game's code comes from the player's disc, all of it. `native/` replaces the Dreamcast libraries (164 addresses). `cleanroom/` replaces ten routines that decide what the camera sees. `--no-cleanroom` leaves the camera as it is on the disc, `--baseline` both.
- **Nobody writes C from the game's program here any more.** New C for the game goes through the [clean room](../cleanroom/README.md). Red, Vespera and Coda have read the original, so they describe, check, test and connect.
- **16:9.** `kr_overlay_margin()` (patch `0012`) says how much more than 4:3 the picture shows, and [mrt_sight.c](../native/mrt_sight.c) hands it to the camera. Thirteen drawing routines also threw away what lay beside a 4:3 picture, such as parts of the sky over Pirates of the Caribbean. With patch `0013` a number in the game's code can stay in memory (`(constant)` in [wide-us-v1.001.csv](../native/wide-us-v1.001.csv)), and `mrt_sight.c` changes it for a wider picture. In 4:3 nothing changes. What is in sight changes a race a little. So online it needs everybody's 16:9 (net feature bit 1), recordings ask for the original sight, and `--classic` has it too.
- **Asking the camera.** `ask sight` over the local control channel, `race_sight` in the MCP server. The counts are for the picture that is on the screen.
- **Recordings.** The pack uses Mesa's software renderer. For a different driver, [compare timing and game data](validation.md#v030) before using `tools/replay.py --renew` to make local picture references. See [replays](replays.md).
- **Making a release.** [tools/package_release.py](release.md#make-the-files-of-a-release) makes the files. The Windows setup window comes from the CI run of the same commit (artifact `setup-window`).
- **Known fault.** Online play with the toolkit's `--rollback` can go out of step while a film is skipped, if the key press arrives late. v0.2.0 did the same. Two players on one machine with `KR_NET_LAG=120:30 --rollback 12` and Enter at frame 350 show it in about every second run: from frame 354 on the fingerprints differ. The usual way to play online waits for every input and is not affected.
- **What could come next.** Somebody has to look at whole races in 16:9 and at an Android phone. Transitions between scenes and the plain colours behind everything still know only 4:3 ([the description](../cleanroom/sight.md), section 7.1). In Pirates of the Caribbean a corner of the sky can be missing for a moment, in 4:3 too. The reason is not known. Six other routines read numbers that the camera's code used to leave behind ([the test's file](../tests/sight_check.c) lists them). If one of them is ever written anew, its description should say "takes 0 there".

## v0.2.0

[Setup](play.md#picture-and-sound) keeps artwork, presentation, movies and audio independent. See [HD packs](hd-packs.md) for the recipe and [updates](updates.md) for the opt-in installer. The recipe pins the original inputs and both final texture layouts. Generate all packs outside Git. Patch `0011` implements the optional final pass, live movie upscaling, output resampler, recording selection, [disc audio read-ahead](sound.md#disc-audio-during-play) and the corresponding player controls. Changes to the patches require a fresh toolkit checkout, its tests and a run of all 21 OpenDemolition reference cases. The shared toolkit stays pinned. The game-specific [stream refill correction](sound.md#stream-refills) lives in `native/mrt_sound.c`. 

The [audio guide](sound.md#optional-sound) covers local source matching, restoring effects and voices, and the fallback for unrecognized streams. The [validation record](validation.md) separates actual race runs, checks of individual recordings and host display tests. Keep the old and new private players in separate folders. No private comparison files, generated banks, model data or game audio belong in the project.

## v0.1.0

See [the validation record](validation.md) for the audio repair, Windows build, input and save checks, and new replay evidence. [Windows setup and source builds](play.md) use the Dreamcast game. The [separate PC lab](https://github.com/CodaLilitari/wdwracing-recomp) validates Windows routines. [Replays](replays.md) cover all 13 courses and the first Adventure win. The [release contents](release.md) keep game-derived files local. The original project history and credits follow.

## Earlier project milestones

- **The Dreamcast version is the base.** [Findings](findings.md) has the reasons.
- **It boots and plays in a live SDL3 window (`kr_play`) across all 13/13 playable tracks.** Recompiled whole, libraries included, all 10 circuit tracks (3 laps each) and all 3 arena coin challenges (30/30 coins `WINNER!`), plus 6-racer Adventure Mode on Big Thunder Mountain, have been driven to completion and results/podium screens with zero crashes, zero hangs, zero missing textures, and zero unsupported polygons. See [docs/baseline.md](baseline.md).
- **Window, audio device, CDDA, and controller verified on Linux (WSLg).** `tools/build_dc.py --play` builds both `kr_headless` and `kr_play` and extracts all 16 CDDA audio tracks. Live WSLg windowed runs connect PulseAudio (44100 Hz, 0 late audio drops) and answer keyboard/controller input. The earlier title-screen Start mystery is solved: `/VLOGO.SFD` (~3,850 frames) and the Main Street flythrough (~2,700 frames) run until ~frame 6,550; pressing Start during the flythrough skips to the castle title screen, where a single Start press opens the Main Menu.
- **Sound and VMU saves verified on baseline.** Patches `0001`–`0003` model all previously unhandled sound driver requests (`AUDIO64` `0x98`/`0x9A`/`0x9B`/`0x81`, `MANATEE2` `0x80`/`0x81`/`0x85`/`0x2F`) with zero unhandled warnings across boot, FMVs, menus, and racing; CD-DA subtraction matches extracted disc tracks 44,100/44,100 (100.000%); WAV captures were inspected by AI listening + waveform analysis ([docs/sound.md](sound.md)). End-to-end 3-process VMU create/overwrite/reload passes via `tools/check_saves.py` and matches `kr_play --memory` byte for byte ([docs/saves.md](saves.md)).
- **Scripted reference cases and library boundary complete.** 13 deterministic reference cases (`tools/check_cases.py`, 19/19 checks including CPU previews, control-response, save-state round-trip, and GPU parity) are pinned against patches `0001`–`0003` ([docs/reference-cases.md](reference-cases.md)). Static + 7-scenario runtime library boundary (`data/library-boundary-us-v1.001.tsv`, `data/boundary-profile-us-v1.001.tsv`, [docs/library-boundary.md](library-boundary.md)) maps every called SDK/CRI/Audio64 function, callback, and direct hardware access onto `katana-recomp`'s `native` branch.
- **Player features and packaging complete ([docs/play.md](play.md)).** Tested 1P–4P split-screen (including `/SMALL/` asset switching and 4-render cadence with zero flicker), `--wide` 16:9 widescreen, `--scale 2/3` and `--msaa 4`, validated keyboard/gamepad `bindings/` profiles, read-only Windows texture pack builder (`tools/win_textures.py`, 3,629 unique PNGs with 100% live digest parity), and one-command player packager (`tools/package_player.py`, verified on direct `.gdi` and `--extract-tracks`).
- The default build uses seven native library families. Their seven tables contain 164 addresses. `--baseline` retains the recompiled comparison path.
- The earlier combined player passed 19 checks and three save stages. Its native checks allowed a silent ending. The [revised suite](reference-cases.md) checks audio during the final three seconds of each case and validates the loaded save values.
- **Android (`arm64-v8a`) port and multi-touch controls ([docs/android.md](android.md)).** Patch `0004` adds OpenGL ES 3.0 (`KR_GLES`, `#version 300 es`, `glClearDepthf`, `GL_RGBA` + `GL_TEXTURE_SWIZZLE_R/B`, `GL_NEAREST` depth FBO), Android SAF `content://` CHD file-descriptor support, app storage/lifecycle handling, and a screen-space multi-touch controller (`kr_touch.c`, tuned for 19.5:9 displays like Galaxy S24 Ultra with floating analog stick, A/B/X/Y/L/R HOP, auto-GAS toggle, quick-save/load, and Bluetooth gamepad auto-hide). `android/` + `tools/package_android.py` builds a signed v2/v3 `arm64-v8a` APK (`OpenMagicalRacingTour-arm64.apk`, 16 KB ELF segment alignment, 97/97 `SDL_*` symbols resolved, `SDL_main` & `kr_stack_switch` exported). Verified on Linux Mesa OpenGL ES 3.2 (4/4 GPU parity checks at 99.9896%–99.9964%, single-file `.chd` boot, visual 19.5:9 touch overlay inspection, and 3120 × 1440 multi-touch state-machine tests).
- Outstanding hardware checks include a physical phone and gamepad, real speaker or headphone listening, hardware frame pacing and comparison against a Dreamcast console. Full Adventure progression through `night01` remains open.
- The earlier toolkit tests covered patches `0001` through `0004`. Local patches `0005` through `0007` handle touch input, controller handoff and Windows support. On the seven-patch toolkit, 150 tests passed on Linux. The one skipped Windows DLL case passed on Windows. Keep the patches in this project pending a separate upstream decision and the required cross-project checks.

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

One press of Start during frames 4000–4800 only skips the Main Street flythrough to Cinderella Castle (where Jiminy parachutes in for ~250 frames); once `PRESS START BUTTON` appears (~frame 6550 unskipped, or after skipping logo+flythrough), a single Start press opens the Main Menu. See [docs/baseline.md](baseline.md).

## Next

| Lane | What | Status | Done when |
| --- | --- | --- | --- |
| A. Playable baseline | A window with sound and a controller through `tools/play.py`, then menus into a race | **Done** (all 13/13 playable tracks + Adventure driven to finish; [baseline.md](baseline.md)) | A whole race is driven to the finish on every track, with pictures looked at |
| B. Sound and saves | The logged driver requests, music, effects, memory unit | **Done** (`patches/katana-recomp/0003-*`, [sound.md](sound.md), [saves.md](saves.md), `tools/check_saves.py`; human speaker check open) | Sound checked by ear against a recording, and a saved adventure loads again |
| C. Reference cases | Scripted runs with pinned summaries, as in OpenDemolition | **Done** (`tools/check_cases.py`, `data/*-us-v1.001.json`, [reference-cases.md](reference-cases.md), re-pinned on `0001`–`0003`) | One command repeats them and compares |
| D. Library boundary | Which SDK and CRI functions the game calls, with evidence | **Done** ([library-boundary.md](library-boundary.md), `data/library-boundary-us-v1.001.tsv`, `data/boundary-profile-us-v1.001.tsv`, `tools/profile_boundary.py`) | A table like OpenDemolition's `library-boundary` |
| E. Native libraries | Start from katana-recomp's `native` branch | **Done** (all 7 families, 19/19 `check_cases --follow --native --play`, 3/3 `check_saves --native`; [native-libraries.md](native-libraries.md)) | Every reference case passes with them |
| F. PlayStation and Windows | Names from the PlayStation and Soul Reaver, scan of the Windows program, the open formats | **Done** (`symbols/`, [formats.md](formats.md), [symbols.md](symbols.md), [findings.md](findings.md)) | Names with evidence in `symbols/`, formats in [findings](findings.md) |
| G. For the player | Widescreen, higher resolution, 2 to 4 players, keyboard, optional Windows textures, packages | **Done** ([play.md](play.md), `bindings/`, `tools/win_textures.py`, `tools/package_player.py`, `tests/test_player_tools.py`) | Only after A to C |
| H. New code for the game | [Clean room](../cleanroom/README.md): a description, a check, an author who has never seen the original, a test against it | **One part done**: what the camera sees (`cleanroom/sight.c`) | Every call compared with the original, and something new for the player |

The original handoff records the seven development lanes as merged. The measurements above refer to that earlier work. See [validation notes](validation.md) for the scope and limitations of the released changes.

## For Andrei to decide

- Whether to propose the project patches to katana-recomp. They remain local to this repository.
- Anything about licences, releases, credits or other projects.
