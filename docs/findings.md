# Findings

From one disc of each version, read on 23 December 2026. Hashes are in [known-files.json](../data/known-files.json). The Windows disc is the **UK** release. The other two are the US releases.

## The art

Terrain and models were compared by reading every level file. Textures were paired through the terrain that uses them.

- **Character and prop models:** Windows and the Dreamcast's full-size levels have the same upgraded models. Polygons on PlayStation and on the other two: Bo Peep 139 and 311, the Queen on the tracks 150 and 407, `rbtdckf` on the winners' stage 273 and 1,303.
- **The Dreamcast also has PlayStation-size models**, in the folder `/SMALL/`. They are probably for three and four players on one screen.
- **Tracks** have the same number of polygons on Dreamcast and Windows, and the same or nearly the same on PlayStation.
- **Two objects are missing on Windows:** `box` (12 polygons) and `sphere` (224), which are on some Dreamcast tracks.
- **Track textures on Windows against PlayStation**, over nine tracks: of 835 textures 672 have the same size, 158 are larger and 5 are smaller. Most of the Windows ones have more than 16 colours.
- **Dreamcast against Windows:** the same textures, almost all at the same size. On the Dreamcast they are vector-quantised with mipmaps, and many are stretched to a square. On Windows they are plain 15-bit pictures. Twelve on `ROKNROL1` and two on `BLIZZ01` are larger on Windows.

## The code

| | PlayStation | Dreamcast | Windows |
| --- | --- | --- | --- |
| Program | `SLUS_011.06`, 471,040 bytes | `1ST_READ.BIN`, 2,510,340 bytes | `WDWRacing.exe`, 454,656 bytes |
| Functions found | 1,693 | 5,117, libraries included | Not scanned |
| Libraries | PSY-Q, at about `0x8006D0B0`–`0x8007A0E0` | Katana (Shinobi 1.43, Kamui2), CRI Sofdec and ADX, Audio64 | DirectDraw, DirectInput, DirectSound |
| Built with | PSY-Q | GCC | Visual C++ 6 |

- **It is Crystal Dynamics' Gex engine**, the one Soul Reaver uses too. The [Soul Reaver decompilation](https://github.com/FedericoMilesi/soul-re) may help to name PlayStation functions. Its licence has not been checked.
- **The Dreamcast program keeps the names of its source files** in debug messages: `Gameloop.c`, `Instance.c`, `Load3d.c`, `Signal.c`, `Spline.c`, `Fx.c`, `Backpack.c`, `Kart.c`, `Sound.c`, `racer\ai.c`, `racer\carcam.c`, `racer\racer.c`, `menu\menu.c`, `mcard\mcard.c`, `collide\col_inst.c`, `ascripts\zippa.c` and more. The text of its debug menus is there as well.
- **`DRACER.BIN`** on the Dreamcast disc (1,530,852 bytes) looks like an earlier build without the film library. Nothing was found that loads it.
- **Two sound drivers** take turns on the Dreamcast: `AUDIO64.DRV` 1.90b.1 for the game and `MANATEE2.DRV` (16 June 1999) for the films. What was measured is in the toolkit patch, in `docs/aica.md`.

## File formats

[mrt_formats.py](../tools/mrt_formats.py) reads all of these. It was run over every archive and level file of the three discs. All numbers are little-endian.

**`BIGFILE.DAT`** (PlayStation): a count, then 24 bytes for each entry: name hash, size, packed size (0 if stored), offset and two unknown words. Packing: a 16-bit control word, lowest bit first. A 0 is one literal byte. A 1 is two bytes that copy `(first & 15) + 1` bytes from `(first >> 4) * 256 + second` back.

**`*.PKR`** (Windows): `PKR2`, version, number of folders, number of files. A folder is a name of 32 bytes, an offset and a count. A file is a name of 32 bytes, a mark (`0xFFFFFFFE` for stored, else zlib), offset, size and packed size.

**Levels** (`.DRM`, `.DDC` and `.DFX` are the same): the number of pointers N, one more word, then the N places where they are. The data starts at `((N >> 9) + 1) * 0x800`.

| Where | What |
| --- | --- |
| data `+0x00` | terrain |
| data `+0x3C` | table of objects, which ends with a pointer to itself |
| terrain `+0x18`, `+0x20` | number of vertices and faces |
| terrain `+0x30`, `+0x38`, `+0x44` | vertices, faces and materials, 12 bytes each |
| face | three vertex numbers, attributes (2 bytes), normal, offset of the material (`0xFFFF` for none) |
| material | U and V, palette, U and V, texture, U and V, one unknown word. The texture is a video memory page on PlayStation and a number elsewhere. |
| object `+0x0C`, `+0x0E`, `+0x10` | number of models and animations, list of models |
| object `+0x24`, `+0x28` | script name and object name, 8 bytes each |
| model | number of vertices, segments and faces |

**`.VRM`** (PlayStation): 20 bytes, then 512 x 512 words, the right half of video memory. **`.VDC`** (Dreamcast): a count, then PowerVR textures, some with an `sPVR` tag and their unstretched size in front. **`.VD3`** (Windows): a count, then width, height (negative for mirrored), size in use, a name of 16 bytes and the texels.

Not looked at yet: `.KAT`, `.SNC`, sound on Windows and PlayStation, animations, splines and scripts.
