# File formats

All numeric fields are little-endian unless noted otherwise. Every reader in [mrt_formats.py](../tools/mrt_formats.py) is read-only, uses only the Python standard library, and has been verified across every matching file on all three discs (Dreamcast US, PlayStation US, and Windows UK).

---

## Archives

### PlayStation `BIGFILE.DAT`

Located at the disc root of SLUS-01106 (106 entries). Disassembled from `SLUS_011.06` at `PSX 0x8004B970` (`BIGFILE_HashFilename`), `PSX 0x8004B9D4` (`BIGFILE_FindEntry`), and `PSX 0x8004BA7C` (`BIGFILE_UnpackLZ`).

- **Header**: `u32 count` at `+0x00`, followed by `count` × 24-byte entries:
  - `+0x00` `u32 name_hash`
  - `+0x04` `u32 uncompressed_size`
  - `+0x08` `u32 packed_size` (`0` if stored uncompressed)
  - `+0x0C` `u32 offset` (byte offset from start of `BIGFILE.DAT`)
  - `+0x10`, `+0x14` `u32` (unused/padding)
- **Filename hash (`PSX 0x8004B970`)**: uppercase ASCII bytes `b[0..n-1]`:
  ```python
  hash = ((len(b) << 24) | (sum(b) << 12) | reduce(xor, (c * i for i, c in enumerate(b)), 0)) & 0xFFFFFFFF
  ```
  All **106 / 106** entries in `BIGFILE.DAT` resolve under the internal Crystal Dynamics prefix `\gk\` ("Gex Kart"):
  - 90 level files: `\gk\level\<dir>\<lvl>\<lvl>.{bin,drm,snd,smp,vrm}` across all 18 levels (`select1` and `select2` share `<dir> = select`).
  - 14 loading screens: `\gk\game\psx\loadscrn\loading{A..M,_}.tim` (16-bit TIM images, tag `0x10`, flags `2`).
  - 2 cinema overlay files: `\gk\game\psx\modules\cinema.{bin,rel}`.
- **Compression (`PSX 0x8004BA7C`)**: 16-bit LZSS control word, LSB first. Bit `0` emits 1 literal byte. Bit `1` reads two bytes `(first, second)` and copies `(first & 0xF) + 1` bytes from `((first >> 4) << 8) | second` bytes back (overlapping copies allowed).

### Windows `*.PKR` (`PKR2`)

Used by `WDWRacing.exe` for `LEVEL.PKR` (36 files: 18 `.DFX` + 18 `.VD3`), `AMBIENT.PKR` (5 WAV), `INVINCE.PKR` (1 WAV), `CD/WAV/BGMUSIC.PKR` (16 WAV), and `CD/WAV/VOICE.PKR` (27 WAV). Verified via `PKRRES_LoadResource` (`Win32 0x0041C4C0`) and statically linked zlib 1.1.3.

- **Header** (16 bytes): magic `b"PKR2"`, `u32 version`, `u32 num_dirs`, `u32 num_files`.
- **Directory table** (`+0x10`, 40 bytes each): `char name[32]`, `u32 file_table_offset`, `u32 file_count`.
- **File entries** (48 bytes each): `char name[32]`, `u32 compression` (`0xFFFFFFFE` = stored raw, otherwise zlib-deflated), `u32 offset`, `u32 uncompressed_size`, `u32 packed_size`.

---

## Level files (`.DRM`, `.DDC`, `.DFX`)

All three platforms share Crystal Dynamics' relocatable Gex-engine level format (`.DRM` on PlayStation, `.DDC` on Dreamcast full-size and `/SMALL/`, `.DFX` on Windows). Verified across all **72** level files (`18 × 4` sets).

### Relocation header

- `+0x00` `u32 reloc_count` (`N`)
- `+0x04` `u32` (zero/reserved)
- `+0x08` `u32 reloc_offsets[N]` — offsets inside the body that hold internal pointers (relative to body start `0` on disk, fixed up by `LOAD_LoadRelocBinary` at `0x8C08E8E0` / `PSX 0x80023DA0` / `Win32 0x0042D000`).
- **Body start**: `((N >> 9) + 1) * 0x800` (2048-byte sector aligned).

### Level header (offsets inside body)

| Offset | Type | Meaning |
| --- | --- | --- |
| `+0x00` | `Terrain *` | Level terrain geometry, materials, and polygon signals |
| `+0x3C` | `Object **` | Pointer table of `Object` structs; terminates with a pointer to the table itself |
| `+0x74` | `MultiSignal *` | `startSignal` run during `GAMELOOP_LevelLoadAndInit` (`0x8C082960`) |
| `+0x7C` | `u32` | `numIntros` |
| `+0x80` | `Intro *` | Array of `numIntros` × 48-byte (`0x30`) `Intro` placement structs |
| `+0x90` | `char *` | Level name string (8-byte underscore-padded, e.g. `"auto____"`) |
| `+0x94..+0x9C` | `char *` | Default player/object name strings (`"gexboy__"`, legacy Gex engine defaults) |

### Terrain, objects and models

- **Terrain**: `+0x18` `u32 numVertices`, `+0x20` `u32 numFaces`, `+0x28` `u32 numSignals`, `+0x30` `Vertex *` (8 bytes per vertex in the Dreamcast DDC and UK Windows DFX files, see [measurement](validation.md#terrain-layout)), `+0x38` `Face *` (12 B: 3 vertex indices, 2-byte attributes, normal, material offset or `0xFFFF`), `+0x3C` `MultiSignal **signalList`, `+0x44` `Material *` (12 B: UV + palette, UV + texture/page, UV + flags).
- **Object**: `+0x0C` `u16 numModels`, `+0x0E` `u16 numAnims`, `+0x10` `Model **modelList`, `+0x14` `G2AnimKeylist **animList`, `+0x20` `void *tune` (tagged script data), `+0x24` `char *scriptName` (8 B), `+0x28` `char *objectName` (8 B).
- **Model header** (`<4H` at `model + 0x00`): `+0x00` `numVertices`, `+0x02` `numNormals / flags`, `+0x04` `numFaces`, `+0x06` `numSegments`. (Note: `Model` in [mrt_formats.py](../tools/mrt_formats.py) preserves its original `<3H` fields for compatibility, while `read_level_animations` reads the true `numSegments` from `model + 0x06` as executed by `0x8C06E060`.)

### Animations (`G2AnimKeylist`)

Worked out directly from `G2Anim_InitKeylist` (`0x8C06E060`), `G2Anim_BitStreamInit` (`0x8C06E3A0`), `G2Anim_BitStreamRead3` (`0x8C06E3E0`), `G2Anim_ChanInitDispatch` (`0x8C06E820`), and the four codec handlers (`0x8C06E4E0`–`0x8C06E808`). Verified across all **6,660** animations (**144,798** decoded channels) in all 72 level files with zero errors.

- **`G2AnimKeylist` (16 bytes)**:
  - `+0x00` `u16 declaredChannels` (exporter channel count; may exceed active channels when trailing skeleton segments were pruned from `model[0]`)
  - `+0x02` `u16 keyCount`
  - `+0x04` `u8 *headerBits` (`p_hdr`)
  - `+0x08` `u16 *channelData` (`p_chan`)
  - `+0x0C` `char *name` (NUL-terminated ASCII)
- **Header bitstream (`p_hdr`)**:
  - Byte `0` is a 3-bit track presence mask: bit `0` = rotation (`rot`), bit `1` = scale (`scale`), bit `2` = translation (`trans`).
  - Each present track in mask order (`0`, `1`, `2`) occupies `((3 * numSegments + 7) & ~7) / 8` bytes, storing 3 active-axis bits (X, Y, Z, LSB-first) per segment (`numSegments = *(u16*)(model[0] + 6)`).
  - At runtime (`0x8C06E168`–`0x8C06E1E0`), channels are walked segment-by-segment (`0 .. numSegments - 1`), and within each segment in track order **rot (`0`), trans (`2`), scale (`1`)**, axes X, Y, Z.
- **Channel stream (`p_chan`)**: sequential variable-length 16-bit-aligned streams. For each active channel, the first 16-bit word `h` selects a codec via `code = (h >> 12) & 0xE` (mapping `0xE -> 0`) through `g2anim_chan_init_table` (`0x8C13CBD0`):
  - **Codec `0` (`raw`, `0x8C06E4E0`)**: `keyCount` signed 16-bit values (`2 * keyCount` bytes), starting at `h` itself (`-8192..+8191`).
  - **Codec `2` (`const`, `0x8C06E520`)**: 2 bytes; constant 13-bit signed value `((s16)(h << 3)) >> 3` (`-4096..+4095`) held across all `keyCount` frames.
  - **Codec `4` (`adpcm`, `0x8C06E540`)**: `4 + 2 * ((keyCount + 2) >> 2)` bytes. Word 0 low byte is initial step-table index (`0..63`); word 1 is initial `s16` sample (frame 0). Subsequent `keyCount - 1` frames are 4-bit nibbles packed 4 per `u16` (LSB-first) using the 16-byte index-delta table at `0x8C13CB40` and 64-entry step table at `0x8C13CB50`: `diff = (step >> 3) + (b2 ? step : 0) + (b1 ? step >> 1 : 0) + (b0 ? (step >> 2) + (step & 1) : 0)`, subtracted when bit 3 is set and added otherwise, wrapped to `s16`.
  - **Codec `6` (`linear`, `0x8C06E660`)**: `2 * (h & 0x0FFF)` bytes. Word 1 is initial `s16` sample (frame 0). Each subsequent word encodes `span = w & 31` frames and signed `delta = (s16)w >> 5`, linearly interpolating `start + trunc(delta * t / span)` for `t = 1..span`.

### Splines (`MultiSpline`, `Spline`, `RSpline`)

Worked out from `Spline.c` (`0x8C09CBE0`–`0x8C09F500`, notably `SPLINE_EvalCubicHermite` at `0x8C09CBE0`) and verified across all **1,299** `MultiSpline` instances in all 72 level files (325 each on DC, DC `/SMALL/`, and Windows; 324 on PlayStation).

- Each 48-byte (`0x30`) `Intro` in `data + 0x80` holds `Object *` at `+0x00`, `MultiSpline *` at `+0x24`, and `void *introData` at `+0x28`.
- **`MultiSpline` (52 bytes)**: `+0x00` `Spline *pos`, `+0x04` `RSpline *rot`, `+0x08` `Spline *scale`, `+0x0C` `Spline *color`, followed by runtime playback state.
- **`Spline` / `RSpline` header (8 bytes)**: `+0x00` `void *keys`, `+0x04` `u16 numKeys`, `+0x06` `u8 type` (`0` = pos, `1` = rot, `2` = scale, `3` = color), `+0x07` `u8 flags` (bit `0` = open, bit `2` = loop).
- **`SplineRotKey` (`type == 1`, 10 bytes)**: `<5h` `{ s16 count, s16 qx, s16 qy, s16 qz, s16 qw }` (Q12 unit quaternion).
- **`SplineKey` (`type != 1`, 40 bytes)**: `<4h6i2I` `{ s16 count, s16 x, y, z, s32 ddx, ddy, ddz, s32 dsx, dsy, dsz, u32 extra, u32 zero }`. Evaluated as cubic Hermite splines in Q15 fixed-point. On AI racing splines (`aimain__`, etc.), `extra` (`+0x20`) stores waypoint parameters in `10000..30000` (`0` on decorative splines); `+0x24` is `0` across all 4,214 Dreamcast keys.

### Signals (`MultiSignal`) and scripts

Worked out from `SIGNAL_HandleSignal` (`0x8C09C6A0` / `PSX 0x8001539C` / `Win32 0x004489B0`) and the 161-entry `signal_opcode_table` (`0x8C13D3B0` on Dreamcast with opcode names; `PSX 0x8007FD38` and `Win32 0x0046AB80` without names). Verified across all **2,016** `MultiSignal` streams (**25,535** instructions) in all 72 level files with zero errors.

- **`MultiSignal` layout**: begins with a 4-byte `s32 signalID`, followed by 32-bit-word instructions terminating at opcode `0x3C` (`end`).
- **Opcode dispatch**: `SIGNAL_HandleSignal` masks `op = raw_word & 0x7FFFFFFF` (bit 31 is a runtime/one-shot flag) and looks up `signal_opcode_table[op]`. Static stream word length comes from `defaultWords` (`entry + 8`) when the handler is NULL or `onlyPlayer` is skipped, or from the handler's return value (constants `1..6` words for 160 opcodes; variable `1 + word[3]` words for `0x7E` `cameraCommand`, which carries an 8-byte ASCII tag such as `"cinemati"` or `"intro___"` followed by a word count at `+0x0C`).
- **Locations**: `startSignal` at level `data + 0x74`, and `terrain + 0x28` (`numSignals`) / `terrain + 0x3C` (`MultiSignal **signalList`).
- **Object scripts**:
  - 8 core object scripts (`chunky__`, `generic_`, `magic___`, `powerup_`, `car_____`, `gate____`, `skew____`, `zippa___`) are compiled into all three main executables (`0x8C1910A0`, `PSX 0x8007C7A4`, `Win32 0x004611D8`) as 24-byte `{ char name[8], u32 0, void *fn, u32 0, u32 0 }` records.
  - 8 level-specific object scripts (`jiminyb_`, `flyover_`, `gengen__`, `firwrk__`, `fxgen___`, `winner__`, `night___`, `zrotate_`) are statically linked on Dreamcast (`0x8C1910A0`+) and Windows (`Win32 0x0046AA90`), but loaded as **relocatable MIPS R3000A overlays** (`<level>.bin`) on PlayStation.
  - **PlayStation `<level>.bin` script overlay**: same relocation header as levels (`u32 reloc_count`, body at `((N >> 9) + 1) * 0x800`), starting with 24-byte `{ char name[8], u32 0, u32 entry_offset, u32 0, u32 code_size }` entries terminated by an all-zero name sentinel whose `+0x14` is the end of the code block. Only `main01.bin` (3 scripts), `night01.bin` (2), `prace3.bin` (1), and `winner1.bin` (3) carry scripts; the other 14 levels have 2,076-byte empty stubs.
- **Tagged script data (`obj + 0x20` `tune` and `intro + 0x28` `introdata`)**: parsed by `SCRIPT_ParseTaggedData` (`0x8C0CA360`) using 31 8-byte ASCII tags at `0x8C11C7DC` (`end_____`, `numcoll_`, `val_scal`, `cmd_*`, `val_*`, `ptr_*`, `sigkeys_`, etc.).

---

## Textures (`.VRM`, `.VDC`, `.VD3`)

- **PlayStation `.VRM`**: 20-byte header followed by `512 × 512` 16-bit BGR555 words representing the right half of PlayStation VRAM (`x = 512..1023`, `y = 0..511`), indexed by 4-bit/8-bit/15-bit texture pages and CLUT coordinates from terrain/model materials.
- **Dreamcast `.VDC`**: `u32 count`, followed by `count` PowerVR `PVRT` chunks (optional 8-byte `sPVR` + original `u16 width, height` prefix before stretched textures). Supports pixel formats ARGB1555 (`0`), RGB565 (`1`), ARGB4444 (`2`) and layouts twiddled (`1`/`2`), VQ (`3`/`4`), rectangle (`9`), and small VQ (`16`/`17`), with or without mipmaps.
- **Windows `.VD3`**: `u32 count`, followed by `count` records: `s16 width`, `s16 height` (negative indicates mirroring), `s16 used_width`, `s16 used_height`, `char name[16]`, and `2 * |width| * |height|` BGR555 texels (all-zero texel = transparent).

---

## Sound and video formats

### Dreamcast `.KAT` (Audio64 sound bank)

Worked out from Audio64's `amBankFetch*` routines (`0x8C0DD6D0`–`0x8C0DDFE6`) and verified to exact EOF on all **25 / 25** `.KAT` files on the Dreamcast disc (448 total entries, including `AMDSP.KAT` and the 5 localized `MAIN01.KAT` banks).

- **Header**: `u32 count`, followed by `count` × 44-byte (`0x2C`) descriptors (`<11I`):
  - `+0x00` `u32 kind`: `1` = wave sample, `4` = DSP output mixer bank (`AMDSP.KAT`), `5` = DSP program bank (`AMDSP.KAT`)
  - `+0x04` `u32 offset` (byte offset from start of `.KAT`)
  - `+0x08` `u32 size` (byte length of asset payload)
  - `+0x0C` `u32 sample_rate` (Hz, e.g. `8246`–`22050`; `0` for DSP entries)
  - `+0x10` `u32 loop` (`0` = one-shot, `1` = looping)
  - `+0x14` `u32 bit_depth`: `4` = AICA Yamaha 4-bit ADPCM, `16` = 16-bit PCM, `0` = DSP
  - `+0x18..+0x28` `u32 params[5]` (loop points / Audio64 asset parameters)

### Dreamcast `.SNC` (sound cue table)

Worked out from `SOUND_LoadSNC` (`0x8C0D4F00`, reading 12 sectors), `0x8C0D283A` (`amSoundFetchSample`), and `SOUND_IsVoiceCue` (`0x8C0D5D00`). Verified on all **19 / 19** `.SNC` files (535 active cues; every `.SNC` cue's `kat_index` falls in `0 .. kat_count - 1` of its paired `.KAT` bank).

- Fixed file size **24,575 bytes** (up to 267 × 92-byte records + 11 zero bytes). Unused slots begin with `0x00`.
- **Record (92 bytes = `0x5C`)**:
  - `+0x00` `char name[15]` — cue name (NUL-terminated)
  - `+0x0F` `char source[13]` — original `.aif` filename (`USJMC*` cues are routed to the voice volume slider by `SOUND_IsVoiceCue`)
  - `+0x1C` `s32 kat_index` — asset index into the level's `.KAT` bank
  - `+0x20` `s32 volume` (`0..127`)
  - `+0x24` `s32 pan` (`64` = center)
  - `+0x28..+0x3C` `s32 params[6]` — cue flags, channel/group, attenuation, pitch/priority parameters
  - `+0x40..+0x5B` 28 zero bytes

### Dreamcast `.STR` (Audio64 stream) and `.PCM`

Worked out from `amStreamOpen` (`0x8C0E2478`) and verified across all **165 / 165** `.STR` files (exact EOF on every file) and **111** `.PCM` files across all five language folders.

- **`.STR` header (2048 bytes = `0x800`)**:
  - `+0x00` `u32 num_tracks` (`1` on all disc files)
  - `+0x04` `u32 sample_rate` (`22050` or `44100` Hz)
  - `+0x08` `u32 bit_depth` (`4` = AICA ADPCM)
  - `+0x0C` `u32 chunk_size` (`0x4000` = 16,384 bytes)
  - `+0x10` `u32 total_chunks`
  - `+0x14` `num_tracks` × 12-byte descriptors: `{ u32 byte_size, u32 channels (1 or 2), u32 chunks }`
  - Payload starts at `+0x800`; exact file size is `0x800 + sum(channels * chunks * chunk_size)`.
- **`.PCM`**: headerless raw 16-bit signed little-endian PCM clips (Jiminy Cricket commentary and short loops such as `SMALLLOOP.PCM`).
- **Music**: Red Book CD-DA audio tracks `4..18` on the GD-ROM, mapped by `cdda_track_table` (`0x8C13CEA8`).
- The seven Dreamcast `.SFD` files are `/VLOGO.SFD`, `/VCREDITS.SFD` and one `VINTRO.SFD` in each of the five language folders. They contain CRI Sofdec video at 320 × 240. There is also an eighth complete stream, `/ENGLISH/VINTRO.BAK` (2,884 pictures at 30 fps). The regular English intro has 2,919 pictures at 30000/1001 fps. [Movie Room](hd-packs.md#movie-room) plays each separately. The Windows UK edition uses `.RPL` files with a different layout.

### Windows `.SD3` and `*.PKR` WAVs

Worked out from `D3DSOUND_Load` (`Win32 0x004142C0`) and verified to exact EOF on all **18 / 18** `.SD3` files (1,972 slots) and all **49 / 49** WAVs inside `AMBIENT.PKR`, `INVINCE.PKR`, `BGMUSIC.PKR`, and `VOICE.PKR`.

- **`.SD3` (SFX banks under `AUDIO/*.SD3`)**: `u32 count`, followed by `count` sequential records:
  - 18-byte Win32 `WAVEFORMATEX` (`<HHIIHHH`: `format_tag`, `channels`, `sample_rate`, `avg_bytes_per_sec`, `block_align`, `bits_per_sample`, `cb_size`; all zeros for empty slots)
  - `u32 data_size`
  - `uint8 body[data_size]` (raw PCM matching the `WAVEFORMATEX`)
- **`*.PKR` WAVs**: standard RIFF `WAVE` files. Every single file across `AMBIENT.PKR` (5), `INVINCE.PKR` (1), `BGMUSIC.PKR` (16), and `VOICE.PKR` (27) is uncompressed PCM (`tag=1`), stereo, **37,800 Hz**, 16-bit — directly matching the PlayStation CD-ROM XA Level B sample rate.
- **Video**: 5 Escape/Eidos `.RPL` files (`CRYLOGO`, `DISLOGO`, `EIDOS`, `INTRO`, `CREDITS`) played via `SYSTEM/WINPLAY.DLL`.

### PlayStation `aSND` (`.snd`), `aSMP` (`.smp`), `.XA` and `.STR`

Worked out from `SLUS_011.06` at `PSX 0x80034C1C` (`aadLoadDynamicSoundBank_aSND`) and `PSX 0x80034D4C` (`aadLoadDynamicSfx_aSMP`) — Crystal Dynamics' `libaad` v1.07. Verified on all **18 / 18** `.snd` and **18 / 18** `.smp` files in `BIGFILE.DAT`.

- **`aSND` (`.snd`, magic `b"DNSa"` = `0x61534E44`)**:
  - `+0x00` `u32 magic`, `+0x04` `u32 header_size` (`0xB0`), `+0x08` `u32 version` (`0x107`), `+0x0C..+0x1F` `u32 num_programs, num_tones, num_waves, num_sequences, num_labels`.
  - Starting at `+header_size` (`+0xB0`):
    - `Program[num_programs]` (8 B: `u16 num_tones, u16 first_tone, u8 vol, u8 pan, u16 pad`)
    - `Tone[num_tones]` (16 B: `u8 prio, prog, vol, pan, center_note, fine_tune, min_note, max_note, mode, bend_max; u16 adsr1, adsr2, wave_index`)
    - `u32 wave_offsets[num_waves]` (SPU RAM offsets, base `+0x1010`), `u32 sequence_offsets[num_sequences]`, `u32 label_offsets[num_labels]`
    - Followed by embedded `aMSQ` (`b"QSMa"`) MIDI-like sequence chunks.
- **`aSMP` (`.smp`, magic `b"PMSa"` = `0x61534D50`)**: `u32 magic`, `u32 data_size`, followed by `data_size` bytes of raw PlayStation SPU 4-bit ADPCM (`8 + data_size == file_size` on all 18 files).
- **`.XA` (`VOICE00.XA`..`VOICE08.XA`)**: raw 2352-byte Mode 2 Form 2 CD-ROM XA sectors (`submode = 0x64` Real-Time Audio, `coding = 0x01` = 4-bit stereo 37,800 Hz XA ADPCM) holding streamed music, ambient tracks, and Jiminy Cricket voice lines.
- **`.STR` (`CRYLOGO`, `DISLOGO`, `EIDOS`, `INTRO`, `DWRCRED`, `DUMMY3`)**: raw 2352-byte Mode 2 PlayStation MDEC video + XA audio streams (`submode = 0x48`).
