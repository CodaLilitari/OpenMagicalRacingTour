# Findings

From one disc of each version, read on 23 December 2026. Hashes are in [known-files.json](../data/known-files.json). The Windows disc is the **UK** release. The other two are the US releases.

## The art

Terrain and models were compared by reading every level file. Textures were paired through the terrain that uses them.

- **Character and prop models:** Windows and the Dreamcast's full-size levels have the same upgraded models. Polygons on PlayStation and on the other two: Bo Peep 139 and 311, the Queen on the tracks 150 and 407, `rbtdckf` on the winners' stage 273 and 1,303.
- **The Dreamcast also has PlayStation-size models**, in the folder `/SMALL/`. They are probably for three and four players on one screen.
- **Tracks** have the same number of polygons on Dreamcast and Windows, and the same or nearly the same on PlayStation.
- **Two objects are missing on Windows:** `box` (12 polygons) and `sphere` (224), which are on some Dreamcast tracks.
- **Track textures on Windows against PlayStation**, over nine tracks: of 835 textures 672 have the same size, 158 are larger and 5 are smaller. Most of the Windows ones have more than 16 colours.
- **Dreamcast against Windows:** the same textures, almost all at the same size. On the Dreamcast they are vector-quantised with mipmaps, and many are stretched to a square. On Windows they are plain 15-bit pictures. The initial terrain sample found twelve larger Windows images on `ROKNROL1` and two on `BLIZZ01`. A later scan also considered objects, animation, duplicate uses and usable areas across 36 sets. The [Best detail profile](play.md#which-artwork-should-i-choose) accepts 334 larger matches. The full pack has 3,629 unique replacements, including 2,973 with the same used dimensions. This makes a selective artwork import worthwhile, even though switching the entire game to the PC edition would give up Dreamcast features.

The [independent PC lab](https://github.com/CodaLilitari/wdwracing-recomp) studies the Windows executable and the UK disc, including 18 level pairs, 18 sound banks and five 640 × 480 movies. Its translated routines run in a test host. The [player](play.md) keeps the Dreamcast version’s game code, audio and level data.

## The code

| | PlayStation | Dreamcast | Windows |
| --- | --- | --- | --- |
| Program | `SLUS_011.06`, 471,040 bytes | `1ST_READ.BIN`, 2,510,340 bytes | `WDWRacing.exe`, 454,656 bytes |
| Functions found | 1,693 | 5,117, libraries included (game code `0x8C05C6A0`–`0x8C0DAD1F`) | 1,421 (1,166 game/zlib `< Win32 0x0044F000`, 255 VC6 CRT) |
| Libraries | PSY-Q, at about `PSX 0x8006D0B0`–`0x8007A0E0` | Katana (Shinobi 1.43, Kamui2 `16,3,2,4`), CRI Sofdec/ADX, Audio64 `9.0.b.3` | DirectDraw, DirectInput, DirectSound, WinMM, `winplay.dll`, zlib 1.1.3 |
| Built with | PSY-Q | GCC (with C++ RTTI `CKamui`) | Visual C++ 6 (`2000-11-10`, Rich header builds 7291–9049) |

- **It is Crystal Dynamics' Gex engine**, the one Soul Reaver uses too. The [Soul Reaver decompilation](https://github.com/fmil95/soul-re) carries an **MIT License** (verified via GitHub API, `Copyright (c) 2024-2026 Federico Milesi & Stable Crimson`). All formats and symbols documented here were derived directly from the three discs and executables without copying external code.
- **Windows `WDWRacing.exe` scan** (PE32 i386, ImageBase `Win32 0x00400000`, entry `Win32 0x0044FBE7`, linker 6.0, `.text` `0x00401000`–`0x0045D24D`, `.rdata` `0x0045E000`, `.data` `0x00461000`, `.rsrc` `0x00490000`, 9 imported DLLs / 134 imports): retains **81** debug trace-log function names inside `GAMELOOP_LevelLoadAndInit` (`Win32 0x00420040`), `GAMELOOP_DisplayFrame` (`Win32 0x00420FC0`), `GAMELOOP_Process` (`Win32 0x004213F0`), and the `D3DSOUND_*`/`D3DINPUT_*`/`D3DTEX_*` layer. Cross-matching those call sequences plus the shared 161-entry `signal_opcode_table` (`0x8C13D3B0` / `PSX 0x8007FD38` / `Win32 0x0046AB80`) and 24-byte `object_script_table` yields 3-way symbol maps across all three releases — see [docs/symbols.md](symbols.md) and `symbols/`.
- **The Dreamcast program keeps the names of 23 source files** in assert strings (`Backpack.c`, `Fx.c`, `Gameloop.c`, `Instance.c`, `Kart.c`, `Load3d.c`, `Signal.c`, `Spline.c`, `racer\ai.c`, `racer\carcam.c`, `racer\racer.c`, `local\localstr.c`, `menu\menu.c`, `menu\menus.c`, `menu\menuutil.c`, `menu\memcard.c`, `mcard\mcard.c`, `mcard\mcpsx.c`, `mcard\mcgame.c`, `collide\col_inst.c`, `ascripts\Magic.c`, `ascripts\Powerup.c`, `Sound.c`) and full developer debug menus (`debug_menu_main` at `0x8C13BDB4`, `debug_menu_cheat2` at `0x8C13C834` with Level Select + Top Down View, `debug_menu_dc` at `0x8C13CA98` with screenshots/FPS/flex time, and `cheat_code_table` at `0x8C13C7D0`; the retail toggle stub at `0x8C06BCC0` is an empty `rts`).
- **`DRACER.BIN`** on the Dreamcast disc (1,530,852 bytes, **2,823** functions) is an earlier build lacking CRI Sofdec/ADX and the VMU memory-card UI (`menu\memcard.c`, `mcard\*`), while linking `syDds Ver 1.00`. Nothing in `1ST_READ.BIN` loads it.
- **Two sound drivers** take turns on the Dreamcast: `AUDIO64.DRV` 1.90b.1 for the game and `MANATEE2.DRV` (16 June 1999) for the films. What was measured is in the toolkit patch, in `docs/aica.md`.

## Disc and level inventory

All three discs carry the exact same **18 levels**: **13 playable race tracks** plus **5 non-race levels** (`MAIN01`, `SELECT1`, `SELECT2`, `WINNER1`, `NIGHT01` = Main Street USA Fireworks).

- **Dreamcast (431 disc files)**: 114 root files, 36 in `/SMALL/` (PlayStation-size `.DDC` + `.VDC` for 18 levels), and 5 localized folders (`ENGLISH/` 57 including stray `VINTRO.BAK`; `FRENCH/`, `GERMAN/`, `ITALIAN/`, `SPANISH/` 56 each: `VINTRO.SFD`, `MAIN01.KAT`, `JMC*.STR`, `JMC*.PCM`). CD-DA audio tracks `4..18` (`cdda_track_table` at `0x8C13CEA8`) match Windows `BGMUSIC.PKR` durations (minus 2.00 s pregap) 1-for-1: track 4 `auto01`, 5 `blizz01`, 6 `ctx1`, 7 `hauntm01`, 8 intro fanfare, 9 `jungle01`, 10 `mgmhw1`, 11 `roknrol1`, 12 `prace3`, 13 `splash01`, 14 `ttrack1`, 15 `thunder1`, 16 `typhoon1`, 17 `carib1`, 18 `main01`.
- **PlayStation (20 disc files)**: `SYSTEM.CNF`, `SLUS_011.06`, `BIGFILE.DAT`, 3 dummy files, 5 MDEC `.STR` movies, and 9 CD-ROM XA voice/music banks (`VOICE00.XA`–`VOICE08.XA`, 37.8 kHz stereo 4-bit XA ADPCM). All **106 / 106** `BIGFILE.DAT` entries resolve via `BIGFILE_HashFilename` (`PSX 0x8004B970`) under `\gk\`: 90 level files (`\gk\level\<dir>\<lvl>\<lvl>.{bin,drm,snd,smp,vrm}`), 14 loading screens (`loading{A..M,_}.tim`), and `cinema.{bin,rel}`.
- **Windows UK (179 disc files)**: `WDWRacing.exe`, 18 `AUDIO/*.SD3` banks, 5 `.RPL` Escape movies (`SYSTEM/WINPLAY.DLL`), and 5 `PKR2` archives (`LEVEL.PKR` 36, `AMBIENT.PKR` 5, `INVINCE.PKR` 1, `BGMUSIC.PKR` 16, `VOICE.PKR` 27 — all 49 WAVs are 37,800 Hz stereo 16-bit PCM).

## File formats

[mrt_formats.py](../tools/mrt_formats.py) reads all of these, and [docs/formats.md](formats.md) gives full byte-level layouts and executable provenance. Every reader was verified across all matching files on all three discs. All numbers are little-endian.

**`BIGFILE.DAT`** (PlayStation): a count, then 24 bytes per entry (`name_hash`, size, packed size, offset, two unused words), with 16-bit-flag LZSS compression and path hash `((len << 24) | (sum << 12) | xor(c * i))`.

**`*.PKR`** (Windows): `PKR2`, version, number of folders, number of files; 40-byte folder rows and 48-byte file rows (`0xFFFFFFFE` stored, else zlib).

**Levels** (`.DRM`, `.DDC`, `.DFX` — 72 files across DC, DC `/SMALL/`, Windows, PlayStation): relocation count `N`, `N` pointer offsets at `+8`, body at `((N >> 9) + 1) * 0x800`.

| Where | What |
| --- | --- |
| data `+0x00`, `+0x3C` | terrain pointer; self-terminated object pointer table |
| data `+0x74`, `+0x7C`, `+0x80` | `startSignal` (`MultiSignal *`), `numIntros`, 48-byte `Intro` array |
| terrain `+0x18`, `+0x20`, `+0x28` | number of vertices, faces, and polygon signals |
| terrain `+0x30`, `+0x38`, `+0x3C`, `+0x44` | [vertices (8 B in DDC and UK DFX)](validation.md#terrain-layout), faces (12 B), `MultiSignal **signalList`, materials (12 B) |
| object `+0x0C`, `+0x0E`, `+0x10`, `+0x14` | number of models and animations, `Model **`, `G2AnimKeylist **` |
| object `+0x20`, `+0x24`, `+0x28` | tagged script `tune` block, script name (8 B), object name (8 B) |
| model `+0x00..+0x07` | `<4H`: vertices, normals/flags, faces, `numSegments` (`+0x06`) |

- **Animations (`G2AnimKeylist`)**: 16-byte headers pointing to a 3-track bitfield (stride `(3 * numSegments + 7) & ~7` bits) and sequential channels with 4 codecs (`0` raw `s16`, `2` 13-bit signed constant, `4` 4-bit IMA-style ADPCM delta, `6` piecewise-linear). Verified across all **6,660** animations (**144,798** decoded channels).
- **Splines (`MultiSpline`)**: `Intro + 0x24` -> `pos`/`rot`/`scale`/`color` tracks (`SplineKey` 40 B Q15 cubic Hermite; `SplineRotKey` 10 B Q12 quaternion). Verified across **1,299** `MultiSpline` instances.
- **Signals (`MultiSignal`) and scripts**: 4-byte `signalID` followed by 32-bit-word instructions from the 161-opcode table terminating at `0x3C` (`end`). Verified across all **2,016** `MultiSignal` streams (**25,535** ops). Eight core object scripts live in all three executables; the 8 level-specific scripts are statically linked on DC/Windows and stored in 4 relocatable MIPS `.bin` overlays (`main01`, `night01`, `prace3`, `winner1`) on PlayStation.
- **Textures**: **`.VRM`** (PlayStation, 20 B + 512×512 BGR555 VRAM half), **`.VDC`** (Dreamcast, `sPVR`/`PVRT` PowerVR textures), **`.VD3`** (Windows, count + signed dimensions + 16 B name + BGR555 texels).
- **Sound**: Dreamcast **`.KAT`** (25/25 Audio64 44-byte asset tables), **`.SNC`** (19/19 fixed 92-byte cue tables), **`.STR`** (165/165 2048-byte-header AICA ADPCM streams) and raw **`.PCM`**; Windows **`.SD3`** (18/18 `WAVEFORMATEX` + PCM banks) and 37.8 kHz `*.PKR` WAVs; PlayStation **`aSND` (`.snd`)** + **`aSMP` (`.smp`)** (18/18 `libaad` v1.07 banks) and **`.XA`** streams.
