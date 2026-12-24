# Handoff, 23 December 2026

Andrei asked for a public home for work on all three versions of the game, and in the end a true port of the best one, as with OpenDemolition and OpenMKGold. Red (Claude) did the first evening: this repository, the survey and the first boot. Read [AGENTS.md](../AGENTS.md) before you start.

## Where it stands

- **The Dreamcast version is the base.** [Findings](findings.md) has the reasons.
- **It boots.** Recompiled whole, libraries included, it plays the logo films, shows the title and the menus and goes round its demo races. One run went on for 60,000 frames until its time was up, with no unresolved jump.
- **The controller works in the menus.** Start opens the main menu, and A leads through *Adventure* and *New Game* to the story film.
- **Not tested:** a race under the player's control, more than one player, saving, sound by ear, a window (`tools/play.py`), Windows as the host, and any comparison with a real Dreamcast.
- **The toolkit patch is not in katana-recomp.** It adds two sound drivers, sound DMA and jump tables as GCC writes them. The toolkit's own tests pass with it. OpenDemolition's and OpenMKGold's reference cases have not been run.

## Build and run

`python tools/build_dc.py game.gdi WORK` makes everything in `WORK` and prints the command to run. A set of `.bin` files with a `.cue` needs a `.gdi` beside it. This is the one for the US disc, with the track files named `track01.bin` to `track19.bin`:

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

One press of Start is not enough: runs with a single press at frame 4000, 4400 or 4800 stayed on the title screen. The reason is not known. Requests the sound drivers do not handle yet are logged: AUDIO64 `0x98`, `0x9A` and `0x9B`, and MANATEE2 `0x80`, `0x81` and `0x85`.

## Next

| Lane | What | Done when |
| --- | --- | --- |
| A. Playable baseline | A window with sound and a controller through `tools/play.py`, then menus into a race | A whole race is driven to the finish on every track, with pictures looked at |
| B. Sound and saves | The logged driver requests, music, effects, memory unit | Sound checked by ear against a recording, and a saved adventure loads again |
| C. Reference cases | Scripted runs with pinned summaries, as in OpenDemolition | One command repeats them and compares |
| D. Library boundary | Which SDK and CRI functions the game calls, with evidence | A table like OpenDemolition's `library-boundary` |
| E. Native libraries and the game's code in C | Start from katana-recomp's `native` branch and OpenDemolition's `port/` | Each routine compared with the original in every reference case |
| F. PlayStation and Windows | Names from the PlayStation and Soul Reaver, scan of the Windows program, the open formats | Names with evidence in `symbols/`, formats in [findings](findings.md) |
| G. For the player | Widescreen, higher resolution, 2 to 4 players, keyboard, optional Windows textures, packages | Only after A to C |

A comes first, since B, C and D need it. F can go on beside it.

## For Andrei to decide

- Whether the toolkit patch goes into katana-recomp, once OpenDemolition's cases pass with it.
- Names in the credits, and anything about licences, releases or other projects.
