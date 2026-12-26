# Native libraries

OpenMagicalRacingTour replaces all seven Dreamcast SDK and middleware library families from [docs/library-boundary.md](library-boundary.md) with clean-room C implementations in `native/`, backed by `katana-recomp`'s `native` runtime services (`kr_backup.h`, `kr_files.h`, `kr_maple.h`, `kr_voice.h`, `kr_mixer.h`, `kr_film.h`, `kr_picture.h`, `kr_console.h`).

[tools/build_dc.py](../tools/build_dc.py) enables the seven native library families and the C game routines by default. Use `--baseline` for the raw recompiled libraries and game routines. [Validation notes](validation.md) distinguish the original measurements from the later audio retest.

---

## 1. Summary of native library families

| Phase | Family | Override table | Implementation | Replaced entries | Retired Dreamcast hardware / middleware | Verification status |
| --- | --- | --- | --- | ---: | --- | --- |
| 1 | Saves (Shinobi `bu*`) | [backup-us-v1.001.csv](../native/backup-us-v1.001.csv) | [mrt_backup.c](../native/mrt_backup.c) | 16 | Maple VMU storage DMA frames, Flash VMU protocol | **Verified**: `check_saves.py --native` 3/3 (create, overwrite, reload; 0 bus storage frames) |
| 2 | Files & CDDA (Shinobi `gdFs*`) | [files-us-v1.001.csv](../native/files-us-v1.001.csv) | [mrt_files.c](../native/mrt_files.c) | 42 | GD-ROM BIOS syscalls (`0x8C0000BC`), sector-read polling | **Verified**: all 13 `--follow --native` reference cases load `.DDC`/`.SFD`/`.KAT`/`.STR` + 16/16 CDDA tracks |
| 3 | Controllers (Shinobi `pd*`) | [maple-us-v1.001.csv](../native/maple-us-v1.001.csv) | [mrt_maple.c](../native/mrt_maple.c) | 14 | Maple bus DMA controller polling, `0xA05F6Cxx` | **Verified**: 1P/2P scripted runs (`multiplayer_2p`), control divergence (`response_check`), 32-slot service pump |
| 4 | Audio64 (`ac*` low-level seam) | [sound-us-v1.001.csv](../native/sound-us-v1.001.csv) | [mrt_sound.c](../native/mrt_sound.c) | 18 | `AUDIO64.DRV` ARM7 driver, AICA MMIO/command ring, AICA IRQ `0xB20`, G2 DMA | **Verified**: SFX, 4-bit DISDL volume, relative pitch `0x98`, master volume `0x81`, ADPCM voice-end & `.STR` streaming callbacks (`0x8C0D2560`, `0x8C0D4160`) |
| 5 | Movies (CRI Sofdec `mwPly*` + Sega `sd*`) | [movies-us-v1.001.csv](../native/movies-us-v1.001.csv) | [mrt_movies.c](../native/mrt_movies.c) | 24 | CRI Sofdec, `syThrd` worker threads, YUV HW converter, Sega `sd*`, `MANATEE2.DRV`, G2 DMA ch0 | **Verified**: `VLOGO.SFD` & `VINTRO.SFD` MPEG-1 + resampled ADX audio via `kr_film.h` + `kr_mixer_set_preclip`; visually compared frame-for-frame |
| 6 | Graphics (Kamui2) | [graphics-us-v1.001.csv](../native/graphics-us-v1.001.csv) | [mrt_graphics.c](../native/mrt_graphics.c) | 25 | Kamui2 PVR/TA registers, CH2 TA DMA, object lists, region arrays | **Verified**: `kr_picture.h` submission, 6 MiB coalescing VRAM allocator, 5 guest-RAM TA list slices compatible with `0x8C066D00` HUD text SQ writer; `gpu:menus_options` 99.9899% parity (`kr_play` OpenGL vs CPU) |
| 7 | Console (Shinobi `sy*` + TMU1) | [console-us-v1.001.csv](../native/console-us-v1.001.csv) | [mrt_console.c](../native/mrt_console.c) | 25 | SH-4 VBR interrupts, Holly IRQ masks, TMU1/TMU2 registers, RTC MMIO, FlashROM BIOS, G2 DMA suspend/resume | **Verified**: `kr_events_to` VBLANK + EOR dispatch, 0 interrupts across all 7 boundary scenarios |
| **Total** | | **7 CSV tables** | **7 C files** | **164** | | Counts exclude headers. Two console entries also cover statically reached game routines. |

---

## 2. Boundary profile before and after native replacement

Running [tools/profile_boundary.py](../tools/profile_boundary.py) across all seven gameplay/save/multiplayer scenarios (`boot-demo`, `menus-options`, `adventure-btm`, `timetrial-blizzard`, `vmu-save`, `vmu-load`, `vs-2player`) measures hardware device retirement directly:

| Metric | Raw recompiled baseline | All 7 native libraries |
| --- | ---: | ---: |
| Hardware interrupts taken | 171,295 | **0** |
| Device work inside interrupts (`holly`, `ta-poly`, `sound-ram`, `pvr`, `timer`, `clock`, `maple`, `gdrom-call`, `sh4`) | 14,724,330 | **0** |
| Library calls touching hardware devices | 73 functions | **1** (`0x8C016660` pure descriptor helper billed during `kmLoadTexture` VRAM uploads) |
| GD-ROM BIOS calls | 35,611 | **0** |
| Maple bus / VMU storage frames | 114,776 | **0** |
| AICA sound RAM / MMIO / G2 DMA accesses | 13,000,000+ | **0** |
| Hardware YUV blocks | 2,274 | **0** |
| PVR / TA register accesses | 378,175 | **0** |

The only remaining low-level accesses in the full native build are:

1. **64-bit VRAM texture uploads (`0xA4xxxxxx`)**: written via `kr_write32` inside `mrt_graphics.c` (`kmLoadTexture`) and `mrt_movies.c` (twiddled RGB565 movie frames), which route through `katana-recomp`'s runtime VRAM aperture and invalidate `kr_play`'s OpenGL texture cache automatically.
2. **Direct Store Queue HUD text writer (`0x8C066D00`)**: game code inside `0x8C05C6A0..0x8C0DAD20` writes `QACR0`/`QACR1` and store-queue bursts directly into `KMVERTEXBUFFDESC.pCurrentPtr`. Because `mrt_graphics.c` places all five TA list slices in guest RAM (`0x8Cxxxxxx`) inside the game's 2 MiB vertex buffer, `0x8C066D00` appends straight into the guest RAM list buffer without touching `0x10000000` TA hardware until `0x8C066D00` is ported to C.
3. **Boot stub cache control (`0x8C010000`)**: 2 SH-4 `CCR` accesses per run at startup before entering `main`.

---

## 3. Architectural details and verified behavior

### Phase 1 — Saves ([mrt_backup.c](../native/mrt_backup.c))
- Uses `kr_backup.h` (`kr_backup_load`/`kr_backup_save`/`kr_backup_delete`/`kr_backup_exists`/`kr_backup_free`/`kr_backup_info`) to read and write standard 128 KiB VMU images (`A1.bin`) directly without Maple storage transactions.
- Preserves the game's exact `WDWORLDQ_MRT` 5-block VMS header, CRC-16, and save-slot CRC verification.

### Phase 2 — Files and CDDA ([mrt_files.c](../native/mrt_files.c))
- Uses `kr_files.h` (`kr_files_init`, `kr_files_open`, `kr_files_read`, `kr_files_seek`, `kr_files_close`, `kr_files_cd_play`/`stop`/`pause`/`continue`) for all ISO9660 file I/O and 16/16 CDDA audio tracks.
- Emits `files: read fad ...` diagnostics when `KR_LOG_FILES=1` is set so [tools/check_cases.py](../tools/check_cases.py) verifies disc reads identically on native builds.

### Phase 3 — Controllers ([mrt_maple.c](../native/mrt_maple.c))
- Polls host controllers via `kr_maple_port_read` for ports A–D in the VBLANK callback (`0x8C05065E`, registered via `syChainAddHandler(0x900, ...)`), matching Dreamcast 60 Hz frame sampling for scripted inputs and 2P–4P split-screen.
- Commits active-high/active-low button masks, `press`/`release` edges, trigger hysteresis (`0xC0`/`0xA0`), and stick axes into `PDS_PERIPHERAL` (`0x8C22FDA0`) in `pdExecPeripheralServer` (`0x8C046BD6`), and drives Shinobi's 32-slot peripheral service table (`0x8C240114`).
- Registers `kr_state_block("mrt-maple", ...)` for deterministic save-state and rollback rewind.

### Phase 4 — Audio64 ([mrt_sound.c](../native/mrt_sound.c))
- Replaces the 18 low-level `ac*` hardware entry points (`acSystemInstallDriver` `0x8C0DD522`, `acSystemShutdown`, `acSendCommand`, `acDigiGetCurrentReadPosition`, `acInt*`, `acG2*`, `acDma*`) with `kr_voice.h` and `kr_mixer.h`, keeping Audio64's pure-software `amBank`/`amHeap`/`amSound`/`amStream` layer intact.
- Implements AUDIO64 1.90b.1 semantics verified during Phase 4: first free sound RAM offset `0x30040`, 4-bit DISDL send levels in commands `0x96`/`0xAD`, relative pitch offset command `0x98` tracking per-voice `base_pitch[64]`, master volume `0x81`, `kr_voice_view`/`kr_voice_edit` for `acG2*`, and VBLANK draining of `kr_voice_come()` into `*(uint32_t*)0x8C19144C` so `SOUND_VoiceEndCallback` (`0x8C0D2560`) and `SOUND_StreamUserCallback` (`0x8C0D4160`) fire unchanged.
- Registers `kr_state_block("mrt-sound", ...)` for save-state/rewind safety.

### Phase 5 — Movies ([mrt_movies.c](../native/mrt_movies.c))
- Replaces all 10 Sega `sd*` entries (`0x8C022400..0x8C022DAC`), all 10 CRI Sofdec `mwPly*` entries (`0x8C026A40..0x8C0420E6`), and the 4 player-handle vtable methods (`0x8C02736A`, `0x8C0274C6`, `0x8C0276B4`, `0x8C0276E2`).
- Opens `.SFD` streams via `kr_files_place` + `kr_disc_read_file` + `kr_film_open`, converts decoded MPEG-1 YCbCr frames to twiddled RGB565 into a 512×512 Kamui texture (`kmCreateTextureSurface` -> `0xA4xxxxxx`), draws via `kmStartVertexStrip`/`kmSetVertex`, and mixes resampled ADX audio into `kr_mixer_set_preclip`.

### Phase 6 — Graphics / Kamui2 ([mrt_graphics.c](../native/mrt_graphics.c))
- Replaces all 25 hardware-facing Kamui2 functions called by the game while keeping the 12 pure-software strip-head/copy/version helpers (`kmGetVersionInfo`, `kmChangeStrip*`, `kmGenerateStripHead*`, `kmCopy`, `0x8C011160`) recompiled.
- Stages all 5 TA lists inside the game's 2 MiB guest RAM `pVertexBuffer`, flushes non-empty lists to `kr_picture_pass`/`kr_picture_send` in `kmEndPass`, submits background planes (`vtype` 0, 1, and textured) and look parameters (`FPU_CULL_VAL`, `PT_ALPHA_REF`, `FB_X_CLIP`/`FB_Y_CLIP`) to `kr_picture_draw`, and synchronizes VBLANK flip pacing (`r4 != 1` flips on VBLANK; `r4 == 1` renders without flipping for split-screen viewports).
- Manages a 6 MiB coalescing texture free-list (`0x200000..0x7FFFFF`) with exact handling for normal, twiddled-mipmap (`+4`), and small VQ (`+0x800` index table) uploads in `kmLoadTexture`.
- Registers `kr_state_block("mrt-graphics", ...)` for save-state/rewind safety.

### Phase 7 — Console ([mrt_console.c](../native/mrt_console.c))
- Replaces Shinobi `syHw*`, `syChain*`, `syTmrGen*`, `syRtc*`, `syCfg*`, `syBt*`, `syG2Dma*` plus the game's direct TMU1 helpers (`TIMER_InitTmu1` `0x8C09F8A0` and `TIMER_ReadTmu1` `0x8C09F920`).
- Registers `kr_events_to(mrt_console_events, 0)` so `KR_AT_BLANK` updates graphics VBLANK counts and dispatches active `0x900` `syChain` callbacks in ascending priority order, while `KR_PICTURE_DRAWN` signals end-of-render to `mrt_graphics.c`.
- Clears `SR.BL` and `SR.IMASK` in `syHwInit`/`syHwInit2`, derives 12.5 MHz (`KR_CPU_HZ / 16`) TMU1/TMU2 counts from `kr_cycles`, derives `SY_RTC_DATE` from `kr_clock()`, returns US/English/NTSC (`'0'`/`'1'`)/VGA defaults for FlashROM/boot queries, and exits cleanly via `kr_leave()`.
- Registers `kr_state_block("mrt-console", ...)` for save-state/rewind safety.

---

## 4. Verification commands and known edge cases

Run the full verification suite against a native build:

```sh
python3 -B tools/check_cases.py --runner WORK/builds/kr-headless-*/kr_headless \
    --boot WORK/boot/1ST_READ.BIN --disc WORK/tracks --follow --native
python3 -B tools/check_saves.py --native \
    WORK/builds/kr-headless-*/kr_headless WORK/boot/1ST_READ.BIN WORK/tracks
```

Verified results with all seven native libraries active:
- `tools/check_cases.py --follow --native`: **15/15 PASS** (all 13 gameplay/boot/track/multiplayer/response cases, `response_check` `pre=0px`, `post N/A=294883`, `A/S=295863`, and `state_roundtrip` exact match across safe points `2550..2750`).
- `tools/check_saves.py --native`: **3/3 PASS** (`create`, `overwrite`, `reload`, 0 Maple bus storage frames).
- `kr_play` OpenGL vs CPU preview parity (`--native --case menus_options`, matching fixed-frame script): **PASS** (`within_8=99.9899%`, 31 pixels beyond tolerance out of 307,200).

### Honest edge cases and limitations
- **Optional Maple sub-peripherals**: Puru Puru vibration (`pdVibMx*`) and VMU LCD display writes (`pdLcd*`) are cleanly stubbed (no host rumble/LCD backend).
- **Audio64 DSP effect send**: AICA DSP microprogram send commands (`0x95`, `0x9A`, `0x9B`) are accepted as no-ops (matching `katana-recomp`'s unmodelled AICA DSP).
- **Fixed-frame vs `--follow` scripts with `kr_play`**: `kr_play` runs without `KR_TRACE` watch-following, so GPU vs CPU parity (`--play`) compares matching fixed-frame scripts (`--native` without `--follow`) rather than watch-following scripts.
- **Game code porting**: Native libraries retire Dreamcast hardware/SDK dependencies; porting the game's own routines (`0x8C05C6A0`–`0x8C0DAD20`) to readable C proceeds incrementally in `port/` via [tools/mrt_port.py](../tools/mrt_port.py).
