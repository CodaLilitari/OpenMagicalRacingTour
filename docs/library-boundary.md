# The library boundary

OpenMagicalRacingTour follows the same architecture as [OpenDemolition](https://github.com/CodaLilitari/OpenDemolition) and [katana-recomp](https://github.com/CodaLilitari/katana-recomp/blob/main/docs/architecture.md): keep the game's own recompiled SH-4 code, and replace the Dreamcast SDK and middleware libraries with native C implementations at the functions the game calls. The headless baseline that boots today runs the original libraries over `katana-recomp`'s Dreamcast hardware models; this document defines the exact boundary between game code and libraries for Dreamcast US V1.001 (`1ST_READ.BIN`, T-36804N, load address `0x8C010000`, SHA-256 `ed5bc9d0a2a1914a77cb90a989642ce383808f8639362fc29d63a2a24073e6db`), verifies every edge with disassembly and runtime evidence, and maps each family onto `katana-recomp`'s `native` branch (`runtime/lib/`).

All addresses below are Dreamcast SH-4 virtual addresses in `1ST_READ.BIN`. Where an SDK function name comes from strings, register proofs, or unambiguous call/vtable geometry it is marked **confirmed**; where inferred from neighbours, arguments, or call sites it is marked **likely** or **guess** (matching [symbols/mrt_dc_us_v1.001.csv](../symbols/mrt_dc_us_v1.001.csv)).

---

## 1. Exact game-code range (`0x8C05C6A0`–`0x8C0DAD20`)

The verified C/C++ game-code range is **`0x8C05C6A0`–`0x8C0DAD20`** (`[0x8C05C6A0, 0x8C0DAD20)`).

### Alignment and edge proofs

- **Compiler alignment signature**: The game's own C/C++ translation units were compiled with `sh-elf-gcc`, which aligns every function entry to a **32-byte boundary** (`addr & 0x1F == 0`). Of 1,769 discovered entries inside `[0x8C05C6A0, 0x8C0DAD20)`, **1,759** are 32-byte aligned; the only 10 non-32-byte entries (`0x8C0B05DE`–`0x8C0B8902`) are interior jump-table targets inside GCC game functions. By contrast, Kamui2, Sega `sd*`, CRI Sofdec/ADX, Shinobi 1.43, Audio64, and SHC `libc` use 2-byte/4-byte alignment (Hitachi SHC / assembler).
- **Lower edge (`0x8C05C6A0`)**:
  - `0x8C05BDD8`–`0x8C05BE76` is Katana startup `syStart` (fills `0x8C00C000`–`0x8C00F400` with `"SEGA"`, zeroes `.bss`, calls `0x8C0466D8`, enters `main` at `0x8C05DA80`, and exits via `0x8C046756`).
  - `0x8C05BEC0`–`0x8C05C68E` is SHC stdio/debug stream code referencing `stdin`/`stdout` (`0x8C05C502`, 2-byte aligned), followed by zero padding to `0x8C05C6A0`.
  - `0x8C05C6A0` is the first 32-byte-aligned GCC game function: a small wrapper called directly from `main` (`0x8C05DA80`) that calls CRI Sofdec pre-init (`0x8C026C84`), immediately followed by the movie player wrapper (`0x8C05C6C0` `"VINTRO.SFD"`, `0x8C05C7E0` `"manatee2.drv"`, `0x8C05C940` `"Out of memory"`).
- **Upper edge (`0x8C0DAD20`)**:
  - `0x8C0DAC60`–`0x8C0DAD0E` is `SCRIPT_Firwrk` (built-in object script `"firwrk__"` in `object_script_table` at `0x8C191390`, 32-byte aligned GCC code), followed by its literal pool and zero padding to `0x8C0DAD20`.
  - `0x8C0DAD20` is `acDmaInstallAlternateTransferManager` (error string `"acDmaInstallAlternateTransferManager - DMA handler already installed"`), the first function of Audio64 (`Ver 9.0.b.3 Nov 01 1999`).

### Two boundary exceptions to keep in mind

1. **Game SH-4 assembly 3D module below the lower edge (`0x8C010030`–`0x8C01061F`)**: Linked immediately after the 48-byte boot stub (`0x8C010000`–`0x8C01002F`) and before Kamui2 (`0x8C010620`) are 10 pure-software hand-written SH-4 assembly routines (`0x8C010104`–`0x8C01050C`). Disassembly proves these are **Prolific's own 3D geometry/lighting routines**, not an SDK library: they load Crystal Dynamics 16-bit integer vertex triplets (`mov.w @r4+, r1`), transform through `ftrv xmtrx`, project with constants at `0x8C0100A0`, pack 2×-clamped RGB bytes, touch zero hardware, and `0x8C0103D4` calls directly back into C game code at `0x8C0633E0` (172,078 times in the runtime profile). Because they sit outside `0x8C05C6A0:0x8C0DAD20`, `boundary.py` and `KR_BOUNDARY` list them as 10 calls and 1 callback (`0x8C0633E0`); they **stay recompiled** (or port alongside the game's C code, like `copy_aligned_8` in OpenDemolition).
2. **Dreamcast Audio64 platform glue inside the game range (`0x8C0D2000`–`0x8C0D36B0`)**: Compiled with GCC at 32-byte alignment inside the game range, these functions are Prolific's own Dreamcast port layer for Audio64 (`SoundFileOpen`/`Read`/`Close`/`Rewind`/`GetSize` at `0x8C0D2CC0`–`0x8C0D30C6`, `SOUND_InitAudio64` at `0x8C0D35C0`, and 7 callback hooks registered into Audio64). They stay inside the game range and become dead code once Audio64 is replaced natively.

---

## 2. Static boundary table

[data/library-boundary-us-v1.001.tsv](../data/library-boundary-us-v1.001.tsv) lists every function outside `0x8C05C6A0`–`0x8C0DAD20` directly called or jumped to by code inside that range: **226 functions** (**97** reaching Dreamcast hardware blocks, **129** pure-software). The game also contains **498** unresolved register-indirect calls and jumps, which are resolved dynamically in Section 3.

Reproduce the static table from your own US V1.001 `1ST_READ.BIN`:

```sh
python3 -B katana-recomp/tools/boundary.py ../work/boot/1ST_READ.BIN \
  --game 0x8C05C6A0:0x8C0DAD20 \
  --names symbols/mrt_dc_us_v1.001.csv \
  --tsv data/library-boundary-us-v1.001.tsv
```

| Column | Meaning |
| --- | --- |
| `callers` | Distinct game functions that call or jump to the boundary function directly |
| `functions`, `code` | Library functions reachable through resolved calls from this entry, and their SH-4 instruction count |
| `indirect` | Unresolved register-indirect calls/jumps inside the reachable library subgraph (above zero means static hardware reach is a lower bound) |
| `hardware` | Hardware address blocks referenced by literals inside reachable library functions |

### Family-by-family summary (static and runtime)

| Address range | Family | Static fns | Static HW | Static callers | Runtime called | Runtime dev | Native replacement plan |
| --- | --- | ---: | ---: | ---: | ---: | ---: | --- |
| `0x8C010030`–`0x8C01061F` | Game SH-4 asm 3D math/transform module | 10 | 0 | 16 | 9 | 0 | **Stays recompiled** (game code) |
| `0x8C010620`–`0x8C0223FF` | Kamui2 (`16,3,2,4`) & KAMUI-Darkness (`1,3,0,4`) | 37 | 24 | 85 | 27 | 14 | Replace with `kr_picture.h` + `kr_console.h` (or keep TA translator behind `kmRender` first) |
| `0x8C022400`–`0x8C026A3F` | Sega Sound Driver `sd*` (`MANATEE2.DRV`) | 9 | 8 | 9 | 8 | 4 | **Retire with Sofdec** (only used for `.SFD` movie audio) |
| `0x8C026A40`–`0x8C043FFF` | CRI Sofdec (`mwPly 2.01`) & ADX/ADXF (`5.53`) | 10 | 6 | 10 | 19 | 8 | Replace with `kr_film.h` (native MPEG-1 + ADX) |
| `0x8C044000`–`0x8C04614B` | Shinobi 1.43 `gdFs 1.07` (files & CDDA) | 15 | 2 | 40 | 22 | 8 | Replace with `kr_files.h` + native CDDA track player |
| `0x8C04614C`–`0x8C047453` | Shinobi 1.43 `pd 1.46` / `pdLcd` / `pdVib` (Maple) | 13 | 6 | 22 | 8 | 1 | Replace with `kr_maple.h` (plus optional LCD/rumble stubs) |
| `0x8C047454`–`0x8C04998F` | Shinobi 1.43 `sy*` (system, TMU, FlashROM, chain, heap) | 21 | 18 | 72 | 19 | 12 | Replace `syHw`/`syTmr`/`syCfg`/`syChain`/`syBt` via `kr_console.h`; `syMalloc`/`syFree` can stay recompiled or move native |
| `0x8C049990`–`0x8C05C68E` | Shinobi 1.43 `bu 1.44` (VMU backup) & `syStart`/stdio | 17 | 1 | 22 | 23 | 0 | Replace `bu*` with `kr_backup.h` |
| `0x8C0DAD20`–`0x8C0E329E` | Audio64 (`9.0.b.3`, `ac*`/`am*` for `AUDIO64.DRV`) | 61 | 25 | 139 | 53 | 21 | Replace with `kr_voice.h` + native bank/stream loader |
| `0x8C0E32C0`–`0x8C0E4526` | Shinobi 1.43 upper tail (`syBt*`, `syRtc*`, `syG2*`) | 8 | 5 | 11 | 7 | 5 | Replace `syRtc*`/`syBt*` via `kr_console.h`; `syG2*` retires with Audio64 |
| `0x8C0E4528`–`0x8C0E829F` | SHC/Shinobi `libc` & `libm` | 17 | 0 | 98 | 14 | 0 | **Stays recompiled** |
| `0x8C0E82A0`–`0x8C0EFFFF` | GCC `crt` (`__main`), `libgcc`, C++ EH | 8 | 2 | 123 | 6 | 0 | **Stays recompiled** |
| **Total** | | **226** | **97** | **647** | **215** | **73** | |

*(Note: `0x8C0F11B0`–`0x8C0F739A` holds CRI Sofdec SH-4 assembly MPEG/IDCT/YUV helpers invoked via internal function pointers from `0x8C03xxxx`; game code never calls them directly.)*

---

## 3. Dynamic runtime profile

[data/boundary-profile-us-v1.001.tsv](../data/boundary-profile-us-v1.001.tsv) merges seven scripted `KR_BOUNDARY=8c05c6a0:8c0dad20` runs produced by [tools/profile_boundary.py](../tools/profile_boundary.py):

```sh
python3 -B tools/profile_boundary.py \
  PATH_TO_TRACE_RUNNER ../work/boot/1ST_READ.BIN ../work/tracks ../work/profile
```

### Toolkit fix required for accurate profiling (`0002` patch)

CRI Sofdec runs its MPEG-1 decoder on a preemptive Shinobi `syThrd` worker thread with a private stack (`0x8C22C3BC`), well below the main thread's stack (`0x8CFFFF04`). When VBLANK preempts that worker thread, `syThrd` switches `R15` back to the main thread stack before executing `rte`, and later tears down the worker thread when the movie ends so its interrupted `(pc, sp)` never resumes. On an unpatched `katana-recomp` runner, `kr_boundary_resume` only matched exact `(pc, sp)`, leaving `unfinished=1` permanently after frame ~212 and suppressing all subsequent boundary attribution. [patches/katana-recomp/0002-boundary-profile-resume-across-thread-switch.patch](../patches/katana-recomp/0002-boundary-profile-resume-across-thread-switch.patch) fixes `kr_boundary_resume` to pop interrupted frames whose stack pointer lies below the resumed `R15` (while keeping `KR_ENTER`'s check exact) and adds a regression test in `tests/test_trace.c`.

### Scenario coverage

| Case | Virtual frames | YUV blocks | TA blocks | Renders | Entries | Interrupts | Unfinished | Subsystems exercised |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | --- |
| `boot-demo` | 9,000 | 1,712 | 14,767,272 | 5,611 | 204 | 61,418 | 0 | Boot, `VLOGO.SFD`, Main Street flythrough, Title, Dinosaur & Space Mountain demo races |
| `menus-options` | 1,710 | 62 | 3,240,824 | 771 | 189 | 8,924 | 0 | Title, menus, Options screen, FlashROM audio mode write (`syCfgSetSoundMode`) |
| `adventure-btm` | 4,500 | 195 | 8,077,747 | 2,107 | 213 | 24,258 | 0 | Adventure Mode, `VINTRO.SFD`, character select, Big Thunder Mountain race + weapons + pause |
| `timetrial-blizzard` | 5,010 | 62 | 8,197,747 | 2,374 | 211 | 26,785 | 0 | Time Trial, Blizzard Beach full race + steering + pause/resume |
| `vmu-save` | 3,000 | 119 | 2,026,308 | 1,413 | 227 | 16,126 | 0 | Fresh formatted `A1.bin` VMU, Park Map -> Pause -> Save Game (`WDWORLDQ_MRT`, 5 blocks) |
| `vmu-load` | 2,400 | 62 | 1,989,072 | 1,095 | 214 | 12,567 | 0 | Boots with saved `A1.bin`, Load Game -> reads `WDWORLDQ_MRT` -> enters Park Map |
| `vs-2player` | 3,300 | 62 | 6,024,771 | 2,070 | 207 | 21,217 | 0 | `KR_MAPLE_PORTS=2`, scripted Port A + Port B inputs, 2P split-screen Blizzard Beach race |
| **Merged total** | **28,920** | **2,274** | **44,323,999** | **15,441** | **236** | **171,295** | **0** | **215 calls (73 dev, 29 stubs), 16 callbacks, 5 direct** |

- **Static overlap**: **185 of 226** static boundary functions were called (81.9%); **41** were never called in these runs.
- **Dynamic-only (30 functions)**: 26 are tail-jump targets of stubs/vtables (`gdFs*`, `bu*`, `mwPly*`, `syTmrInit`, `syThrdInitPool`, `syG2DmaInit`), and **4** are CRI Sofdec handle-vtable methods called through a player handle pointer (`mwPlyDestroy` `0x8C02736A`, `mwPlyStartFname` `0x8C0274C6`, `mwPlyStop` `0x8C0276B4`, `mwPlyGetStat` `0x8C0276E2`).
- **41 uncalled static functions** (all accounted for):
  - **Shutdown/exit-only (7)** called from `DC_ShutdownSystem` (`0x8C067260`) or error traps: `gdFsFinish` (`0x8C044BF2`), `pdExitPeripheral` (`0x8C046D30`), `syBtExit` (`0x8C047454`), `syHwFinish` (`0x8C048E96`), `syMallocFinish` (`0x8C049576`), `buExit` (`0x8C049A72`), `syRtcFinish` (`0x8C0E339A`).
  - **Called only from interrupt context (2)**: `sdSysServer` (`0x8C022D4C`) and `gdFsExecServer` (`0x8C044D4C`) are called inside `MOVIE_VblankCallback` (`0x8C05CD80`) during VBLANK interrupts, so their device work is billed under `in interrupts` rather than main-thread `call` entries.
  - **Optional peripherals not attached in headless runs (4)**: Puru Puru vibration (`pdVibMxStart` `0x8C046F3E`, `pdVibMxStop` `0x8C046F6C`) and VMU LCD display write (`pdLcdWrite` `0x8C04614C`, `pdLcdIsExist` `0x8C0462B0` — `kr_maple.c`'s memory unit implements storage only).
  - **Error/removal/debug/rare paths (28)**: `buUnmount` (`0x8C049D84`, VMU hot-unplug), `gdFsSeek` (`0x8C044422`, `SoundFileRewind`), `syMallocStat` (`0x8C04957A`), `syBtGetBootSystemID` (`0x8C0E32C0`), Audio64 unused/error/DSP-send paths (`acDmaSuspend`, `acDmaResume`, `acErrorSet`, `amSoundSetEffectsBuss`, `amSoundReleaseVoiceChannel`, `amStreamAllocateVoiceChannels_8c0e0724`, `amStreamRewind`, `amStreamGetMemoryRequirement`), unused Kamui2 strip/render variants (`0x8C010CC0`, `0x8C010DA0`, `0x8C010E60`, `0x8C011160`, `0x8C012F60`, `0x8C013360`, `0x8C0149A0`, `0x8C014A40`, `0x8C016320`, `0x8C016D20`), 1 asm 3D helper (`0x8C01015A`), and 5 `libc`/`libm`/GCC EH helpers (`0x8C0E4578`, `sqrtf` `0x8C0E4A0C`, `vsprintf` `0x8C0E4B4C`, `0x8C0E84A0`, `0x8C0E8C40`).
- **Work inside interrupts (`in interrupts`)**: `ta-poly: 8,898,563` (Kamui2 EO-list / CH2 DMA continuation inside VBLANK/TA IRQs), `sound-ram: 3,438,123` + `sound-reg: 404` (Audio64 ARM-interrupt stream/voice servicing and Manatee2 `sdSysServer`), `holly: 1,427,718`, `sh4: 397,705`, `pvr: 378,175`, `timer: 199,862`, `clock: 114,776`, `maple: 114,776` (60 Hz Maple controller + VMU polling), `gdrom-call: 35,611`, `vram: 735`.
- **Outside any call (`outside any call`)**: `cache-control: 14` (2 CCR accesses per run in boot stub `0x8C010000` before entering `main`).

---

## 4. Subsystem deep dives

### 4.1 Graphics: Kamui2 (`0x8C010620`–`0x8C0223FF`)

Unlike OpenDemolition — where game code writes Tile Accelerator (TA) polygon commands directly to `0xE0000000` with `QACR0=0x10` — Magical Racing Tour uses **Kamui2's main-RAM vertex buffer mode** via its `CKamui` C++ wrapper (`0x8C0AE800`–`0x8C0AFA00`, singleton at `0x8C14B714`, `KMSystemConfigStruct` at `0x8C14B720`, `KMVertexBuffDesc` at `0x8C14B970`):

- **Initialization** (called from `DC_InitSystem` `0x8C0670E0` and `CKamui` setup):
  - `kmInitDevice` (`0x8C0146E0`, **confirmed**, 7 calls): takes `r4=0` (`KM_DREAMCAST`), zeroes 8 MB VRAM (`vram: 14,680,064`), references `"kamui2 Ver 16,3,2,4 Build:Jul 23 1999 11:31:35"`.
  - `kmSetDisplayMode` (`0x8C016120`, **confirmed**, 7 calls): `r4=0x31, r5=0, r6=1, r7=0` (NTSC 640×480 RGB565).
  - `kmSetWaitVsyncCount` (`0x8C010840`, **likely**, 7 calls): `r4=1`.
  - `kmSetSystemConfiguration` (`0x8C010620`, **likely**, 25 calls): configures `0x8C14B720` (`vram: 2,241,450`, `pvr: 97`).
  - `kmSetEORCallback` (`0x8C010880`, **likely**, 7 calls): passes `0x8C14B960`.
  - Confirmed PVR register setters (all verified via `0x8C01FD60` writing `0xA05F8000 + offset`): `kmSetBorderColor` (`0x8C016080` -> `0xA05F8040` `VO_BORDER_COL`), `kmSetCullingRegister` (`0x8C0160C0` -> `0xA05F8078` `FPU_CULL_VAL`), `kmSetPunchthroughPolygonAlphaThreshold` (`0x8C0162C0` -> `0xA05F811C` `PT_ALPHA_REF`, called with `0xFF`).
- **Textures**:
  - `kmCreateTextureSurface` (`0x8C010EA0`, **confirmed**, 9,710 calls), `kmLoadTexture` (`0x8C014840`, **confirmed**, 9,685 calls, `vram: 8,522,484`), `kmFreeTexture` (`0x8C012D80`, **likely**, 5,664 calls).
- **Per-frame submission** (called from `0x8C0AF1E0`–`0x8C0AF486` in exact textbook order):
  1. `kmSetRegionClipping` (`0x8C016280`, **likely**, 26,216 calls — sets `(0, 0, 640, 480)` or split-screen viewports into `0x8C1D49FC+0x0808..0x0814`).
  2. `kmBeginScene` (`0x8C010A60`, **confirmed**, 15,446 calls, `pvr: 51,403, vram: 25,494`).
  3. `kmBeginPass` (`0x8C0108C0`, **confirmed**, 15,446 calls, `pvr: 51,403, sq-control: 92,676, ta-poly: 4,673`).
  4. Geometry submission into Kamui2's RAM vertex buffer via Store Queues (`QACR0/1 = 0x0C`): `kmStartVertexStrip` (`0x8C016360`, **confirmed**, 32,310 calls), `kmSetVertex` (`0x8C016540`, **confirmed**, 37,641,237 calls), `kmSetVertexQuad` (`0x8C0165C0`, **likely**, 6,359,122 calls), plus strip-header builders (`0x8C012DE0` `kmGenerateStripHead03`, `0x8C0130E0` `kmGenerateStripHead05`, `0x8C0135E0` `kmGenerateStripHead`) and unnamed strip parameter mutators (`0x8C010DE0`, 6,133,684 calls masking `0xFFE00000`, and `0x8C014600`, 15,441 calls taking ARGB `0xE0E000E0`).
  5. `kmEndPass` (`0x8C010F60`, **confirmed**, 15,441 calls).
  6. `kmRender` (`0x8C014AC0`, **confirmed**, 15,441 calls): triggers SH-4 CH2 DMA from Kamui2's RAM vertex buffer to TA FIFO (`ta-poly: 35,397,628`, `holly: 74,361`, `pvr: 118,448`, `sh4: 148,722`) and starts the PVR2 render.
  7. `kmEndScene` (`0x8C011100`, **confirmed**, 15,441 calls): waits for render/VSYNC (`timer: 3,655,768`, `sq-control: 3,946,168`).
- **Background & misc**: `kmSetBackGroundPlane` (`0x8C014BC0`, **likely**, 63 calls), unnamed PVR helper `0x8C010C80` (18 calls, `pvr: 54`, calls `0x8C016D60` & `0x8C017260` — **guess**: frame-buffer / flip or render-mode switch).

### 4.2 Files and CDDA: Shinobi `gdFs 1.07` (`0x8C044000`–`0x8C04614B`)

Every `gdFs` entry dispatches through the static vtable at `0x8C0599EC` (stored into `0x8C05BBB8` by `gdFsInit_impl` `0x8C044BC0`). Runtime profiling caught two swapped static guesses in the initial symbol survey: `0x8C044384` is **`gdFsChangeDir`** (not `gdFsOpen`), and `0x8C044C7E` is **`gdFsOpen`** (not `gdFsChangeDir`).

| Stub | Target (vtable slot) | Name | Confidence | Runtime calls | Evidence / devices |
| --- | --- | --- | --- | ---: | --- |
| `0x8C04548E` | `0x8C044BC0` (`+0x0C`) | `gdFsInit` | confirmed | 7 | Once per run from `DC_InitSystem`; `gdrom-call: 168`, `gdrom-sectors: 28` |
| `0x8C044BF2` | `0x8C04569C` (`+0x14`) | `gdFsFinish` | confirmed | 0 | Shutdown-only (`0x8C067260`) |
| `0x8C044384` -> `0x8C044C26` | `0x8C0456FE` (`+0x20`) | `gdFsChangeDir` | confirmed | 82 | Reads ISO-9660 directory sectors (`gdrom-sectors: 237`, `gdrom-call: 948`) |
| `0x8C044C7E` | `0x8C045930` (`+0x3C`) | `gdFsOpen` | confirmed | 635 | Filename args (`"Error.pvr"`, etc.); paired 1:1 with `gdFsClose` |
| `0x8C04439C` | direct | `gdFsClose` | confirmed | 635 | Closes handle; paired 1:1 with `gdFsOpen` |
| `0x8C0443D4` | direct | `gdFsGetFileSize` | confirmed | 434 | `(handle, &size)` before `gdFsRead` |
| `0x8C044422` | direct | `gdFsSeek` | likely | 0 | Called by `SoundFileRewind` (`0x8C0D2CC0`) |
| `0x8C0444C6` | direct | `gdFsRead` | confirmed | 385 | `gdrom-call: 1,525`, `gdrom-sectors: 64,626`, `cache-control: 167` |
| `0x8C044D34` | `0x8C045AE4` (`+0x54`) | `gdFsGetDrvStat` | confirmed | 2,267,582 | Polled every main-loop iteration (`0x8C05DC8E`) for tray-open check (`gdrom-call: 2,267,582`) |
| `0x8C044D4C` | `0x8C045B1C` (`+0x58`) | `gdFsExecServer` | confirmed | 0 (IRQ) | Called inside `MOVIE_VblankCallback` (`0x8C05CD80`) |
| `0x8C044D64` | `0x8C045BEC` (`+0x5C`) | `gdFsDaPlay` | confirmed | 11 | `(start_track, end_track, repeat=15)`, e.g. `(18, 18, 15)` Main Street; `gdrom-call: 22` |
| `0x8C044D94` | `0x8C045DF0` (`+0x64`) | `gdFsDaStop` | confirmed | 5 | 0 args; stops CDDA (`gdrom-call: 8`) |
| `0x8C044DAC` | `0x8C045E9A` (`+0x68`) | `gdFsDaPause` | confirmed | 6 | 0 args; pauses CDDA (`gdrom-call: 6`) |
| `0x8C044DCE` | `0x8C045F56` (`+0x6C`) | `gdFsDaContinue` | confirmed | 4 | `r4=15` (repeat); resumes CDDA (`gdrom-call: 4`) |
| `0x8C044D06` | `0x8C045BAC` (`+0x74`) | `gdFsEntryErrFuncAll` | confirmed | 7 | Registers `GDROM_ErrorCallback` (`0x8C05CFE0`) |

### 4.3 Controllers, VMU LCD, and Rumble: Shinobi `pd*` (`0x8C04614C`–`0x8C047453`)

Runtime profiling also corrected `0x8C0467E0` (previously guessed as `pdExecPeripheralServer`): `0x8C0467E0` is **`pdInitPeripheral`** (called once per run from `DC_InitSystem` `0x8C067160`, `maple: 28, holly: 35`), whereas **`0x8C046BD6`** is **`pdExecPeripheralServer`** (called 2,267,582 times from `0x8C05DCAA` in the main loop and inside `MOVIE_VblankCallback`).

- **Controllers**: `pdGetPeripheral` (`0x8C046D06`, 57,612 calls) and `pdGetPeripheralInfo` (`0x8C046D78`, 57,612 calls) are pure-RAM readers of Maple state populated during VBLANK interrupts (`maple: 114,776` in `in interrupts`). In `vs-2player`, Port A and Port B both receive scripted inputs cleanly.
- **VMU LCD**: `pdLcdCheckReady` (`0x8C0461B2`, 64 calls) and `pdLcdGetDirection` (`0x8C0461FC`, 94 calls) are polled by `0x8C0ADFE0` (30 Hz from `MAIN_VblankCallback`); `pdLcdWrite` (`0x8C04614C`) and `pdLcdIsExist` (`0x8C0462B0`) stay uncalled without an LCD sub-peripheral.
- **Puru Puru Vibration**: `RUMBLE_Process` (`0x8C097580`) polls `pdVibMxIsReady` (`0x8C046ED4` -> `0x8C046FA8`, 76,480 calls); `pdVibMxStart` (`0x8C046F3E`) and `pdVibMxStop` (`0x8C046F6C`) stay uncalled without a vibration pack.

### 4.4 Saves / VMU Backup: Shinobi `bu 1.44` (`0x8C049990`–`0x8C053FFF`)

Exercised end-to-end across `vmu-save` (creates 5-block `"WDWORLDQ_MRT"` / `"WDworldquest:MRT"` on `A1.bin`, visually verified `SAVING GAME` -> `AAA 0%`) and `vmu-load` (reads `"WDWORLDQ_MRT"`, visually verified `STATUS 0%` -> Park Map). None of the `bu*` calls hit hardware directly in main-thread context; all Maple block reads/writes happen inside VBLANK interrupt callbacks while the game spins in `0x8C05F028` calling **`buIsReady` (`0x8C04A20C`, 5,805,152 calls across 2 runs)**.

Key entry points: `buInit` (`0x8C049990`), `buExit` (`0x8C049A72`), `buSetCompleteCallback` (`0x8C049C02` -> `0x8C04AA4C`), `buSetProgressCallback` (`0x8C049C08` -> `0x8C04AA68`), `buMount` (`0x8C04A584`), `buUnmount` (`0x8C049D84`), `buGetDiskInfo` (`0x8C049C1A` -> `0x8C04B0D6`), `buStat` (`0x8C049CC4` -> `0x8C04D31A`), `buGetFileInfo` (`0x8C049DB2` -> `0x8C04B9A8`), `buIsExistFile` (`0x8C04A29C` -> `0x8C04D1C8`), `buGetFileSize` (`0x8C049C9C` -> `0x8C04B372`), `buLoadFile` (`0x8C04A1AC` -> `0x8C04C5B2`), `buSaveFile` (`0x8C04A330` and `0x8C04A388`), `buIsReady` (`0x8C04A20C`), `buMakeVmsHeader` (`0x8C04EC08`), and `buCalcBackupFileSize` (`0x8C04EE00`).

### 4.5 Movies & Sega `sd*` (`0x8C022400`–`0x8C043FFF`)

Magical Racing Tour uses **two separate AICA ARM sound drivers** and swaps them around every FMV (`0x8C05C7E0`–`0x8C05CC50`):

1. **Before a movie**: calls `amShutdown` (`0x8C0DF206`) to stop `AUDIO64.DRV`, initializes CRI Sofdec (`mwPlyInitSofdec` `0x8C026A40`, `mwPlySetDefVer` `0x8C026CBE`, `mwPlyEntryErrFunc` `0x8C0420E6`), then initializes Sega's sound library (`sdLibInit` `0x8C022510`, `sdMemBlkCreate` `0x8C022594`, `sdMemBlkSetPrm` `0x8C022750`, `sdDrvInit` `0x8C022400` uploading `MANATEE2.DRV`, `sdMemBlkDestroy` `0x8C02262C`, `sdSndSetMasterVolume` `0x8C0228EC`).
2. **During playback** (`VLOGO.SFD`, `VINTRO.SFD`): creates the player (`mwPlyCalcWorkCprmSfd` `0x8C028A16`, `mwPlyCreate` `0x8C026FEC`), starts by filename via the handle vtable (`mwPlyStartFname` `0x8C0274C6`), installs `MOVIE_VblankCallback` (`0x8C05CD80`, which pumps `pdExecPeripheralServer`, `sdSysServer`, `gdFsGetDrvStat`, `gdFsExecServer`), and loops per frame calling `mwPlyExecSvrHndl` (`0x8C028354`, 4,612 calls, reading 22,425 GD-ROM sectors and submitting 8,186,400 YUV blocks), `mwPlyVsyncHndl` (`0x8C0420E0` -> `0x8C041DEC`), `mwPlyExecDrawSvr` (`0x8C0283B0`, `ta-poly: 22,800`), and `mwPlyGetStat` (`0x8C0276E2`, 4,604 calls). Background MPEG-1 decoding runs on a `syThrd` worker thread initialized at startup via `mwPlyPreInitSofdec` (`0x8C026C84` -> `0x8C0420AC` -> `syThrdInitPool` `0x8C047A0C`).
3. **After a movie**: calls `mwPlyStop` (`0x8C0276B4`), `mwPlyDestroy` (`0x8C02736A`), `sdSysFinish` (`0x8C022C1C`, wiping AICA RAM `sound-ram: 4,718,772`), `mwPlyFinishSofdec` (`0x8C026BA8` -> `0x8C026CA8`), and calls `SOUND_InitAudio64` (`0x8C0D35C0`) to reload `AUDIO64.DRV`!

**Consequence for native replacement**: Sega `sd*` (`0x8C022400`–`0x8C026A3F`) is **never used during gameplay** — replacing CRI Sofdec with `kr_film.h` (native MPEG-1 + ADX decoding) simultaneously retires all 9 `sd*` functions and `MANATEE2.DRV` completely!

### 4.6 Gameplay Sound: Audio64 (`0x8C0DAD20`–`0x8C0E329E`)

All 61 static Audio64 boundary functions (53 called at runtime) are invoked from Prolific's sound module (`0x8C0D2000`–`0x8C0D7200`). Nearly every function carries an exact `"ac* - ..."` or `"am* - ..."` error string (**confirmed**), and the 14 unnamed helpers (`acErrorGetLast`, `acG2WaitForFifo`, `acIntInstall*`, `acIntSetChainId`, `acSystemDelay`, `amErrorGetLast`, `amGetDriverFileName`, `amFileInstallCallback`, `amMemAlloc`/`Free`/`InstallCallbacks`, `amStreamOpenDispatch`, `amStreamInstallIoCallback`) were confirmed by disassembly:

- **Init/Shutdown** (`SOUND_InitAudio64` `0x8C0D35C0`, called 16 times across 7 runs — once at boot plus once after each movie): installs 7 platform hooks (`0x8C0D3100`–`0x8C0D35A0`), selects and loads `"audio64.drv"`, calls `amInit` (`0x8C0DF244`, `sound-reg: 8,304, sound-ram: 83,584`), and tears down via `amShutdown` (`0x8C0DF206`, `sound-reg: 4,608`) before every movie.
- **Banks & DSP**: `amBankGetSize` / `amBankLoad` / `amBankTransfer` (`0x8C0DD7CC`/`816`/`734`, 38 transfers: `amdsp.kat` + per-level `<level>.kat`, `sound-ram: 2,028,102`), `amDspFetchProgramBank` (`0x8C0DE0C8`), `amDspFetchOutputBank` (`0x8C0DE124`), `amHeapAlloc` (`0x8C0DE358`, 156 calls) / `amHeapFree` (`0x8C0DE5D4`, 78 calls), plus `amFileLoad` (`0x8C0DF45C`, e.g. `"smallloop.pcm"`).
- **One-shot / looping voices**: `amSoundFetchSample` (`0x8C0DFDE2`, 824 calls), `amSoundAllocateVoiceChannel` (`0x8C0DFF58`, 824 calls), `amSoundPlayRaw` (`0x8C0E04B2`, 824 calls), `amSoundSetVolume` (`0x8C0E012A`, 9,869 calls), `amSoundSetPan` (`0x8C0E017C`, 9,869 calls), `acDigiSetPitch` (`0x8C0DC726`, 9,869 calls), `amSoundStop` (`0x8C0E0278`, 397 calls), `acDigiClose` (`0x8C0DC6E0`, 5,166 calls).
- **CDDA mixer**: `acCdSetVolume` (`0x8C0DD04C`, 9,490 calls) and `acCdSetPan` (`0x8C0DD09E`, 7 calls).
- **Audio streams** (`.STR` / memory buffers, e.g. `"jmc070.str"` Jiminy Cricket voice lines): `amStreamInit` (`0x8C0E0990`), `amStreamInitBuffer` (`0x8C0E0A44`), `amStreamOpenDispatch` (`0x8C0E23A6`), `amStreamSetBufferSizes` (`0x8C0E0E0E`), `amStreamSetBuffers` (`0x8C0E0E6A`/`102A`), `amStreamAllocateVoiceChannels` (`0x8C0E1072`), `amStreamPrimeBuffers` (`0x8C0E118A`), `amStreamInstallUserCallback` (`0x8C0E0C1C`), `amStreamStart` (`0x8C0E1BC2`), `amStreamSetVolume` (`0x8C0E1628`, 6,111 calls), `amStreamSetPan` (`0x8C0E173C`, 43 calls), `amStreamPlaying` (`0x8C0E1AA0`), `_amStreamSetStereoVoiceChannels_8c0e1f72` (6,830 calls — stream server pump!), `amStreamStop` (`0x8C0E17E0`), `amStreamClose` (`0x8C0E1B68`).
- **Hardware spin**: `acG2WaitForFifo` (`0x8C0DB44E`, 6,221 calls) polls `SB_FFST` (`0xA05F688C`) mask `0x11`; `SOUND_AcDmaTransferCallback` calls `syG2DmaSuspend`/`syG2DmaResume` (67,712 pairs).

### 4.7 System, Timers, FlashROM, RTC & Heap: Shinobi `sy*` (`0x8C047454`–`0x8C04998F` and `0x8C0E32C0`–`0x8C0E4526`)

Notice that **Shinobi 1.43 splits across two regions** in link order: the main block (`0x8C044000`–`0x8C05C68E`) before game code, and an **upper tail (`0x8C0E32C0`–`0x8C0E4526`)** linked immediately after Audio64 containing `syBt*`, `syRtc*`, `syG2*`, and BIOS vector trampolines (correcting earlier notes that lumped `0x8C0E32C0`+ into GCC runtime).

- **Hardware / Interrupts / BootROM**: `syHwInit` (`0x8C048E5C` -> `syTmrInit` `0x8C047BFC`), `syHwInit2` (`0x8C048E86` -> `syG2DmaInit` `0x8C0E3E00`), `syHwFinish` (`0x8C048E96`), `syChainAddHandler` (`0x8C0489E8`, 41 calls for VBLANK `0x900` and AICA `0xB20`), `syChainDeleteHandler` (`0x8C048CF0`, 29 calls), `syBtCheckBoot` (`0x8C0E32FA`), `syBtExit` (`0x8C047454`).
- **FlashROM config (`syCfg*`)**: `syCfgInit`/`syCfgExit` (`0x8C047478`/`8A`, 16 pairs), `syCfgGetLanguage` (`0x8C047548`), `syCfgGetBroadcast` (`0x8C0475A6`), `syCfgGetRegion` (`0x8C0475D0`), `syCfgGetSoundMode` (`0x8C0474CA`), and `syCfgSetSoundMode` (`0x8C047494`, called in `menus-options` when toggling stereo/mono).
- **Timers & RTC (high-frequency polls!)**:
  - `syTmrGenSetInt`/`syTmrGenStart` (`0x8C047DBA`/`A0`) start TMU channel 2, and `syTmrGenGetCount` (`0x8C047EC4`) is polled **2,267,582 times** in the main loop (`0x8C05DC54`).
  - `syRtcInit` (`0x8C0E3370`) initializes the AICA RTC (`clock: 84, holly: 378`); **`syRtcGetDate` (`0x8C0E33D2`, 5,725,952 calls)** and **`syRtcDateToCount` (`0x8C0E34C8`, 5,725,944 calls)** are called in a tight loop from `0x8C05DC08` / `0x8C09FB9C` (and once for the VMU save timestamp).
- **Heap**: `syMallocInit` (`0x8C049540`, initializes 13.67 MB heap at `0x8C254E20` size `0x00DAB1E0`), `syMalloc` (`0x8C0495EE`, 347 calls), `syFree` (`0x8C0496A0`, 216 calls), `syMallocFinish` (`0x8C049576`). Pure software (aside from SR interrupt masking), so it can stay recompiled.

### 4.8 C Library, `libm`, and `libgcc` (`0x8C0E4528`–`0x8C0EFFFF`)

Pure-software code that **stays recompiled**: `memcpy` (`0x8C0E47B0`), `memset` (`0x8C0E4870`), `printf` (`0x8C0E48D8`), `sprintf` (`0x8C0E49D0`), `vsprintf` (`0x8C0E4B4C`), `strcat` (`0x8C0E4A4C`), `strchr` (`0x8C0E4A6C`), `strcmp` (`0x8C0E4A88`), `strcpy` (`0x8C0E4A9C`), `strlen` (`0x8C0E4AB0`), `strncmp` (`0x8C0E4AC0`), `sqrtf` (`0x8C0E4A0C`), 5 single-precision `libm` wrappers (`0x8C0E4528`, `0x8C0E4578`, `0x8C0E4618`, `0x8C0E4668`, `0x8C0E4980`), GCC `__main` (`0x8C0E8340`), `__fixunssfsi` (`0x8C0E8380`), `__movstrSI` (`0x8C0E83C8`), `__movstrSI12_i4` (`0x8C0E83F2`), `__sdivsi3` (`0x8C0E840E`, 21,437,361 calls), `__udivsi3` (`0x8C0E8448`, 975,630 calls), and two uncalled C++ EH helpers (`0x8C0E84A0`, `0x8C0E8C40`).

---

## 5. Direct hardware accesses from inside game code

Unlike OpenDemolition (30 game functions directly feeding TA FIFO + framebuffer readback), Magical Racing Tour's game code accesses **zero PVR2 registers, zero TA-FIFO addresses, zero VRAM/framebuffer memory, zero sound registers/RAM, zero GD-ROM registers, and zero Maple registers**.

Only **5** functions inside `0x8C05C6A0`–`0x8C0DAD20` ever triggered a `direct` device entry across all 7 runs — and **2 of those 5 are game NULL-pointer dereference bugs**:

| Game function | Runs | Accesses | Device class | Verified cause & implication for native port |
| --- | ---: | ---: | --- | --- |
| `0x8C066D00` | 7 | 61,764 | `sq-control:61764` | **Debug/HUD text renderer**: sets `QACR0`/`QACR1` (`0xFF000038`/`0xFF00003C`) and executes `pref @r9` to copy 32-byte vertex blocks into **Kamui2's main-RAM vertex buffer** (`0x0CE00020`–`0x0CFA0FA0`, verified with `KR_LOG_SQ=1`, `untracked=0`) — **not** directly to TA FIFO (`0x10000000`). Keeps working automatically as long as `QACR0`/`QACR1` -> RAM store-queue writes remain supported and Kamui2's RAM vertex buffer is consumed by `kmRender`. |
| `0x8C09F8A0` (`TIMER_InitTmu1`) | 7 | 49 | `timer:49` | **Direct SH-4 TMU channel 1 setup** (7 writes/run): programs `TOCR` (`0xFFD80000`), `TSTR` (`0xFFD80004`), `TCOR1=0xFFFFFFFF` (`0xFFD80014`), `TCNT1=0xFFFFFFFF` (`0xFFD80018`), `TCR1=0` (`0xFFD8001C`), and starts bit 1 without calling Shinobi `syTmr`. |
| `0x8C09F920` (`TIMER_ReadTmu1`) | 7 | 2,267,589 | `timer:2267589` | **Direct SH-4 TMU channel 1 read**: reads `~TCNT1` (`0xFFD80018`) and writes the monotonic 32-bit tick count to `*r4`. **Lane E note**: override `0x8C09F8A0` and `0x8C09F920` natively alongside `syTmr*` when retiring the virtual TMU clock. |
| `0x8C0873E0` | 1 (`vs-2player`) | 8,735 | `other:8735` | **Game NULL-pointer bug (not hardware)**: in 2-player VS mode, reads a 32-bit word from `0x0000007C` (`pr=0x8C0874CE` / `0x8C083AB8`, i.e. `((struct*)NULL)->field_0x7C`), which falls in unmapped address space (`other`). |
| `0x8C0C7680` (`SCRIPT_Zippa`) | 1 (`timetrial-blizzard`) | 5 | `other:5` | **Game NULL-pointer bug (not hardware)**: reads a 16-bit halfword from `0x00000008` (`pr=0x8C0C776E`, i.e. `((struct*)NULL)->field_0x08`). |

---

## 6. Callbacks from libraries back into game code

The runtime profile observed **16** callback entries into `0x8C05C6A0`–`0x8C0DAD20`, and static analysis confirms **3** additional error/stream callbacks that did not trigger during clean runs.

### Permanent native callback surface (8 callbacks)

| Function | Name | Runs | Calls (IRQ) | Registered via / called from | Role |
| --- | --- | ---: | ---: | --- | --- |
| `0x8C05DA80` | `main` | 7 | 7 (0) | `syStart` (`0x8C05BE08`) | Program entry point |
| `0x8C0AFA00` | `CKamui_global_ctor` | 7 | 7 (0) | `__main` (`0x8C0E8304`) | GCC static C++ ctor for global `CKamui` singleton (`0x8C14B714`, RTTI `"6CKamui"`); stays recompiled with `__main` |
| `0x8C05D020` | `MAIN_VblankCallback` | 7 | 28,694 (28,694) | `syChainAddHandler(0x900, ...)` | Main 60 Hz VBLANK callback: increments frame counter `0x8C1238C0`, calls VMU LCD updater `0x8C0ADFE0` at 30 Hz |
| `0x8C05CD80` | `MOVIE_VblankCallback` | 7 | 4,693 (4,693) | `syChainAddHandler(0x900, ...)` during FMVs | Movie-only 60 Hz VBLANK callback: pumps `pdExecPeripheralServer`, `sdSysServer`, `gdFsGetDrvStat`, `gdFsExecServer` (retires or becomes a no-op with native movies) |
| `0x8C05EDC0` | `VMU_InitCompleteCallback` | 7 | 7 (0) | `buInit(..., 0x8C05EDC0)` | Fires when `buInit` completes; registers `VMU_CompleteCallback` & `VMU_ProgressCallback` |
| `0x8C05EE00` | `VMU_CompleteCallback` | 2 | 15 (15) | `buSetCompleteCallback` | Handles VMU completion ops (`MOUNT=1`, `PULLED_OUT=2`, `LOAD=11`, `SAVE=12`, `SIZE=18`) |
| `0x8C05EF80` | `VMU_ProgressCallback` | 2 | 186 (186) | `buSetProgressCallback` | Records async VMU progress (`step`/`steps`) in 96-byte slot table at `0x8C191D84` |
| `0x8C0D2560` | `SOUND_VoiceEndCallback` | 7 | 801 (404) | Audio64 `_amVoiceIssueOneShotUserCallback` | Voice end-of-play callback (`r4=voice_channel`); native `kr_voice.h` must invoke on one-shot completion |

### Statically registered callbacks (not triggered in clean runs: 3)

| Function | Name | Registered via | Role |
| --- | --- | --- | --- |
| `0x8C05CFE0` | `GDROM_ErrorCallback` | `gdFsEntryErrFuncAll` (`0x8C044D06`) | Disc read/tray-open error handler |
| `0x8C05CDE0` | `MOVIE_SofdecErrorCallback` | `mwPlyEntryErrFunc` (`0x8C0420E6`) | CRI Sofdec error handler |
| `0x8C0D4160` | `SOUND_StreamUserCallback` | `amStreamInstallUserCallback` (`0x8C0E0C1C`) | Audio64 stream completion/notification callback |

### Callbacks that disappear or are internal game code (8)

- **Internal game call (1)**: `0x8C0633E0` (172,078 calls, 0 IRQ) is called from `0x8C0103D4` inside Prolific's own SH-4 assembly 3D module (`0x8C010030`–`0x8C01061F`), **not** from any SDK library.
- **Audio64 platform hooks (7)** installed by `SOUND_InitAudio64` (`0x8C0D35C0`) — all seven vanish once Audio64 is replaced natively:
  - `0x8C0D3100` (`SOUND_AmFileIoCallback`, 340 calls)
  - `0x8C0D3200` (`SOUND_AmStreamIoCallback`, 10 calls)
  - `0x8C0D32A0` (`SOUND_AcIntAttachCallback`, 16 calls -> `syChainAddHandler`)
  - `0x8C0D32C0` (`SOUND_AcIntReleaseCallback`, 9 calls -> `syChainDeleteHandler`)
  - `0x8C0D34A0` (`SOUND_AcDmaTransferCallback`, 137,040 calls / 1,616 IRQ -> `syG2DmaSuspend`/`Resume`)
  - `0x8C0D3540` (`SOUND_AmMemAllocCallback`, 16 calls -> `syMalloc`)
  - `0x8C0D35A0` (`SOUND_AmMemFreeCallback`, 16 calls -> `syFree`)

---

## 7. Native replacement plan and order for Lane E

`katana-recomp`'s `origin/native` branch already ships reusable, clean-room native Dreamcast library modules under `runtime/lib/` (`kr_lib.h`, `kr_backup.h`, `kr_files.h`, `kr_maple.h`, `kr_voice.h`, `kr_film.h`, `kr_picture.h`, `kr_console.h`). Each family below can be built as a game-specific override CSV + thin C shim linking `runtime/lib/`, verified frame-for-frame and file-for-file against the baseline runs in [tools/profile_boundary.py](../tools/profile_boundary.py):

### Phase 1 — Saves / VMU Backup (`kr_backup.h`) — easiest quick win

- **Why first**: Smallest self-contained surface, zero graphics/audio coupling, exact byte-for-byte ground truth (`vmu-save` / `vmu-load` producing the 5-block `"WDWORLDQ_MRT"` `A1.bin` image), and eliminates 5.81M `buIsReady` busy-wait spins.
- **Katana native API**: `runtime/lib/kr_backup.h` (`kr_backup_init`, `kr_backup_mount`, `kr_backup_unmount`, `kr_backup_disk_info`, `kr_backup_stat`, `kr_backup_exists`, `kr_backup_file_size`, `kr_backup_load`, `kr_backup_save`, `kr_backup_is_ready`, `kr_backup_make_header`, `kr_backup_file_blocks`).
- **Override CSV targets (`native/backup-us-v1.001.csv`)**: `0x8C049990` (`buInit`), `0x8C049A72` (`buExit`), `0x8C049C02` (`buSetCompleteCallback`), `0x8C049C08` (`buSetProgressCallback`), `0x8C049C1A` (`buGetDiskInfo`), `0x8C049C9C` (`buGetFileSize`), `0x8C049CC4` (`buStat`), `0x8C049D84` (`buUnmount`), `0x8C049DB2` (`buGetFileInfo`), `0x8C04A1AC` (`buLoadFile`), `0x8C04A20C` (`buIsReady`), `0x8C04A29C` (`buIsExistFile`), `0x8C04A330` & `0x8C04A388` (`buSaveFile`), `0x8C04A584` (`buMount`), `0x8C04EC08` (`buMakeVmsHeader`), `0x8C04EE00` (`buCalcBackupFileSize`).
- **Callbacks to preserve**: `VMU_InitCompleteCallback` (`0x8C05EDC0`), `VMU_CompleteCallback` (`0x8C05EE00`), `VMU_ProgressCallback` (`0x8C05EF80`).

### Phase 2 — Files & CDDA (`kr_files.h`)

- **Why second**: Instant loading across all levels/textures/sound banks, eliminates 2.27M `gdFsGetDrvStat` BIOS calls, and feeds both Audio64 bank/stream loading and native movies.
- **Katana native API**: `runtime/lib/kr_files.h` (`kr_files_init`, `kr_files_finish`, `kr_files_chdir`, `kr_files_open`, `kr_files_close`, `kr_files_size`, `kr_files_seek`, `kr_files_read`) + `kr_disc_audio_*` for CDDA tracks 4–18 (`cdda_track_table` at `0x8C13CEA8`).
- **Override CSV targets (`native/files-us-v1.001.csv`)**: `0x8C04548E` (`gdFsInit`), `0x8C044BF2` (`gdFsFinish`), `0x8C044384` (`gdFsChangeDir`), `0x8C044C7E` (`gdFsOpen`), `0x8C04439C` (`gdFsClose`), `0x8C0443D4` (`gdFsGetFileSize`), `0x8C044422` (`gdFsSeek`), `0x8C0444C6` (`gdFsRead`), `0x8C044D06` (`gdFsEntryErrFuncAll`), `0x8C044D34` (`gdFsGetDrvStat`), `0x8C044D4C` (`gdFsExecServer`), `0x8C044D64` (`gdFsDaPlay`), `0x8C044D94` (`gdFsDaStop`), `0x8C044DAC` (`gdFsDaPause`), `0x8C044DCE` (`gdFsDaContinue`).

### Phase 3 — Controllers, Vibration & VMU LCD (`kr_maple.h`)

- **Why third**: Eliminates 2.27M `pdExecPeripheralServer` polls and 114,776 Maple DMA interrupts, cleanly enables 1–4 player native keyboard/gamepad input.
- **Katana native API**: `runtime/lib/kr_maple.h` (native `PDS_PERIPHERAL` / `PDS_PERIPHERALINFO` state directly from host input).
- **Override CSV targets (`native/maple-us-v1.001.csv`)**: `0x8C0467E0` (`pdInitPeripheral`), `0x8C046D30` (`pdExitPeripheral`), `0x8C046BD6` (`pdExecPeripheralServer`), `0x8C046D06` (`pdGetPeripheral`), `0x8C046D78` (`pdGetPeripheralInfo`), plus rumble/LCD stubs (`0x8C04614C`, `0x8C0461B2`, `0x8C0461FC`, `0x8C0462B0`, `0x8C046ED4`, `0x8C046F3E`, `0x8C046F6C`).

### Phase 4 — Gameplay Sound: Audio64 (`kr_voice.h`)

- **Why fourth**: Retires `AUDIO64.DRV`, AICA ARM stepping, G2 DMA suspension (`syG2DmaSuspend`/`Resume`), `acG2WaitForFifo`, and all 7 Audio64 glue callbacks in one stroke, moving all SFX (`.KAT` banks), Jiminy voice streams (`.STR`), and CDDA mixing directly onto `katana-recomp`'s native mixer.
- **Katana native API**: `runtime/lib/kr_voice.h` (`kr_voice_play`, `kr_voice_stop`, `kr_voice_volume`, `kr_voice_pan`, `kr_voice_rate`, `kr_voice_stream_*`, `kr_voice_cd_volume`, `kr_voice_cd_pan`).
- **Override CSV targets (`native/sound-us-v1.001.csv`)**: The 53 called `ac*`/`am*` functions in `0x8C0DAD20`–`0x8C0E27EC` (plus the 8 uncalled `ac*`/`am*` boundary entries as safe stubs/implementations), OR optionally intercept at the higher `SOUND_*` wrapper layer once `0x8C0D2000`–`0x8C0D7200` is fully decoded (overriding the 61 `ac*`/`am*` Audio64 entries directly matches OpenDemolition's clean library-boundary strategy and reuses `kr_voice.h` with zero game-logic duplication).
- **Callbacks to preserve**: `SOUND_VoiceEndCallback` (`0x8C0D2560`, passing voice channel in `r4`) and `SOUND_StreamUserCallback` (`0x8C0D4160`).

### Phase 5 — Movies & Manatee2 (`kr_film.h`)

- **Why fifth**: Replaces CRI Sofdec (`mwPly*`), eliminates the preemptive `syThrd` decoder thread, and **retires Sega `sd*` (`0x8C022400`–`0x8C026A3F`) and `MANATEE2.DRV` completely**.
- **Katana native API**: `runtime/lib/kr_film.h` (native `.SFD` MPEG-1 video + ADX audio playback directly to a texture / quad).
- **Override CSV targets (`native/movies-us-v1.001.csv`)**: CRI Sofdec entries `0x8C026A40` (`mwPlyInitSofdec`), `0x8C026BA8` (`mwPlyFinishSofdec`), `0x8C026C84` (`mwPlyPreInitSofdec`), `0x8C026CBE` (`mwPlySetDefVer`), `0x8C026FEC` (`mwPlyCreate`), `0x8C028354` (`mwPlyExecSvrHndl`), `0x8C0283B0` (`mwPlyExecDrawSvr`), `0x8C028A16` (`mwPlyCalcWorkCprmSfd`), `0x8C0420E0` (`mwPlyVsyncHndl`), `0x8C0420E6` (`mwPlyEntryErrFunc`) (with native handle vtable entries for `mwPlyDestroy`/`StartFname`/`Stop`/`GetStat`), plus no-op stubs for the 9 Sega `sd*` calls (`0x8C022400`–`0x8C022D4C`) — or override the game's single movie-runner wrapper `0x8C05C6C0`/`0x8C05C7E0` if desired, though overriding `mwPly*` + `sd*` stays strictly at the library boundary.

### Phase 6 — Graphics: Kamui2 (`kr_picture.h`)

- **Why sixth**: `katana-recomp`'s TA/PVR2 GPU play build already renders MRT's Kamui2 frames on the baseline; replacing Kamui2 natively eliminates VRAM/PVR register emulation, CH2 DMA, and `kmEndScene` spin-waits.
- **Katana native API**: `runtime/lib/kr_picture.h` (native texture store, scene/pass/render lifecycle, clip/border/cull/alpha state).
- **Important MRT-specific detail**: Because the HUD/debug text renderer (`0x8C066D00`) writes 32-byte vertex blocks directly via Store Queues (`QACR0`/`QACR1`) into Kamui2's RAM vertex buffer (`0x0CE00020`–`0x0CFA0FA0`), `kmBeginPass` / `kmEndPass` / `kmRender` must either continue exposing a guest-RAM vertex buffer pointer inside `KMVertexBuffDesc` (`0x8C14B970`) that `kmRender` drains, or also override `0x8C066D00` natively. Keeping `KMVertexBuffDesc`'s RAM vertex-buffer pointers live and feeding them to `kr_picture` at `kmRender` requires zero game-code edits and preserves byte-identical HUD rendering.
- **Override CSV targets (`native/graphics-us-v1.001.csv`)**: The 27 called Kamui2 entries (`0x8C010620`–`0x8C0165C0`) plus the 10 uncalled static Kamui2 entries.

### Phase 7 — System, Timers, RTC & FlashROM (`kr_console.h`)

- **Why last**: Once hardware drivers are native, the runtime owns the 60 Hz frame clock, interrupts, RTC, and FlashROM settings cleanly (prerequisite for deterministic save states and online play).
- **Katana native API**: `runtime/lib/kr_console.h` (frame pacing, VBLANK callback dispatch to `MAIN_VblankCallback` `0x8C05D020`, host wall-clock / deterministic RTC, FlashROM config).
- **Override CSV targets (`native/console-us-v1.001.csv`)**:
  - Shinobi `sy*`: `0x8C047454` (`syBtExit`), `0x8C047478` (`syCfgInit`), `0x8C04748A` (`syCfgExit`), `0x8C047494` (`syCfgSetSoundMode`), `0x8C0474CA` (`syCfgGetSoundMode`), `0x8C047548` (`syCfgGetLanguage`), `0x8C0475A6` (`syCfgGetBroadcast`), `0x8C0475D0` (`syCfgGetRegion`), `0x8C047DA0` (`syTmrGenStart`), `0x8C047DBA` (`syTmrGenSetInt`), `0x8C047EC4` (`syTmrGenGetCount`), `0x8C0489E8` (`syChainAddHandler`), `0x8C048CF0` (`syChainDeleteHandler`), `0x8C048E5C` (`syHwInit`), `0x8C048E86` (`syHwInit2`), `0x8C048E96` (`syHwFinish`), `0x8C0E32C0` (`syBtGetBootSystemID`), `0x8C0E32FA` (`syBtCheckBoot`), `0x8C0E3370` (`syRtcInit`), `0x8C0E339A` (`syRtcFinish`), `0x8C0E33D2` (`syRtcGetDate`), `0x8C0E34C8` (`syRtcDateToCount`), `0x8C0E3B1C` (`syG2DmaSuspend`), `0x8C0E3BCC` (`syG2DmaResume`).
  - **Game direct TMU1 helpers (required when retiring virtual TMU1)**: `0x8C09F8A0` (`TIMER_InitTmu1`) and `0x8C09F920` (`TIMER_ReadTmu1`).
  - **Keep recompiled**: `syMallocInit`/`syMalloc`/`syFree`/`syMallocFinish`/`syMallocStat` (`0x8C049540`–`0x8C0496A0`), the SH-4 asm 3D module (`0x8C010030`–`0x8C01061F`), `libc`/`libm` (`0x8C0E4528`–`0x8C0E829F`), and `crt`/`libgcc` (`0x8C0E82A0`–`0x8C0EFFFF`).
