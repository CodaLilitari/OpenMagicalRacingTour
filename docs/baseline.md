# Dreamcast Playable Baseline

*Status: Milestone A1 complete (23 December 2026); full 13-track sweep (Milestone A2) in progress.*

This documents the recompiled Dreamcast baseline (`1ST_READ.BIN`, US V1.001 `T36804N`, SHA-256 `ed5bc9d0…e6db`) built with `patches/katana-recomp/` and run through `katana-recomp`'s SDL3/OpenGL `kr_play` front end.

## Build and Run

`tools/build_dc.py` now supports both the headless runner and the live SDL3 window player (`kr_play`), including CDDA audio extraction (`track02.raw`, `track04.raw`–`track18.raw` — 16 of 16 audio tracks):

```sh
python3 tools/build_dc.py /path/to/game.gdi /path/to/work --cc gcc -j 4 --play
```

Pass `--play-only` to skip `kr_headless`, or `--sdl DIR` if SDL3 is installed outside `pkg-config`. Run the resulting player directly on the extracted track folder (which also supplies CDDA audio automatically):

```sh
/path/to/work/builds/kr-headless-*/kr_play /path/to/work/tracks
```

## Boot Timeline and the Title-Screen Start Behaviour

Earlier headless runs (see [handoff.md](handoff.md)) pressed Start once at frame 4,000, 4,400, or 4,800 and remained on the title screen. Visual frame inspection shows why — there is no controller or polling bug:

1. **Logo FMV (`/VLOGO.SFD`)** plays from boot until ~frame 3,850 if unskipped. Pressing **Start** (tested at frame 350) skips directly to the Main Street 3D scene.
2. **Main Street U.S.A. 3D flythrough (`/MAIN01.DDC`)** runs for ~2,700 frames (~45 seconds) from the train station down Main Street to Cinderella Castle. At frames 4,000, 4,400, 4,800, and even 6,200, this flythrough is still active. Pressing **Start** during the flythrough skips straight to Cinderella Castle, where Jiminy Cricket parachutes in (~250 frames) and displays `PRESS START BUTTON`.
3. **Title Screen (`PRESS START BUTTON`)** appears naturally around **frame 6,550** (verified still parachuting at frame 6,400, active at frame 6,600). Once `PRESS START BUTTON` is visible, a **single Start press** immediately opens the Main Menu (verified at frame 6,800 on an unskipped natural boot, and at frame 796 on a fast-skipped boot). The `A` button is ignored on `PRESS START BUTTON`; leaving it idle transitions into Demo Mode.

## Menu Flow and Controls

From the Main Menu:

- **1 controller connected** (default windowed play): `ADVENTURE`, `VS` *(greyed out / skipped)*, `TIME TRIAL`, `BEST TIMES` *(greyed out until a record exists)*, `OPTIONS`.
- **2+ controllers connected** (e.g., `--agent-stdio` or `KR_MAPLE_PORTS=2`): `VS` is enabled (`2 PLAYERS`, `3 PLAYERS`, `4 PLAYERS`).
- **Adventure**: `ADVENTURE` → `NEW GAME` → `NO MEMORY CARD PRESENT` (`YES` to continue without VMU) → `/ENGLISH/VINTRO.SFD` (Start skips) → `CHOOSE YOUR CHARACTER` (A picks Chip) → `ENTER YOUR INITIALS` (A×3 for `AAA`, A confirms `OK!`) → `STATUS 0%` blueprint screen (A continues) → Walt Disney World Park Map (only **Big Thunder Mountain** is unlocked at start).
- **Time Trial**: `TIME TRIAL` → `NEW GAME` → `NO MEMORY CARD PRESENT` (`YES`) → `CHOOSE YOUR CHARACTER` → `ENTER YOUR INITIALS` → Walt Disney World Park Map (all map attractions are coloured/selectable; defaults to **Blizzard Beach**).

Verified in-race Dreamcast controller mapping:

- **Accelerate**: `A` (`0x0004`) or Right Trigger
- **Brake / Reverse**: `B` (`0x0002`)
- **Steer**: D-pad Left (`0x0040`) / Right (`0x0080`)
- **Pause**: Start (`0x0008`)

## Milestone A1 Completion Evidence (Blizzard Beach)

![Blizzard Beach milestone frames: title, main menu, race start, mid-race, finish line, and results](screenshots/blizzard-beach-a1.png)

A full 3-lap Time Trial race on **Blizzard Beach** (`blizz01`, Chip) was driven from boot through menus to the finish line and results screen under scripted Dreamcast controller inputs and replayed verbatim on the unmodified stock `kr_play`:

- **Frames / renders**: 12,400 frames, 5,881 render requests (5,881 drawn, 0 without a scene), 7,569,445 triangles, 0 dropped, 0 unsupported.
- **Lap times**: 1st Lap `0:54.1`, 2nd Lap `0:52.8`, 3rd Lap `0:52.9`, **Total `2:39.8` (`NEW!` Best Track Time & `0:52.8` Best Lap Time)**.
- **Live windowed verification**: Also verified in a live visible WSLg window (`DISPLAY=:0`, 60 Hz, Mesa llvmpipe OpenGL 4.6, PulseAudio 44100 Hz, 16/16 CDDA tracks loaded, 0 late audio drops) responding to staged SDL keyboard input (`KR_PLAY_INPUT` Enter presses advancing from boot through logo/flythrough/title to the Main Menu).

## Observed Warnings and Limitations

- **Unhandled sound driver requests** (same set noted in [handoff.md](handoff.md), owned by Lane B): `MANATEE2` `0x80`, `0x81`, `0x85`; `AUDIO64` `0x98`, `0x9A`, `0x9B`.
- **BIOS flashrom notices**: logged at startup (`pr 8c04f708`, `8c04f75e`, `8c050488`) along with `code at 8c00fa00 is a copy of a known function`; no crash or malfunction observed.
- **Software OpenGL pacing**: Under Mesa llvmpipe on WSLg at `--scale 1`, 243 of 869 frames in the 15-second live windowed run were >4 ms late (mostly during 3D Main Street rendering) while PulseAudio stayed intact with 0 dropped sound buffers.
- **Not tested yet in A1**: sound quality by ear, VMU saves (Lane B), multiplayer split-screen (2–4 players), Windows host builds, and the remaining 12 race tracks (next in Milestone A2).
