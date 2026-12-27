# Scripted Reference Cases (Dreamcast US V1.001)

This document defines the deterministic regression suite for the recompiled Dreamcast baseline (`1ST_READ.BIN`, USA V1.001 `T36804N`, SHA-256 `ed5bc9d0…e6db`). One command repeats all 13 scripted cases, verifies behavioral invariants, checks pinned summaries, audio digests, CPU preview frames, multi-frame control response, save-state round-trip determinism, and (when `--play` is supplied) GPU vs CPU renderer parity.

## Pinned Baseline Provenance

- **Game executable & disc:** Dreamcast USA V1.001 (`T36804N`), verified against [data/known-files.json](../data/known-files.json) and the 19-track US `disc.toc` layout (`track01.iso`, `track03.iso`, `track19.iso` SHA-256 checked before any run).
- The historical JSON references record `katana-recomp` commit `ded8f8b9b6e783b43e2337fc9ee16ad482dafffe` with patches `0001` through `0003`. The current submodule is `32898f6` with eleven carried patches. A native run checks behavior against the criteria below and leaves these historical references intact.
- **Host & compiler used for pinning:** Linux x86-64, GCC 15.2.0 (`kr_headless` trace build + `kr_play` SDL3/OpenGL build under Xvfb/Mesa llvmpipe).
- **Pinned reference files:**
  - [data/summary-sha256-us-v1.001.json](../data/summary-sha256-us-v1.001.json) — cycle/frame/render/polygon/audio FNV-64 counters and full canonical summary SHA-256 per case
  - [data/preview-us-v1.001.json](../data/preview-us-v1.001.json) — 20 pinned 640 × 480 CPU preview frames (`rgb_sha256`, `rgb_fnv64`, `metadata_sha256`) across all 13 cases
  - [data/script-waits-us-v1.001.json](../data/script-waits-us-v1.001.json) — `@<addr>` function-wait anchor table and startup PRNG seed (`0x8C084F80` = `00000000`) for timing-independent `--follow` replay
  - [data/response-us-v1.001.json](../data/response-us-v1.001.json) — 12-request neutral / accelerate / steer control-response pixel and physics divergence table

## How to Run

Use [tools/build_dc.py](../tools/build_dc.py) with your own disc and a new work directory outside Git. The default build enables the native libraries and translated game routines. Add `--play` for the window player. Pass `--native --follow` to the checker for this build. For historical fixed-frame comparisons, build separately with `--baseline` and omit those two checker flags. Exact pins also depend on the toolkit revision and patches recorded above.

```sh
# Full native run, including controls, state round-trip and GPU comparisons
python3 tools/check_cases.py \
    --runner /path/to/work/builds/kr-headless-*/kr_headless \
    --boot   /path/to/work/boot/1ST_READ.BIN \
    --disc   /path/to/work/tracks \
    --play   /path/to/work/builds/kr-headless-*/kr_play --native --follow
```

Useful variants:

```sh
# Headless only, historical baseline runner
python3 tools/check_cases.py --runner PATH/kr_headless --boot PATH/1ST_READ.BIN --disc PATH/tracks

# Native build using function waits and behavioral checks
python3 tools/check_cases.py --runner PATH/kr_headless --boot PATH/1ST_READ.BIN --disc PATH/tracks --native --follow

# Run one suite or case on the historical baseline. Add --native --follow for native runs.
python3 tools/check_cases.py --runner PATH/kr_headless --boot PATH/1ST_READ.BIN --disc PATH/tracks --suite tracks
python3 tools/check_cases.py --runner PATH/kr_headless --boot PATH/1ST_READ.BIN --disc PATH/tracks --case multiplayer_2p

# Pin refresh requires the baseline runner and matching build metadata from build_dc.py
# Only to replace reference data after reviewing a full baseline run
python3 tools/check_cases.py --runner PATH/kr_headless --boot PATH/1ST_READ.BIN --disc PATH/tracks --play PATH/kr_play --update

# Disc-free synthetic unit tests for the checker and pinned JSON schemas
python3 -m unittest discover -s tests
```

The checker clears inherited `KR_*` variables, writes temporary mixed WAVs (`KR_AUDIO`) and GPU screenshots (`--shot`) inside private temporary directories that are deleted on exit, prints a pass/fail table, and exits `0` if and only if every check passes.

## Reference Cases (13 Cases, 20 Pinned Preview Frames)

Every case enforces zero unresolved SH-4 jumps, zero GD-ROM read failures, zero TA framing/nonfinite warnings, zero untracked store-queue writes, exact CDDA track sequences and sector counts, required `.SFD`/`.DDC` disc file sector coverage, required game-function watch hits, mixed audio output (`KR_AUDIO` FNV-64), and exact CPU preview RGB + metadata digests.

| Case | Suite | What it tests | Virtual frames | Renders | CDDA | Audio FNV-64 | Pinned previews |
| --- | --- | --- | ---: | ---: | --- | --- | --- |
| `boot_title` | `boot` | Natural unskipped boot: `/VLOGO.SFD` (1,712 YUV frames) + Main Street flythrough (`/MAIN01.DDC`) + Jiminy parachute -> Title (`PRESS START BUTTON`) | 6,700 | 4,495 | play 18 | `4903ff9f0e6fa492` | req 400 (FMV), 3500 (Main St), 4495 (Title) |
| `menus_options` | `boot` | Fast-skip -> Title -> Main Menu -> Options menu navigation -> return to Main Menu | 1,350 | 591 | play 18 | `253b41eca4f77db7` | req 520 (Options), 591 (Main Menu) |
| `menus_demo` | `boot` | Fast-skip -> Title -> idle timeout -> automatic Demo Mode AI race on Dinosaur (`ctx1`) | 3,600 | 1,643 | 18 → pause → 6 | `68559677b3d5de35` | req 1643 (Demo race) |
| `adventure_start` | `tracks` | Adventure -> New Game -> No VMU (`YES`) -> `/ENGLISH/VINTRO.SFD` -> Chip -> `AAA` -> Blueprint (`STATUS 0%`) -> Park Map -> Big Thunder Mountain (`thunder1`) active driving | 3,360 | 1,564 | 18 → pause → 15 | `8259ee371b52e330` | req 1000 (Blueprint), 1564 (`thunder1` race) |
| `timetrial_blizzard` | `tracks` | Time Trial -> Chip -> Park Map -> Blizzard Beach (`blizz01`) steered Lap 1 drive crossing start/finish line into **Lap 2/3** (`1:23.0` Lap 1) | 7,605 | 3,617 | 18 → pause → 5 | `d76278af8f504faf` | req 850 (Park Map), 1100 (`READY`), 3617 (`LAP 2/3`) |
| `timetrial_space` | `tracks` | Time Trial -> Park Map (`U, U, R, R`) -> Space Mountain (`prace3`) active driving | 3,450 | 1,633 | 18 → pause → 12 | `98c9177e1a751cca` | req 1633 (`prace3` race) |
| `timetrial_haunted` | `tracks` | Time Trial -> Park Map (`U, U`) -> Haunted Mansion (`hauntm01`) active driving | 3,450 | 1,652 | 18 → pause → 7 | `d91862990f094372` | req 1652 (`hauntm01` race) |
| `timetrial_dinosaur` | `tracks` | Time Trial -> Park Map (`L`) -> Dinosaur (`ctx1`) active driving | 3,450 | 1,633 | 18 → pause → 6 | `a87bc291f5892502` | req 1633 (`ctx1` race) |
| `timetrial_pirates` | `tracks` | Time Trial -> Park Map (`U, L`) -> Pirates of the Caribbean (`carib1`) steered active driving | 3,240 | 1,527 | 18 → pause → 17 | `af6631de5408b17d` | req 1527 (`carib1` race) |
| `response_neutral` | `response` | Blizzard Beach control-response baseline (neutral controller after `GO`), with `KR_WATCH_VEC` | 3,000 | 1,372 | 18 → pause → 5 | `d7f62883b8c8429a` | req 1372 (parked at start) |
| `response_accel` | `response` | Identical until frame 2,600, then holds `A` (`0x0004`) on frames 2,600–2,899 | 3,000 | 1,367 | 18 → pause → 5 | `b6372dfa8549be50` | req 1367 (accelerated) |
| `response_steer` | `response` | Identical until frame 2,600, then holds `A + Right` (`0x0084`) on frames 2,600–2,899 | 3,000 | 1,372 | 18 → pause → 5 | `746d33dedb5e4da4` | req 1372 (accelerated + steered) |
| `multiplayer_2p` | `multiplayer` | 2-Player VS (`KR_MAPLE_PORTS=2` + independent Port A & Port B scripts) -> P1 Chip vs P2 Otto von Stubb on Blizzard Beach split-screen | 3,150 | 1,642 | 18 → pause → 5 | `726571cde13e6d92` | req 1641 (P2 bottom), 1642 (P1 top) |

All 6 distinct race tracks (`thunder1`, `blizz01`, `prace3`, `hauntm01`, `ctx1`, `carib1`) produce distinct final RGB SHA-256 digests, and `response_neutral`, `response_accel`, and `response_steer` each produce distinct final RGB and audio digests.

## Checking a native build and refreshing references

For the combined C build, pass `--native --follow` and supply the headless runner, verified boot file, track folder and optional `--play` executable. A valid stereo recording must have a nonzero peak. In the final three seconds, at least one percent of the samples in each channel must have absolute value 64 or greater. Across the suite, distinct requested disc tracks may not have identical final PCM hashes. The preview checker requires full 640 by 480 RGB frames, rejects uniform frames and requires at least 1,024 nonblack pixels. For each final time trial, control case and split-screen viewport, the checker requires at least 32 triangles, 16 distinct sampled colors and at least one quarter of sampled pixels lit. It samples every 17th pixel. It also rejects identical final views across different time trials. These are checks for blank, repeated and sparse scenes. Inspect the scenes and listen separately when judging fidelity.

Reference refresh requires a runner generated by `tools/build_dc.py --baseline`. The adjacent `omrt-build.json` records the mode, runner and boot hashes, toolkit revision and ordered patch hashes. `--update` checks these before testing and again before writing. It rejects native or partial runs, wait-following scripts, and skipped response or state checks. The historical pins have not been rewritten for local validation.

## Function-Wait Table (`--follow`)

Fixed-frame `KR_MAPLE_SCRIPT` timings depend on GD-ROM and Sofdec load duration. When Lane E replaces Katana/CRI libraries with instant native implementations, screens arrive on earlier frames. [data/script-waits-us-v1.001.json](../data/script-waits-us-v1.001.json) records baseline entry frames for 14 recompiled SH-4 game-code screen/state anchors so `--follow` rewrites every case's inputs into `@<addr>` relative offsets:

| Address | Role in `1ST_READ.BIN` |
| --- | --- |
| `0x8C082960` | Gameloop / Main Street start (after `VLOGO.SFD`) |
| `0x8C0B7160` | Title screen (`PRESS START BUTTON`) |
| `0x8C0B6C00` | Main Menu |
| `0x8C0B5FE0` | Options Menu |
| `0x8C0B6A40` | New Game / Load Game submenu |
| `0x8C0B6C80` | VS Players submenu |
| `0x8C0B8340` | No Memory Card prompt |
| `0x8C05C6C0` | Sofdec movie player (second hit after `0x8C0B8340` marks `VINTRO.SFD`) |
| `0x8C0B1F20` | Character Select (`SELECT1`) init |
| `0x8C0B3020` | Enter Initials init |
| `0x8C0B4500` | Adventure Blueprint (`STATUS 0%`) |
| `0x8C0B3EE0` | Walt Disney World Park Map (`SELECT2`) |
| `0x8C0AD8A0` | Racer init on loaded track |
| `0x8C0ADEC0` | Active race countdown / HUD update |

The game's startup PRNG seed function is `0x8C084F80` (`srand`, called once from `0x8C05DA80` with `R4=0x00000000`, LCG multiplier `1103515245` at `0x8C084FCC`). On the baseline build, running `tools/check_cases.py --follow` passed **all 13 cases + `response_check`** (14/14 checks in 127.6 s), matching every fixed-frame summary SHA-256, audio FNV-64, and CPU preview digest byte-for-byte.

## Control-Response Verification (`response_check`)

`response_neutral`, `response_accel` (`A` on frames 2,600–2,899), and `response_steer` (`A+Right` on frames 2,600–2,899) are sampled at 12 render requests spanning before and after frame 2,600, paired with `KR_WATCH_VEC` probes on player racer update `0x8C0A7F60` (`r4+0x50` motion/position words and `r4+0x5c` orientation words):

| Request | Frame | Neutral vs Accel (px) | Neutral vs Steer (px) | Accel vs Steer (px) |
| ---: | ---: | ---: | ---: | ---: |
| 1,171 | 2,597 | 0 | 0 | 0 |
| 1,172 | 2,599 | 0 | 0 | 0 |
| 1,173 | 2,601 | 0 | 0 | 0 |
| 1,174 | 2,603 | 16,440 | 20,977 | 20,237 |
| 1,175 | 2,605 | 123,445 | 125,837 | 20,051 |
| 1,178 | 2,611 | 275,563 | 276,708 | 140,627 |
| 1,185 | 2,625 | 287,351 | 288,236 | 281,286 |
| 1,200 | 2,655 | 293,790 | 283,842 | 291,107 |

All three runs stay byte-identical through request 1,173 and diverge immediately on request 1,174 (3 virtual frames / 50 ms after the frame-2,600 button press) in both rendered RGB pixels and sampled `0x8C0A7F60` physics vectors.

## Save-State Round-Trip & GPU Parity

- **Save-state round-trip (`state_roundtrip`):** Runs `KR_STATE_TEST=2550:2750` on `response_accel` (saving mid-race before the acceleration press, running across frame 2,600 to safe point 2,750, reloading the 2,550 snapshot, and re-running to 2,750). Every safe point's GAME and HOST fingerprints matched (`0` differences).
- **GPU vs CPU parity (`--play`):** Compares `kr_play --scale 1 --unthrottled --mute --shot REQ=file.ppm` (under Xvfb + Mesa llvmpipe) against the verified CPU preview reference (threshold: ≥ 98.0% of pixels within ±8/255 per channel, matching OpenDemolition). For `multiplayer_2p`, the game draws each 2P split-screen frame in two PowerVR renders into the same framebuffer (odd request = bottom P2 viewport, even request = top P1 viewport); the checker composites the two CPU halves before comparing against the completed even-request GPU framebuffer:

| Check | Request | Mode | Pixels within ±8/255 | Identical pixels | Pixels beyond ±8 |
| --- | ---: | --- | ---: | ---: | ---: |
| `gpu:menus_options` | 520 | 2D/3D castle Options menu | 99.9893% | 62.6123% | 33 / 307,200 |
| `gpu:adventure_start` | 1,564 | Big Thunder Mountain 3D race + HUD | 99.9889% | 86.3148% | 34 / 307,200 |
| `gpu:response_accel` | 1,367 | Blizzard Beach 3D race | 99.9886% | 71.3620% | 35 / 307,200 |
| `gpu:multiplayer_2p` | 1,642 | 2P split-screen (composited 1,641 + 1,642) | 99.9964% | 63.1074% | 11 / 307,200 |

## Deterministic Repeatability

Running the full command (`tools/check_cases.py --runner ... --boot ... --disc ... --play ...`, all 19 checks) **twice back-to-back** produced **19/19 PASS** on both consecutive runs with zero differences in any cycle count, summary SHA-256, audio FNV-64, CPU preview RGB SHA-256, response digest, save-state fingerprint, or GPU parity metric.

## What Was Tested vs Not Tested

**Tested:**
- Natural unskipped boot (`VLOGO.SFD` + Main Street flythrough + Title), Options navigation, Demo Mode (`ctx1`), Adventure (`VINTRO.SFD` + Blueprint + `thunder1`), Time Trial across 5 distinct Park Map tracks (`blizz01` through Lap 1 → Lap 2 transition, `prace3`, `hauntm01`, `ctx1`, `carib1`), 3-way control response (`neutral` / `accel` / `steer`), and 2-player VS split-screen (`KR_MAPLE_PORTS=2`, independent Port A and Port B inputs).
- Deterministic repeatability across two consecutive full runs, timing-independent `@<addr>` function-wait replay (`--follow`), mid-race save-state round-trip (`KR_STATE_TEST=2550:2750`), mixed audio digests (`KR_AUDIO` + all 16 CDDA tracks), and OpenGL `kr_play --shot` parity against CPU previews.
- Synthetic disc-free unit tests (`tests/test_cases.py`) covering script parsing, wait-script validation, trace defect rejection, comparison/mismatch reporting, PPM/split-screen compositing, and pinned JSON schema integrity.

**Not tested yet:**
- The remaining 7 race tracks not included in this fast regression suite (`auto01`, `jungle01`, `mgmhw1`, `night01`, `roknrol1`, `splash01`, `ttrack1`, `typhoon1` — covered by Lane A Milestone A2).
- 3-player and 4-player split-screen (`KR_MAPLE_PORTS=3|4` and `/SMALL/*.DDC` assets).
- VMU memory-unit saving and loading (`KR_MAPLE_MEMORY` — owned by Lane B; all cases here run with no VMU connected).
- Audio fidelity on speakers and headphones. See [sound](sound.md) for the earlier driver work and [validation](validation.md) for the native mixer repair.
- Cross-compiler / cross-OS verification (Clang, Windows/macOS, hardware OpenGL GPUs) and comparison against a physical Dreamcast console.
