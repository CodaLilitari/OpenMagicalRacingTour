# Sound

## Native gameplay sound, 26 December 2026

The movie driver shut down while the alternate DMA handler still pointed at its old registration. The second install at roughly 5.88 seconds returned zero. The native shutdown routine in [mrt_sound.c](../native/mrt_sound.c) now clears that registration. The next installation succeeds, and the gameplay driver starts mixing again.

In the same 50-second `response_accel` run, the old mixer was silent from second six onwards. After the fix, each channel had more than 130,000 of 132,300 samples with an absolute magnitude of at least 64 in the final three seconds. The native checks now examine the end of the mix. They cannot establish how it sounds over speakers, or agreement with a Dreamcast. See [validation](validation.md).

## Playback queue

The gameplay mixer and the output device are separate. In the first-place Adventure replay, the meter found activity in both channels for every one-second interval from the intro through the winning save, excluding three silent seconds at startup. Identical activity counts came from the independent headless run. A paced Windows trial can still run out of queued sound because the device consumes samples while the game loads a scene. In the lower-overhead CHD trial the queue restarted ten times, all outside the timed race. Two trials with the extracted tracks needed one restart during the race and zero across the repeat. See [the timing table](validation.md#paced-windows-playback) for the settings and controls.

## Earlier baseline

Lane B was checked on 24 December 2026 with patches `0001` through `0003`. Those checks recorded zero unhandled sound driver requests across boot, FMVs, menus and racing. The following request and waveform analysis describes that earlier baseline.

*Walt Disney World Quest: Magical Racing Tour* (US V1.001, `T36804N`) switches between two ARM sound drivers on the Dreamcast:

- **`MANATEE2.DRV` (1999.06.16)** (36,160 bytes = 32-byte `SDRV` header + 36,128-byte ARM binary, SHA-256 `11c89eaa…8de06`) for CRI Sofdec movie audio (`/VLOGO.SFD`, `/ENGLISH/VINTRO.SFD`, `/VCREDITS.SFD`).
- **`AUDIO64.DRV` v1.90b.1** (20,824 bytes, SHA-256 `af8f9044…a413`) for CD-DA music, menu/UI effects, kart engines, character voices, and Audio64 `.KAT` sound banks.

## Sound Driver Requests Modelled in Patch `0003`

In the initial baseline (`0001`), six requests sent by the game were logged as unhandled (`AUDIO64` `0x98`, `0x9A`, `0x9B`; `MANATEE2` `0x80`, `0x81`, `0x85`). Clean-room ARM disassembly of both drivers (from the US disc) established what each does; [`patches/katana-recomp/0003-AICA-relative-pitch-DSP-banks-and-Manatee-2-system-r.patch`](../patches/katana-recomp/0003-AICA-relative-pitch-DSP-banks-and-Manatee-2-system-r.patch) models all of them cleanly and adds synthetic unit tests in `tests/test_aica.c` and `tests/test_mixer.c` (zero game files).

### `AUDIO64.DRV` v1.90b.1

| Request | Driver PC | Measured behaviour | Modelling in `kr_aica.c` / `kr_mixer.c` |
| --- | --- | --- | --- |
| `0x98` | `0x4814`–`0x48B0` | **Relative pitch offset** (shares core routine with `0xAC` at `0x4824`). Adds `word1 & 0x3FF` (FNS) and `word2` (octave offset, with carry when `FNS >= 0x400`) to the channel's stored base pitch from `0x90`/`0xAC`, writing only to the live hardware register `[hw+0x18]` so the base pitch stays intact across later `0x98` requests and re-triggers (`0x93`/`0xAD`/`0x9C`). Used **~1,900–2,400× per minute** during racing for kart engine revving (`word2 = 0` and `0xFFFFFFFF` = −1). | Full cursor + mixer pitch modelling via stored `base_pitch`; `0xAC` updates `base_pitch`, `0x98` preserves it, and key-on (`0x93`/`0xAD`/`0x9C`) restores `base_pitch`. |
| `0x9A` | `0x499C`–`0x49E0` | **Load DSP program bank (`"SFPB"`)** (`acDspLoadPrograms`, from `/AMDSP.KAT` at `0x001F3398`, `0x0C60` bytes). Stores `{addr, len}` at `0xC200`, clears DSP sends/microprogram/coefficients/temp, and loads program 0. Does not touch PCM voices or CD-DA (`0x802040`). | Accepted cleanly as no-op (AICA DSP is unmodelled). |
| `0x9B` | `0x49E4`–`0x4A1C` | **Load DSP output mix bank (`"SFOB"`)** (`acDspLoadOutputMixer`, at `0x001F3358`, `0x0040` bytes). Stores `{addr, len}` at `0xC280` and programs the 16 DSP effect-return slots `0x802000`–`0x80203C` (stopping before CD-DA `0x802040`). | Accepted cleanly as no-op (AICA DSP is unmodelled). |
| `0x81` | `0x3DD0`–`0x3DE8` | **Master volume (`MVOL`)**. Writes `(byte2 >> 4) & 0xF` to AICA `0x802800`. Driver startup (`0x120`–`0x128`) initializes `MVOL = 15` (0 dB). | Handled via `kr_mixer_master_volume` (3 dB/step, reset to 15 on ARM reset). |

Other observed `AUDIO64` commands (`0x35`, `0x36`, `0x3E`, `0x90`, `0x91`, `0x92`, `0x94`, `0x96`, `0x97`, `0x9C`, `0x9D`, `0xAD`) were re-checked against `AUDIO64.DRV` v1.90b.1 disassembly and confirmed to match `kr_aica.c`'s 1.80c.2 path (`0x96` writes 4-bit `DISDL` at `0x476C`; `0x3E` sets CD-DA send 15/15 and pans `0x0F`/`0x1F` at `0x3D40`).

### `MANATEE2.DRV` (1999.06.16)

| Request | Driver PC | Measured behaviour | Modelling in `kr_aica.c` / `kr_mixer.c` |
| --- | --- | --- | --- |
| `0x81` | `0x7BAC`–`0x7BCC` | **Master volume (`MVOL`)**. Extracts `(byte2 >> 4) & 0xF`, stores it to `ram[0x12424]`, and writes AICA `MVOL` (`0x802800`). Both `/VLOGO.SFD` and `/ENGLISH/VINTRO.SFD` send `0xC0` → **`MVOL = 12` (−9 dB)**, matching gameplay headroom and eliminating the 240 clipped samples observed on `/VLOGO.SFD` before `0x81` was modelled. | Updates `ram[0x12424]` and calls `kr_mixer_master_volume(mvol)`; ARM reset restores `MVOL = 15`. |
| `0x80` | `0x7AA8`–`0x7BA8` | **Stop / reset subsystems** flagged by bytes `2..7` (sequence, SFX, PCM streams via `0x2F`, CD-DA reset `0x1F0F`/`0x1F1F`, DSP clear via `0x85`, DSP mix clear). Game sends `01 01 01 01 00 00` when closing a movie. | Byte 4 calls `stop_all_stream2` (`0x2F` at `0x6864`); byte 5 resets CD-DA sends/pans; byte 6 clears DSP flags (`0x85`). |
| `0x85` | `0x7ED0`–`0x7EEC` | **Clear / reset DSP** (`0x8678`, `0x7EF4`, `0x8784`, `0x86D8`): fades/restores DSP mix slots, clears DSP RAM, sets `ram[0x12474] = 0xFF` and `ram[0x12476] = 0`. | Updates `ram[0x12474] = 0xFF` and `ram[0x12476] = 0`. |
| `0x2F` | `0x6864`–`0x68B4` | **Stop all 8 PCM stream ports** (also invoked by `0x80` byte 4). | Stops all 8 stream blocks (`block[0] = 0`) and keys off mixer voices. |

With `0001`–`0003` applied and `kr_headless` / `kr_play` rebuilt, **zero unhandled sound driver warnings** occur across boot, `/VLOGO.SFD`, Main Street flythrough, Title/Menus, `/ENGLISH/VINTRO.SFD`, Big Thunder Mountain, and Blizzard Beach.

## WAV Capture Verification (FMV + Menus + In-Race)

All captures below were rendered with our patched `kr_headless` (GCC, Linux, 44.1 kHz 16-bit stereo WAV via `KR_AUDIO`, kept strictly outside git) with zero unhandled warnings and zero clipping:

| Capture | Length | Peak (L, R) | RMS (L, R) | DC (L, R) | Clipped | Max 1-sample step | Active (>10 RMS) | FNV-64 (`KR_AUDIO`) |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | --- |
| `fmv_vlogo` (`/VLOGO.SFD`, unskipped) | 35.00 s | 11,627 / 11,627 | 2,120.5 / 2,094.4 | +24.5 / +24.2 | 0 | 2,517 @ 18.35 s | 86.0% | `9458cc16b2712faa` |
| `fmv_vintro` (`/ENGLISH/VINTRO.SFD`) | 37.50 s | 11,923 / 11,971 | 1,133.4 / 1,146.5 | +13.9 / +13.9 | 0 | 3,744 @ 34.29 s | 88.5% | `d1a18bea8adc12e9` |
| `menu_cdda` (Title + Main Menu + CDDA 18) | 26.67 s | 8,416 / 7,839 | 1,011.4 / 1,035.4 | −7.9 / −7.8 | 0 | 3,275 @ 15.26 s | 83.8% | `ebfc67fcb95aa20f` |
| `menu_nocdda` (same run, SFX only) | 26.67 s | 4,125 / 4,125 | 642.2 / 642.0 | −7.3 / −7.3 | 0 | — | — | `6caeca140552ca1b` |
| `race_blizz_cdda` (Blizzard Beach + CDDA 5) | 70.00 s | 19,977 / 20,225 | 3,421.5 / 3,592.1 | +631.4 / +756.0 | 0 | 7,038 @ 69.37 s | 93.8% | `1f84a1e1ad81635b` |
| `race_blizz_nocdda` (same run, SFX only) | 70.00 s | 17,245 / 18,587 | 3,192.1 / 3,348.5 | +632.3 / +756.7 | 0 | — | — | `04bb428b3076162e` |
| `race_btm_cdda` (Big Thunder + CDDA 15) | 75.00 s | 23,886 / 24,236 | 3,491.4 / 3,361.3 | +1,180.0 / +1,143.6 | 0 | 9,151 @ 21.90 s | 94.2% | `e9a988079ed2c123` |
| `race_btm_nocdda` (same run, SFX only) | 75.00 s | 23,331 / 25,416 | 3,300.8 / 3,162.8 | +1,180.7 / +1,143.9 | 0 | — | — | `e41546097839cc87` |

*(Note: Before `0003` modelled `MANATEE2` `0x81` `MVOL=12`, the first 10 s of `/VLOGO.SFD` hit peak `32,767` with **240 clipped samples**; with `0003` it peaks cleanly at `11,626` with **0 clipped samples**.)*

### Effect of `AUDIO64` `0x98` Relative Pitch Offset (Blizzard Beach SFX)

Comparing the exact same Blizzard Beach Time Trial run (without CDDA) on the pre-patch runner (ignoring `0x98`) vs. the patched runner (modelling `0x98`), the spectral centroid moves clearly with throttle and braking (`diff_rms` ~2,340–3,135 across the whole drive):

- Starting grid / idle (`t = 30..32 s`): `2,490.3 Hz → 2,349.4 Hz` (**−140.9 Hz**, `word2 = -1` idle pitch)
- Full-throttle acceleration (`t = 50..60 s`): up by **+110 to +193.5 Hz** (`2,390.0 Hz → 2,583.5 Hz`)
- Braking (`t = 62..64 s`): drops by **−227.7 Hz** (`2,717.9 Hz → 2,490.2 Hz`)

## CD-DA Music Verification & Track Map

Subtracting each `*_nocdda.wav` capture from its paired `*_cdda.wav` capture isolates the disc audio contribution and matches the raw extracted disc tracks **sample for sample**:

| Scene | Disc track | `0x35` CD send (gain) | Measured 1-second steady slice | Exact sample match |
| --- | ---: | --- | --- | --- |
| Title & Main Menu | Track 18 (`main`) | `10` (`5,827 / 32,768`) | `t = 12.340..13.340 s` (track `6.000 s`) | **44,100 / 44,100 (100.000%)** |
| Blizzard Beach | Track 5 (`blizz`) | `12` (`11,627 / 32,768`) | `t = 38.201..39.201 s` (track `6.000 s`) | **44,100 / 44,100 (100.000%)** |
| Big Thunder Mountain | Track 15 (`thunder`) | `11` (`8,231 / 32,768`) | `t = 50.914..51.914 s` (track `10.000 s`) | **44,100 / 44,100 (100.000%)** |

### Two Honest Hardware/Driver Observations Caught During Verification

1. **CD-DA stereo L/R swap after `/VLOGO.SFD` (`AUDIO64.DRV` `0x3E`)**: At initial boot the game sends `0x36` (`7f00ff36`), setting CD Left → Left (`0x1F`) and CD Right → Right (`0x0F`). After `/VLOGO.SFD` finishes and `AUDIO64.DRV` is reloaded, the game sends `0x3E` (`0000ff3e`) without resending `0x36`. Disassembly of `AUDIO64.DRV` `0x3D40` confirms the driver itself writes `0x1F0F` to `0x802040` (CD-L → hard Right) and `0x1F1F` to `0x802044` (CD-R → hard Left), so the subtraction check matches 100.000% with L and R swapped — faithful to the retail driver binary.
2. **Looped 4-bit ADPCM `.KAT` DC bias / buzz (`format = 3`)**: During Big Thunder Mountain and Blizzard Beach racing, the SFX-only mix develops a positive DC offset (peaking at `+5,737` at `t = 35..40 s` on Big Thunder Mountain when six kart engines idle together) and an audible buzz on the looped engine sample. Tracing `1ST_READ.BIN` (`amSoundFetchSample`, `0x8C0DFE82`–`0x8C0DFED4`) shows Sega's Audio64 library deliberately opens looped 4-bit ADPCM `.KAT` samples with `audioType = 3` (`PCMS = 3`, `KR_MIXER_ADPCM_STREAM`) and one-shot samples with `audioType = 2`. Standalone decoding of `GENERAL.KAT #2` (`0x12A8` bytes, 8,000 Hz engine loop) confirms loop 0 decodes cleanly (`dc = −140.5`, range `−14,271..+14,703`, 0 clips), whereas continuing without resetting `(x, delta)` at loop wrap carries `end_delta = 3,065` into sample 0 and shifts loop 1+ to `dc = +10,024.7` hitting the 16-bit rails (the same occurs on `THUNDER1.KAT #16`: 0 clips with reset vs. 14,950 clips without). Because `tests/test_mixer.c` and streaming ring buffers require `KR_MIXER_ADPCM_STREAM` (`format 3`) not to reset at wrap, we leave `kr_mixer.c`'s format-3 decoder untouched until a real Dreamcast console recording confirms whether real AICA silicon behaves the same (masked by the console's AC-coupled analog output) or differs between `PCMS = 2` and `PCMS = 3` on static loops.

### Complete Disc CD-DA Track Table (US V1.001)

Mapped directly from the 14-entry table at `0x8C13CEA8` in `1ST_READ.BIN` plus the 16 extracted `trackNN.raw` files (`tools/build_dc.py --play`):

| Track | Level key (`0x8C13CEA8`) | Length | Peak | RMS | SHA-256 of `trackNN.raw` |
| ---: | --- | ---: | ---: | ---: | --- |
| 2 | *(Session 1 audio warning)* | 1:19.33 | 32,766 | 8,277.4 | `af64e6603bd041fd2d2cccfdd875e1aea63411918806ab38640b3a748587473f` |
| 4 | `auto` (Tomorrowland Speedway) | 2:46.72 | 28,776 | 9,066.4 | `2642302ec09183b2719d87e7b0050fb7cf972147f8df60fcf3c2d6b6fa773880` |
| 5 | `blizz` (Blizzard Beach) — *verified* | 4:10.43 | 29,238 | 5,224.4 | `0c0c98371fa17739e904afb823aac50117e147b290f7ab4332702509690c4a0b` |
| 6 | `ctx` (Dinosaur / CTX) | 3:19.20 | 25,357 | 8,840.1 | `9b5d9de237c982acf0da347e2a84e268f6bea82bf1c0e0b60bdb54ac205df911` |
| 7 | `hauntm` (Haunted Mansion) | 3:01.44 | 19,997 | 6,738.2 | `485b4e25eaa0d324adf42765ec94bb41ebab43879a00496f7d2a048531c8cf01` |
| 8 | *(5.13 s fanfare / sting)* | 0:05.13 | 26,680 | 9,152.3 | `235a5150526281134f7c11451ca6fef73c68357edb174102b10ace6633626567` |
| 9 | `jungle` (Jungle Cruise) | 1:47.09 | 23,847 | 8,297.5 | `7c62e8d516fd90464ca9ee102a0d6e9cfa1b806e475676ee8ef99e959154b4f3` |
| 10 | `mgmhw` (Fireworks Factory / MGM) | 1:47.44 | 29,592 | 4,634.5 | `2baea207656f888c4d28f97dd5afd3f5af2a40d6c44d0f24acd7e782f37398ae` |
| 11 | `roknrol` (Rock 'n' Roller Coaster) | 2:37.95 | 32,753 | 9,895.3 | `2b5b33738587ea36f0d86eafa145889492e34963ababfa78cb846d6f0ad516a2` |
| 12 | `prace` (Space Mountain) | 2:40.39 | 21,647 | 7,110.3 | `cc0a2bb1fea8ef981db1e96100156e08321718124326929a66b616d4aa58e0fd` |
| 13 | `splash` (Splash Mountain) | 1:59.51 | 21,447 | 6,559.5 | `6a7a56f0bb373805cd3127f20db03e2c2f75067ce0ec0346dc4cd2ba10df4051` |
| 14 | `ttrack` (Test Track) | 1:29.64 | 22,541 | 5,053.2 | `ddf084d5293a9d3859355dd30f44ad4a20c0513e0ca1df5d6c0eae6e80e81515` |
| 15 | `thunder` (Big Thunder Mountain) — *verified* | 2:44.93 | 25,811 | 5,375.1 | `25db2b4893faa4437a1dcbe6a029c86895d19c716576fe0fb7b28ecc2252b1b0` |
| 16 | `typhoon` (Typhoon Lagoon) | 2:30.39 | 24,846 | 7,631.6 | `4bbf89be5a9e7834e2d4e25583caeb58a472428306fd72e2d5a11747d3c4ee8d` |
| 17 | `carib` (Pirates of the Caribbean) | 1:58.92 | 21,770 | 8,128.4 | `8201cbdd5ee3f8afe0c5fc8933f7669ccec2ad983cb13755154f6d449953ca5c` |
| 18 | `main` (Main Street / Menus) — *verified* | 1:39.13 | 32,579 | 5,359.9 | `307506597484a36a1bfe340ce0967b2a764170430e262f0dc6f59a72defda8b0` |

## How It Was Heard & What Remains

- **What Vespera checked directly (AI audio inspection via `read_file` + waveform/FFT analysis)**:
  - **`fmv_vlogo.wav` (3–35 s)**: Deep cinematic swooshes, low rumbling bass, metallic chimes, and logo stings play cleanly in stereo with zero clipping or stutter.
  - **`fmv_vintro.wav` (17–37 s)**: Harp glissando, orchestral score, and Jiminy Cricket's opening narration (*"Well, hello there! Cricket's the name, Jiminy Cricket..."*) are completely intelligible, balanced, and artifact-free.
  - **`menu_cdda.wav` (8–26.5 s)**: Bright Main Street theme (Track 18), Jiminy Cricket's *"Welcome to Walt Disney World!"*, and sparkling Disney wand cursor/confirm chimes sound crisp and well balanced.
  - **`race_blizz_cdda.wav` (30–70 s)**: Upbeat surf-rock music (Track 5) mixed cleanly with dynamically pitch-shifting kart engine revving (`0x98`), tire skids, splashes, and pickups.
  - **`race_btm_cdda.wav` (36–75 s) & `race_btm_nocdda.wav` (30–55 s)**: Frontierland ragtime/brass music (Track 15), countdown beeps, Chip's vocal cries, bumps, coins, and revving kart engines — plus audible buzzing on the looped `format=3` idle engine voice traced above.
- **What remains for Andrei (not yet done)**:
  - **Human listening on real speakers / headphones** in a live `kr_play` session (judging overall music-to-SFX balance, perceived engine buzz on `format=3` loops, and whether `--ramp` is needed for any abrupt pan/volume transitions).
  - **Comparison against a real Dreamcast console** (specifically checking `PCMS = 3` static-loop ADPCM behavior and `0x3E` CD-DA L/R orientation on hardware, plus DSP reverb from `/AMDSP.KAT` which remains unmodelled).
