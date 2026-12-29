# Dreamcast Playable Baseline

*Status: Milestone A1 & A2 complete (24 December 2026) — all 13/13 playable Dreamcast tracks driven to finish & results/podium screen and visually inspected.*

This documents the recompiled Dreamcast baseline (`1ST_READ.BIN`, US V1.001 `T36804N`, SHA-256 `ed5bc9d0…e6db`) built with `patches/katana-recomp/` and run through `katana-recomp`'s SDL3/OpenGL `kr_play` front end.

## Build and Run

`tools/build_dc.py` supports both the headless runner (`kr_headless`) and the live SDL3 window player (`kr_play`), including automatic CDDA audio extraction (`track02.raw`, `track04.raw`–`track18.raw` — 16 of 16 audio tracks):

```sh
python3 tools/build_dc.py /path/to/game.gdi /path/to/work --cc gcc -j 4 --play
```

The player needs SDL 3.4 or newer. Pass `--play-only` to skip `kr_headless`, or `--sdl DIR` if SDL3 is installed outside `pkg-config`. Run the resulting player directly on the extracted track folder (which supplies CDDA audio automatically):

```sh
/path/to/work/builds/kr-headless-*/kr_play /path/to/work/tracks
```

## Boot Timeline and the Title-Screen Start Behaviour

Earlier headless runs (see [handoff.md](handoff.md)) pressed Start once at frame 4,000, 4,400, or 4,800 and remained on the title screen. Visual frame inspection shows why — there is no controller or polling bug:

1. **Logo FMV (`/VLOGO.SFD`)** plays from boot until ~frame 3,850 if unskipped. Pressing **Start** (tested at frame 350) skips directly to the Main Street 3D scene.
2. **Main Street U.S.A. 3D flythrough (`/MAIN01.DDC`)** runs for ~2,700 frames (~45 seconds) from the train station down Main Street to Cinderella Castle. At frames 4,000, 4,400, 4,800, and even 6,200, this flythrough is still active. Pressing **Start** during the flythrough skips straight to Cinderella Castle, where Jiminy Cricket parachutes in (~250 frames) and displays `PRESS START BUTTON`.
3. **Title Screen (`PRESS START BUTTON`)** appears naturally around **frame 6,550** (verified still parachuting at frame 6,400, active at frame 6,600). Once `PRESS START BUTTON` is visible, a **single Start press** immediately opens the Main Menu (verified at frame 6,800 on an unskipped natural boot, and at frame 796 on a fast-skipped boot). The `A` button is ignored on `PRESS START BUTTON`; leaving it idle transitions into Demo Mode (AI race on Dinosaur `ctx1`).

## Menu Flow, Controls, and Track Unlocking

### Main Menu and Mode Entry

- **1 controller connected** (default windowed play): `ADVENTURE`, `VS` *(greyed out / skipped)*, `TIME TRIAL`, `BEST TIMES` *(greyed out until a record exists)*, `OPTIONS`.
- **2+ controllers connected** (e.g., `--agent-stdio` or `KR_MAPLE_PORTS=2`): `VS` is enabled (`2 PLAYERS`, `3 PLAYERS`, `4 PLAYERS`).
- **Adventure**: `ADVENTURE` → `NEW GAME` → `NO MEMORY CARD PRESENT` (`YES` to continue without VMU) → `/ENGLISH/VINTRO.SFD` (Start skips) → `CHOOSE YOUR CHARACTER` (`A` picks Chip) → `ENTER YOUR INITIALS` (`A`×3 for `AAA`, `A` confirms `OK!`) → `STATUS 0%` blueprint screen (`A` continues) → Walt Disney World Park Map (only **Big Thunder Mountain** is unlocked at start).
- **Time Trial**: `TIME TRIAL` → `NEW GAME` → `NO MEMORY CARD PRESENT` (`YES`) → `CHOOSE YOUR CHARACTER` → `ENTER YOUR INITIALS` → Walt Disney World Park Map. **All 13 playable tracks are immediately unlocked and selectable on the Time Trial Park Map without cheats or save files** (the cursor starts on **Blizzard Beach**).

### Verified In-Race Dreamcast Controls

Measured directly in live runs (notice `B` vs `DOWN`):

- **Accelerate**: `A` (`0x0004`) or Right Trigger
- **Brake (stop only — does not reverse)**: `B` (`0x0002`)
- **Reverse**: D-pad **Down** (`0x0020`; `B | DOWN` also reverses, and `DOWN | LEFT`/`RIGHT` reverses while steering)
- **Steer**: D-pad Left (`0x0040`) / Right (`0x0080`)
- **Pause**: Start (`0x0008`)

### Disc Level Classification (18 `.DDC` Files)

All 18 Dreamcast `.DDC` levels on the USA disc break down cleanly as:

- **10 Circuit Race Tracks** (3 laps in Time Trial and Adventure): `blizz01`, `ctx1`, `carib1`, `splash01`, `hauntm01`, `thunder1`, `jungle01`, `auto01`, `roknrol1`, `prace3`.
- **3 Arena Challenge Tracks** (4:00 countdown to collect 30 coins in Time Trial; 8 trophies in Adventure): `mgmhw1`, `ttrack1`, `typhoon1`.
- **5 Non-Race / Cutscene / Menu Levels**: `main01` (Main Street U.S.A. title flythrough), `map01` (Walt Disney World Park Map), `select1` (Character Select), `winner1` (Cinderella Castle victory podium), and `night01` (ending fireworks celebration — verified 2,474 vertices / 3,199 faces, 49 objects including `firwrk`/`jiminyw`, no `aimain__` AI race spline).

## Milestone A1 Summary (Blizzard Beach & Live Window Verification)

![Blizzard Beach milestone frames: title, main menu, race start, mid-race, finish line, and results](screenshots/blizzard-beach-a1.png)

- **Blizzard Beach (`blizz01`, Time Trial, Chip)** was driven all 3 laps to finish and results (`2:39.8 NEW!`) and replayed verbatim on unmodified stock `kr_play`.
- **Live visible WSLg window verification**: Verified directly on `DISPLAY=:0` (60 Hz, Mesa llvmpipe OpenGL 4.6, PulseAudio 44,100 Hz, 16/16 CDDA tracks loaded, 0 late audio drops) responding to staged SDL keyboard input (`KR_PLAY_INPUT` Enter presses advancing from boot through logo/flythrough/title to the Main Menu).

## Milestone A2 — Full 13-Track Completion Matrix

Every single one of the **13 playable Dreamcast tracks** (plus an **Adventure Mode 6-racer race** on Big Thunder Mountain with 5 AI opponents and item pickups) was driven from boot through menus to complete victory and results/podium screens, with start, mid-race, finish, and results frames visually inspected.

Runs used a strictly read-only external telemetry observer (`kr_play_obs` / `kr_play_obs_coin`, kept outside git; reads kart 3D pose, `aimain__` splines, and `level->introList` coin flags without writing any guest memory) to generate pure per-frame Dreamcast controller scripts (`maple_script.txt`). Five representative tracks — **Blizzard Beach (`blizz01`)**, **Space Mountain (`prace3`)**, **Disney Studios (`mgmhw1`)**, **Test Track (`ttrack1`)**, and **Typhoon Lagoon (`typhoon1`)** — were replayed verbatim on the **unmodified stock `kr_play`** binary and matched **bit-for-bit** (`0` pixels different on finish/results frames and identical render/triangle/batch counts).

### Circuit Tracks 1–5

![Milestone A2 Circuit Tracks 1–5: Blizzard Beach, Dinosaur, Pirates of the Caribbean, Splash Mountain, Haunted Mansion](screenshots/a2-circuits-1.png)

### Circuit Tracks 6–10

![Milestone A2 Circuit Tracks 6–10: Big Thunder Mountain, Jungle Cruise, Tomorrowland Speedway, Rock 'n' Roller Coaster, Space Mountain](screenshots/a2-circuits-2.png)

### Arena Tracks 11–13 (30/30 Coins) & Adventure Mode (6 Racers)

![Milestone A2 Arena Tracks 11–13 and Adventure Mode Big Thunder Mountain](screenshots/a2-arenas-adventure.png)

### Per-Track Completion & Render Evidence

| # | Track Name | `.DDC` | Mode / Goal | Park Map Path (from `blizz01`) | Completion Evidence (Chip, `AAA`) | Frames / Renders | Triangles | Dropped / Unsup. | Stock `kr_play` Replay |
|---:|---|---|---|---|---|---:|---:|---:|---|
| 1 | Blizzard Beach | `blizz01` | 3-lap circuit (TT) | *(start cursor)* | `0:54.1` / `0:52.8` / `0:52.9` = **`2:39.8` NEW!** | 12,400 / 5,881 | 7,569,445 | 0 / 0 | Verified verbatim |
| 2 | Dinosaur | `ctx1` | 3-lap circuit (TT) | `L` | `1:13.7` / `1:11.0` / `1:03.1` = **`3:27.8` NEW!** | 15,166 / 7,488 | 7,408,775 | 0 / 0 | — |
| 3 | Pirates of the Caribbean | `carib1` | 3-lap circuit (TT) | `L, U` | `1:09.0` / `1:06.4` / `1:05.6` = **`3:21.0` NEW!** | 14,755 / 7,249 | 7,941,903 | 72 / 0 | — |
| 4 | Splash Mountain | `splash01` | 3-lap circuit (TT) | `L, U, U` | `1:07.5` / `0:59.3` / `0:58.9` = **`3:05.7` NEW!** | 13,882 / 6,848 | 5,904,227 | 2 / 0 | — |
| 5 | Haunted Mansion | `hauntm01` | 3-lap circuit (TT) | `L, U, U, R` | `1:22.8` / `1:18.3` / `1:13.9` = **`3:55.0`** (Best Lap `1:13.9` NEW!) | 16,893 / 8,462 | 8,566,487 | 4 / 0 | — |
| 6 | Big Thunder Mountain | `thunder1` | 3-lap circuit (TT) | `L, U, U, R, R` | `1:21.9` / `1:17.5` / `1:12.9` = **`3:52.3` NEW!** | 16,774 / 8,035 | 9,791,783 | 3 / 0 | — |
| 7 | Jungle Cruise | `jungle01` | 3-lap circuit (TT) | `L, U, U, R, R, R, D, L, L` | `0:57.9` / `0:53.6` / `0:50.2` = **`2:41.7` NEW!** | 12,628 / 6,118 | 6,835,901 | 53 / 0 | — |
| 8 | Tomorrowland Speedway | `auto01` | 3-lap circuit (TT) | `L, U, U, R, R, R, D, L` | `1:01.8` / `0:59.5` / `0:59.6` = **`3:00.9` NEW!** | 13,755 / 7,057 | 7,876,314 | 0 / 0 | — |
| 9 | Rock 'n' Roller Coaster | `roknrol1` | 3-lap circuit (TT) | `R` | `1:18.2` / `1:15.2` / `1:08.2` = **`3:41.6` NEW!** | 15,984 / 7,966 | 6,577,167 | 0 / 0 | — |
| 10 | Space Mountain | `prace3` | 3-lap circuit (TT) | `L, U, U, R, R, R` | `1:32.4` / `1:30.3` / `1:30.2` = **`4:32.9` NEW!** | 19,203 / 9,512 | 7,612,612 | 31 / 0 | Verified (0 px diff) |
| 11 | Disney Studios | `mgmhw1` | 30-coin arena (TT) | `R, R, L` | **30/30 Coins `WINNER!`** (`1:31.9` left → **`2:28.1`**) + Podium | 11,196 / 5,499 | 5,807,029 | 0 / 0 | Verified (0 px diff) |
| 12 | Test Track | `ttrack1` | 30-coin arena (TT) | `L, U, U, R, R, R, D` | **30/30 Coins `WINNER!`** (`0:11.7` left → **`3:48.3`**; hydraulic lift `ttplat` → `terrain[10]` switch opens `ttcage__`) | 16,122 / 7,972 | 7,365,153 | 3 / 0 | Verified (0 px diff) |
| 13 | Typhoon Lagoon | `typhoon1` | 30-coin arena (TT) | `R, R` | **30/30 Coins `WINNER!`** (`0:51.6` left → **`3:08.4`**; Shipwreck-to-Mount-Mayday-bridge jump + Shark Jaw jump) + Podium | 13,587 / 6,549 | 7,000,631 | 0 / 0 | Verified (0 px diff) |
| *Adv.* | Big Thunder Mountain | `thunder1` | 3-lap Adventure (6 racers) | *(only unlocked track)* | **4th / 6**, `1:41.4` / `1:29.2` / `1:34.7` = **`4:45.3` NEW!** (AI racers + balloon/firework items active) | 20,341 / 8,999 | — | 56 / 0 | — |

## Visual Inspection & Runtime Findings

- **Stability & Polygon Coverage**: **Zero crashes, zero hangs, zero missing textures, zero `0 without a scene` renders, and zero unsupported polygons (`0 unsupported`)** across all 13 playable tracks and Adventure mode (~100M+ triangles rendered total).
- **Behind-Eye Dropped Triangles**: Small counts of near-plane/behind-eye `dropped` triangles occurred on 6 circuits and 1 arena (max 72 out of 7.94M triangles on `carib1`, 56 in Adventure `thunder1`, 53 on `jungle01`, 31 on `prace3`, 4 on `hauntm01`, 3 on `thunder1` and `ttrack1`, 2 on `splash01`; `0 dropped` on `blizz01`, `ctx1`, `auto01`, `roknrol1`, `mgmhw1`, and `typhoon1`). No visible holes or missing geometry appeared in inspected screenshots.
- **Victory Podium (`WINNER1.DDC`) Foreground Silhouette**: After pressing `A` on the arena `WINNER!` screen (`mgmhw1` and `typhoon1`), the Cinderella Castle victory podium renders Chip on 1st place with confetti and castle fireworks, plus a solid dark silhouette shape in the upper-right foreground (present identically on both `mgmhw1` and `typhoon1` podium transitions — appears to be a close foreground balloon/confetti or backlit alpha-blended mesh near the camera; worth checking in Lane E / rendering polish).
- **Arena Mechanics & Physics Verified**:
  - **Disney Studios (`mgmhw1`)**: Both perimeter high ramps (`Z=612`) and both symmetric center studio jump ramps (`Z=366..390`, `aialt` splines) launch cleanly and collect mid-air coins.
  - **Test Track (`ttrack1`)**: Both high-banked outdoor loops (cold chamber + hot chamber), indoor ramp to `Z=600`, moving hydraulic lift (`ttplat` rising from `Z=600` to `Z=1200`), floor trigger signal `terrain[10]` (flips `ttswoff_` → `ttswon__` green lights and starts `ttcage__` spline to raise the crash-test cage), and coin `#70` inside the unlocked cage all execute accurately.
  - **Typhoon Lagoon (`typhoon1`)**: Boat water physics, A-frame wooden jump ramps (`#64`, `#65`), upper Mount Mayday boardwalk (`Z=600`), Shipwreck-hull-to-volcano-bridge 5-coin stunt jump (`#68 → #70 → #74 → #75 → #76` peaking at `Z=1129` and landing cleanly at `Z=600`), and the Shark Jaw (`jawz____`) launch for coin `#62` all work accurately.
- **Unhandled Sound Driver Requests** (on baseline patch `0001` before Lane B's patch `0003`): `MANATEE2` `0x80`, `0x81`, `0x85`; `AUDIO64` `0x98`, `0x9A`, `0x9B` (subsequently resolved by Lane B in `patches/katana-recomp/0003-*`).
- **BIOS Flashrom Notices**: Startup logs `bios flashrom` (`pr 8c04f708`, `8c04f75e`, `8c050488`) and `code at 8c00fa00 is a copy of a known function`; no malfunction observed.
- **Software OpenGL Pacing**: Under Mesa llvmpipe on WSLg at `--scale 1`, 243 of 869 frames in the 15-second live windowed run were >4 ms late (mostly during 3D Main Street rendering) while PulseAudio stayed intact with 0 dropped sound buffers.

## Tested vs. Not Tested (Lane A)

- **Tested**:
  - Full `tools/build_dc.py` build of `kr_headless`, `kr_play`, and 16/16 CDDA track extraction from verified US V1.001 GDI.
  - Live visible WSLg OpenGL window (`DISPLAY=:0`), PulseAudio connection, and staged keyboard input (`KR_PLAY_INPUT`).
  - Complete end-to-end playable runs and visual frame inspection on **all 13/13 playable Dreamcast tracks** (10 circuits × 3 laps + 3 arenas × 30/30 coins) plus 1 Adventure Mode 6-racer race (`thunder1`), with verbatim unmodified stock `kr_play` determinism verified on 5 tracks (`blizz01`, `prace3`, `mgmhw1`, `ttrack1`, `typhoon1`).
- **Not tested in Lane A** (covered by other lanes or open for host hardware):
  - Audio quality by human ear / real speakers (Lane B inspected rendered WAVs + CD-DA sample subtraction; human speaker check remains for Andrei).
  - VMU save/load round-trips (covered by Lane B in `docs/saves.md`).
  - 2–4 player split-screen VS mode (2-player split-screen determinism covered by Lane C; 3–4 player and interactive multiplayer untested).
  - Full Adventure Mode multi-track progression / unlocking all tracks and characters in Adventure mode / reaching the `night01` ending sequence in-game.
  - Physical Dreamcast/USB gamepad input, hardware-accelerated GPU pacing, and Windows host builds.
