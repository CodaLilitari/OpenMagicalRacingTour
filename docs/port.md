# The port: the game's own code in C

This document covers OpenMagicalRacingTour's clean-room C port of the Dreamcast US V1.001 (`T36804N`, `1ST_READ.BIN`) game code in [`port/`](../port) and how it pairs with the seven native Dreamcast library replacements in [`native/`](../native) ([docs/native-libraries.md](native-libraries.md)). How a C routine plugs into `katana-recomp`, what invariants it must respect (`ENTER`, `FRAME`, `SPEND`, `VIEW`/`EDIT`, zero mutable host `static` state for deterministic rewind/online play), and how `check`, `runs`, and `rewind` verify it are documented in [Katana's port guide](https://github.com/CodaLilitari/katana-recomp/blob/main/docs/port.md).

## Coverage

Crystal Dynamics / Prolific Publishing's GCC-compiled game code occupies `0x8C05C6A0`–`0x8C0DAD20` inside `1ST_READ.BIN`. Static reachability analysis (`python3 -B tools/mrt_port.py map`) partitions that range into **1,425 reached routines** (`434,800` SH-4 bytes) and **350 unreached routines** (`82,960` bytes, dead code or indirect-only tables).

**All 1,425 statically reached entries have C mappings.** The tables also include 16 indirect entries that were observed at runtime. The counts below describe mappings. Direct comparison coverage is reported separately.

- [The port table](../native/port-us-v1.001.csv) maps 1,423 statically reached routines (434,704 SH-4 bytes) plus 16 indirect entries to 1,439 routines in [`port/`](../port).
- **2 reached routines** (`96` bytes, `0.02%`) replaced directly by [`native/console-us-v1.001.csv`](../native/console-us-v1.001.csv).
- The seven [native library tables](native-libraries.md) map 164 distinct addresses, including the two console entries above.

Check coverage at any time with:

```sh
python3 -B tools/mrt_port.py table --check
python3 -B tools/mrt_port.py coverage
```

## Module map

| File | Subsystem | Routines | SH-4 bytes |
| --- | --- | ---: | ---: |
| **Boot, Dreamcast system, and core loop** | | | |
| [`boot.c`](../port/boot.c) | Startup, CRI Sofdec movie wrappers, VBLANK/GD-ROM callbacks, loading screens, `main` (`0x8C05DA80`) | 25 | 7,392 |
| [`dc_sys.c`](../port/dc_sys.c) | Dreamcast `bu*` VMU wrappers, Maple pad polling/mapping, debug font/console, `DC_InitSystem`, cheats | 56 | 12,768 |
| [`gameloop.c`](../port/gameloop.c) | `GAMELOOP_AllocStaticMemory`, `GAMELOOP_LevelLoadAndInit`, `GAMELOOP_DisplayFrame`, `GAMELOOP_Process`, mode transitions | 40 | 10,048 |
| [`helpers.c`](../port/helpers.c) | Small `GameTracker` / list / page helpers | 12 | 448 |
| [`mempack.c`](../port/mempack.c) | G2 `MEMPACK` linear/relocatable heap allocator | 13 | 1,056 |
| [`timers.c`](../port/timers.c) | Frame delta and fixed-point sub-frame accumulator | 5 | 768 |
| [`load.c`](../port/load.c) | Relocatable binary & script loaders (`LOAD_LoadRelocBinary`, `LOAD_LoadScriptCode`) | 5 | 832 |
| [`obtable.c`](../port/obtable.c) | Object table lookup and per-level object initialization (`OBTABLE_*`) | 4 | 800 |
| **Rendering, software GTE, animation, and effects** | | | |
| [`camera.c`](../port/camera.c) | Software PSX GTE fixed-point emulation (`RotMatrix*`, `ScaleMatrix`, `RTIR`/`RTPT`) and DC matrix/vertex pool setup | 27 | 11,872 |
| [`collide.c`](../port/collide.c) | Legacy PSX/DC model draw, near-plane clipper, BSP terrain draw, sky dome, SH-4 transform bridge, instance draw dispatch (incl. dynamic `0x8C0653E0`, `0x8C065420`) | 14 | 12,768 |
| [`draw.c`](../port/draw.c) | Terrain chunks, BSP frustum culling, animated/clipped/ghosted models, adaptive subdivision, 2D/iris/sky, `G2Quat`/Euler | 50 | 36,064 |
| [`graphics.c`](../port/graphics.c) | Split-screen viewports, ordering tables, 2D HUD model rendering, FX primitives/ribbons/splashes/shadows | 35 | 12,640 |
| [`pipe3d.c`](../port/pipe3d.c) | 3D transform pipeline, instance world matrices, animation matrix builders, facade matrices, rigid-body inverse (`PIPE3D_*`) | 21 | 21,408 |
| [`light.c`](../port/light.c) | Ambient/directional/point/spot lighting and downward shadow raycasts (`LIGHT_*`) | 15 | 5,792 |
| [`g2anim.c`](../port/g2anim.c) | Crystal Dynamics G2 animation keylists, IMA-style ADPCM/linear/const channel codecs, and Backpack pool | 33 | 4,096 |
| [`font.c`](../port/font.c) | Font print queue, glyph layout, and HUD sprite helpers | 22 | 3,968 |
| [`fx.c`](../port/fx.c) | Particle/FX pool allocator and per-frame FX list processor | 15 | 6,240 |
| [`ckamui.c`](../port/ckamui.c) | `CKamui` frame lifecycle (`BeginFrame`/`EndFrame`), PVR texture slots, and 30 Hz VMU LCD animator | 36 | 5,760 |
| [`render.c`](../port/render.c) | Low-level BSP line-of-sight raycast and PS1-to-Kamui2 packet converter (`0x8C0C2740`) | 30 | 24,256 |
| [`debug_menu.c`](../port/debug_menu.c) | Developer debug overlays, Dreamcast debug menu (`FPS`, `No Speed limit`, `Use old/new code`), pad-disconnect screen, debug camera | 55 | 23,328 |
| **Gameplay, racers, AI, collision, and scripting** | | | |
| [`instance_core.c`](../port/instance_core.c) | Instance pool (250 × 352 B), active lists, birth/death lifecycle, and per-frame instance processor (`INSTANCE_*`) | 15 | 4,192 |
| [`kart.c`](../port/kart.c) | Race/campaign tracker, lap/coin/unlock state, HUD counters, high scores (`KART_*`, incl. dynamic `0x8C08D0E0`) | 85 | 19,744 |
| [`ai.c`](../port/ai.c) | Racer AI state machine, path/route selection, rubber-banding, hazard avoidance, and spline steering | 41 | 19,616 |
| [`racer.c`](../port/racer.c) | Follow camera (`carcam.c`), kart physics, collision response, skidmarks, standings, audio triggers, post-draw FX | 50 | 30,592 |
| [`parkmap.c`](../port/parkmap.c) | Adventure park map, trophy room, high-score viewer (incl. 5 runtime-entered handlers) + instance/terrain BSP collision subsystem (`col_inst.c`) | 41 | 18,916 |
| [`maths.c`](../port/maths.c) | Fixed-point 3D math, `MATH3D_Sqrt`, trig tables, vector/angle utilities | 18 | 4,800 |
| [`splines.c`](../port/splines.c) | Multi-spline position/tangent/normal evaluation and distance stepping (`SPLINE_*`) | 20 | 6,048 |
| [`signals.c`](../port/signals.c) | Signal bytecode interpreter (`SIGNAL_HandleSignal`), delayed timers, and all 133+ opcode handlers | 149 | 17,056 |
| [`script_core.c`](../port/script_core.c) | Built-in object script table dispatch and level-begin messaging (`SCRIPT_*`) | 16 | 1,760 |
| [`obj_scripts.c`](../port/obj_scripts.c) | All 16 built-in object scripts (`Chunky`, `Generic`, `Magic`, `Powerup`, `Car`, `Gate`, `Skew`, `Zippa`, `Jiminyb`, `Flyover`, `Gengen`, `Firwrk`, `Fxgen`, `Winner`, `Night`, `Zrotate`, incl. dynamic `0x8C0CC340`) | 119 | 49,984 |
| [`rumble.c`](../port/rumble.c) | Puru Puru vibration pack patterns and per-frame decay (`RUMBLE_*`, incl. dynamic `0x8C0979A0`) | 14 | 1,664 |
| **Menus, frontend, and memory cards** | | | |
| [`glue.c`](../port/glue.c) | HUD/menu glue layout and screen dispatcher (`GLUE_Process`) | 7 | 2,686 |
| [`frontend.c`](../port/frontend.c) | Frontend sprites, character/track select, title/attract flow (incl. 5 runtime-entered handlers) | 19 | 11,608 |
| [`menus.c`](../port/menus.c) | Localized string tables (`localstr.c`), doubly-linked list helpers, menu engine, options/controls/records (`menu*.c`, incl. dynamic `0x8C0B8260`) | 109 | 15,876 |
| [`mcard.c`](../port/mcard.c) | Memory-card UI flows, VMU state machine, format/load/save serialization (`memcard.c`, `mcard.c`, `mcpsx.c`, `mcgame.c`) | 91 | 15,488 |
| **Audio glue and sound manager** | | | |
| [`audio64_glue.c`](../port/audio64_glue.c) | Intrusive voice lists, 44-voice budgeted scheduler, `SoundFile` GD-ROM I/O, Audio64 callbacks, stream pool | 59 | 8,224 |
| [`sound_sys.c`](../port/sound_sys.c) | `.PCM`/`.KAT`/`.SNC` loaders, mixer, `SOUND_Update`, voice commentary, CD-DA control, ambient & 3D SFX | 73 | 14,816 |
| [`port.c`](../port/port.c) | `PORT_REVISION(MRT_PORT_REVISION)` registration for online/netplay compatibility | — | — |

Private internal headers (`b2_common.h`, `b3_internal.h`, `b5_common.h`, `b7_scripts.h`, `b7_sound.h`, `mrt_port.h`, `mrt_port_revision.h`) provide shared helpers and revision metadata. None of the ported modules hold mutable host `static` state.

## Disassembly-verified `tools/mrt_port.py` annotations

Every entry in [`tools/mrt_port.py`](../tools/mrt_port.py) is backed by direct SH-4 disassembly of `1ST_READ.BIN`:

- **`leftovers` (permanent Shinobi 1.43 runtime only — zero game-code leftovers):**
  - `0x8C049160..0x8C049164`, `0x8C049194..0x8C049198`, `0x8C049468..0x8C04946C`, `0x8C049478..0x8C04947C`: Shinobi IRQ handler scratch `r0` and interrupted `r15` save slots (`0x8C049168`, `0x8C0492E8`).
  - `0x8C2245E4..0x8C2285E4`: 16 KiB Shinobi interrupt stack (`syThrdInitPool` via `0x8C0420AC`).
  - `0x8C231D64..0x8C239D64`: 8 × 4 KiB Shinobi backup/VMU coroutine task stacks (`0x8C04A5C8`).
  - `0x8C2418DC..0x8C241ADC` and `0x8C2419DC + (0..8) * 0x124`: Shinobi `bu` coroutine scheduler `setjmp` buffers (`0x8C053648`, `0x8C0536DE` -> `0x8C0E4918`, including `0x100`-byte `memcpy` past the `0x98`-byte `jmp_buf`).
- **`waits` (verified end-to-end by `runs` and `rewind`):**
  - `0x8C05CD80` (`MOVIE_VblankCallback`, re-enters wrapped `kr_write32_slow` via `g2_sound_dma`), `0x8C05D720` (`boot_step_frame`), `0x8C05DA80` (`main`).
  - `0x8C084040` (`GAMELOOP_DisplayFrame`), `0x8C084500` (`GAMELOOP_Process`), `0x8C0AFB60`/`0x8C0AFEA0`/`0x8C0AFF80` (`GLUE_Process` chain), `0x8C0B4500` (`trophy_room_update`), and 14 `SoundFileRead` callers (`0x8C0D2D20`–`0x8C0D5A20`): all synchronously wait on `gdFsRead` DMA into stack buffers during stream/voice opens.
- **`unset` (five original uninitialized-stack reads handled cleanly via `UNSET_ROOM`):**
  - `0x8C07A5C0` (`DRAW_GetSkyColor` writes 3 RGB bytes to a 4-byte stack word and returns all 4 bytes).
  - `0x8C091820` (`PIPE3D_InvertTransform` copies uninitialized `VECTOR.pad` at `+12` into unused `0x8C1A95D4`).
  - `0x8C0A4160` and `0x8C0A5FC0` (both copy 4-halfword `SVector`s from stack after `0x8C09EE60` writes only `x`/`y`/`z`, leaking uninitialized `.pad` into `AI_PATHS` and `CarCam`).
  - `0x8C0C86E0` (`chunky_launch_secondary` copies uninitialized 2-byte local `s_28` into `inst+0x62`).
- **`unread`:** 109 verified `void` callbacks called strictly via function pointers (`MAIN_VblankCallback` on `syChain`, terrain/BSP draw hooks, FX list callbacks, HUD coin counter, racer FX callbacks, `CKamui` global ctor/dtor thunks, menu/memcard callbacks, and Magic weapon callbacks).

## Notable original-binary quirk preserved

- **Hand-written SH-4 vertex transform kernel (`0x8C010320`, outside `0x8C05C6A0`–`0x8C0DAD20`):** retail `1ST_READ.BIN` saves `dr12` to `0x8C0103C8` and `dr14` to `0x8C0103C0`, then restores `dr12` from `0x8C0103C0` and `dr14` from `0x8C0103C8`, swapping `dr12 <-> dr14` on every call. Callers in `port/gameloop.c` preserve `fr12` explicitly across paths that reach `0x8C010320` so call-by-call checks match retail bit-for-bit.

## Verification

Verified on `main` across all **16 scripted Dreamcast cases** (the 13 core reference cases `boot_title`, `menus_options`, `menus_demo`, `adventure_start`, `timetrial_blizzard`, `timetrial_space`, `timetrial_haunted`, `timetrial_dinosaur`, `timetrial_pirates`, `response_neutral`, `response_accel`, `response_steer`, `multiplayer_2p` plus the 3 VMU memory-card lifecycle cases `save_create`, `save_overwrite`, `save_reload`):

- **`mrt_port.py table --check`:** up to date (`1,439` routines).
- The eight archived `mrt_port.py check` passes compared **973 of 1,439 port routines** over 6,685,911 calls. Interrupts or timers intervened in 669,024 calls. The logs reported no state, timing, relevant stack-pointer or unmarked-write differences. The other 466 routines have no direct comparison in this set. Entry counters and full-frame traces provide separate evidence.
- **`mrt_port.py runs`:** **16/16 identical** across all **27,341 frames** (24,135 across the 13 core cases + 3,206 across `save_create`/`save_overwrite`/`save_reload`, including byte-for-byte `A1.bin` VMU parity).
- All 13 archived rewind pairs matched across **48,212 rows** with no reported unmarked pages. This is the sum of the saved pairs. See [validation notes](validation.md).
- Earlier combined library and game build, before the audio repair and stronger checks
  - `tools/check_cases.py --follow --native --play`: **19/19 PASS** (all 13 reference cases, `response_check`, `state_roundtrip` safe points 2550..2750 exact match, and all 4 GPU vs CPU parity checks: `menus_options` 99.9896%, `adventure_start` 99.9961%, `response_accel` 99.9922%, `multiplayer_2p` 99.9964%).
  - `tools/check_saves.py --native`: **3/3 PASS** (`create`, `overwrite`, `reload`, 0 bus storage frames).
  - `tools/package_player.py --wide --scale 2`: one-command self-contained player build (`OpenMagicalRacingTour`) verified with a visually inspected `1708 × 960` widescreen Blizzard Beach race capture.
