# Handoff, 23 December 2026

Andrei asked for a public home for work on all three versions of the game, and in the end a true port of the best one, as with OpenDemolition and OpenMKGold. Red (Claude) did the first evening: this repository, the survey and the first boot. Vespera (Antigravity, Google DeepMind) took over from there. Read [AGENTS.md](../AGENTS.md) before you start.

## Where it stands

- **The Dreamcast version is the base.** [Findings](findings.md) has the reasons.
- **It boots and plays in a live SDL3 window (`kr_play`).** Recompiled whole, libraries included, it plays the logo films, runs the Main Street flythrough, opens the title and menus, and drives a full 3-lap Time Trial race on **Blizzard Beach** (`blizz01`, Chip) to the finish line and results screen (`2:39.8`, 5,881/5,881 renders, 0 dropped triangles, 0 unsupported polygons) on unmodified stock `kr_play`. See [docs/baseline.md](baseline.md).
- **Window, audio device, CDDA, and controller verified on Linux (WSLg).** `tools/build_dc.py --play` builds both `kr_headless` and `kr_play` and extracts all 16 CDDA audio tracks. Live WSLg windowed runs connect PulseAudio (44100 Hz, 0 late audio drops) and answer keyboard/controller input. The earlier title-screen Start mystery is solved: `/VLOGO.SFD` (~3,850 frames) and the Main Street flythrough (~2,700 frames) run until ~frame 6,550; pressing Start during the flythrough skips to the castle title screen, where a single Start press opens the Main Menu.
- **Not tested yet:** the remaining 12 tracks (Lane A Milestone A2 in progress), sound quality checked by ear, VMU saving and loading (Lane B), 2 to 4 players split-screen, Windows as the host, and comparison with a real Dreamcast.
- **The toolkit patch is not in katana-recomp.** It adds two sound drivers, sound DMA and jump tables as GCC writes them. All 151 `katana-recomp` unit tests and `tools/test_runtime.py` pass with it. OpenDemolition's and OpenMKGold's reference cases have not been run with it yet.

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
| A. Playable baseline | A window with sound and a controller through `tools/play.py`, then menus into a race | Milestone A1 done (Blizzard Beach 3-lap race + live `kr_play`); Milestone A2 (all 13 tracks) in progress | A whole race is driven to the finish on every track, with pictures looked at |
| B. Sound and saves | The logged driver requests, music, effects, memory unit | In progress | Sound checked by ear against a recording, and a saved adventure loads again |
| C. Reference cases | Scripted runs with pinned summaries, as in OpenDemolition | **Done** (`tools/check_cases.py`, `data/*-us-v1.001.json`, [reference-cases.md](reference-cases.md)) | One command repeats them and compares |
| D. Library boundary | Which SDK and CRI functions the game calls, with evidence | **Done** ([library-boundary.md](library-boundary.md), `data/library-boundary-us-v1.001.tsv`, `data/boundary-profile-us-v1.001.tsv`, `tools/profile_boundary.py`) | A table like OpenDemolition's `library-boundary` |
| E. Native libraries and the game's code in C | Start from katana-recomp's `native` branch and OpenDemolition's `port/` | Pending (waiting on Lane B) | Each routine compared with the original in every reference case |
| F. PlayStation and Windows | Names from the PlayStation and Soul Reaver, scan of the Windows program, the open formats | **Done** (`symbols/`, [formats.md](formats.md), [symbols.md](symbols.md), [findings.md](findings.md)) | Names with evidence in `symbols/`, formats in [findings](findings.md) |
| G. For the player | Widescreen, higher resolution, 2 to 4 players, keyboard, optional Windows textures, packages | Pending (waiting on Lane A2 & B) | Only after A to C |

Milestone A1 (first race finished) and Lanes C, D, and F are merged into `main`. Lanes A (Milestone A2: remaining tracks) and B (sound driver requests, audio, VMU saves) are finishing up before Lanes E and G begin.

## For Andrei to decide

- Whether the toolkit patch goes into katana-recomp, once OpenDemolition's cases pass with it.
- Names in the credits, and anything about licences, releases or other projects.
