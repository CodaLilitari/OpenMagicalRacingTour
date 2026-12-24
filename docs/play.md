# Play OpenMagicalRacingTour

Build and run **Walt Disney World Quest: Magical Racing Tour** (Dreamcast USA V1.001) in an SDL3/OpenGL window from your own disc image, with higher internal resolution, optional 16:9 widescreen and MSAA, 1 to 4 players split-screen, customizable keyboard and gamepad bindings, Dreamcast VMU saves, and an optional uncompressed Windows texture pack.

> [!IMPORTANT]
> Keep your disc image, extracted files, compiled player folder, and any texture pack **private and outside any Git checkout**. Both [tools/package_player.py](../tools/package_player.py) and [tools/win_textures.py](../tools/win_textures.py) refuse to write inside a Git working tree.

## Quick start (one-command build and package)

### What you need

- Your own **Dreamcast USA V1.001** disc image (`.gdi` with all track files beside it, or `.chd`). The packager extracts `/1ST_READ.BIN` and checks its SHA-256 against [data/known-files.json](../data/known-files.json).
- Python 3.10 or newer (standard library only — no `pip` packages needed).
- Git, GCC or Clang, SDL3 development files (`pkg-config` on Linux, or `--sdl PATH_TO_SDL3`), and an OpenGL 3.3+ display.
- *(Optional)* Your own Windows disc (`WDWQMRT_UK.ISO`, `LEVEL.PKR`, or extracted `.DFX`/`.VD3` folder) if you want the optional Windows texture pack.

### Build a ready-to-play folder

From the repository root (after `git clone --recursive`):

```sh
# 1-player default (clean 4:3 at 1280x960, VMU saves enabled, reads .gdi/.chd directly)
python3 tools/package_player.py /path/to/game.gdi /path/to/omrt-player --cc gcc -j 4

# Optional: add Windows textures, 16:9 widescreen, 4x MSAA, and 4-player split-screen bindings
python3 tools/package_player.py /path/to/game.gdi /path/to/omrt-player \
    --win-iso /path/to/WDWQMRT_UK.ISO --wide --scale 2 --msaa 4 --players 4 --cc gcc -j 4
```

Then start the game directly — no disc argument needed:

```sh
/path/to/omrt-player/OpenMagicalRacingTour
# or: /path/to/omrt-player/play.sh  (play.bat on Windows)
```

### What the player folder contains

`package_player.py` clones `katana-recomp` into a temporary staging folder, applies `patches/katana-recomp/*.patch`, verifies `1ST_READ.BIN`, builds the SDL3/OpenGL player, and writes a self-contained folder outside Git:

| Path | Purpose |
| --- | --- |
| `OpenMagicalRacingTour` | Compiled player executable (`OpenMagicalRacingTour.exe` + `SDL3.dll` on Windows) |
| `options.txt` | Default display, bindings, saves, states, and texture-pack options (CLI flags override) |
| `disc.txt` | Path to your `.gdi`/`.chd` image (or local `tracks/` when built with `--extract-tracks`) |
| `bindings/` | Tested 1P, 2P, 3P, and 4P keyboard + gamepad profiles copied from [bindings/](../bindings/) |
| `saves/` | Dreamcast VMU memory unit folder (`--memory saves`, creates `saves/A1.bin`) |
| `states/` | Quick save-state folder (`--states states`, F5 save / F9 load) |
| `textures/` | Optional Windows texture pack (created when `--win-iso` is passed) |
| `play.sh` / `play.bat` | Convenience launcher |
| `README.txt` | Quick-start controls and settings card |
| `last-run.log` | Written automatically on each launch in player mode for diagnostics |

By default the packaged player reads your `.gdi` or `.chd` directly — including all 16 CD-DA music tracks — without copying disc data. Pass `--extract-tracks` if you prefer an unpacked `tracks/` folder (data + all 16 `trackNN.raw` audio tracks) beside the executable.

---

## Widescreen, higher resolution, and MSAA

![Widescreen 16:9, internal resolution scaling, and MSAA comparison](screenshots/widescreen-resolution.png)

Edit `options.txt` beside your packaged executable (or pass flags on the command line) to configure resolution and antialiasing:

| Option | Resolution | Notes |
| --- | --- | --- |
| `--scale 1` | 640 × 480 (4:3) | Native Dreamcast internal resolution |
| `--scale 2` *(default)* | 1280 × 960 (4:3) | Clean 2× integer scale with zero sky-quad or menu caveats |
| `--scale 3` | 1920 × 1440 (4:3) | Crisp 3× internal rendering for 1440p/4K displays |
| `--wide --scale 2` | 1708 × 960 (16:9) | True 3D widescreen field of view; 2D HUD stays centered and unstretched |
| `--wide --scale 2 --msaa 4` | 1708 × 960 (16:9) | Adds 4× multisample antialiasing (`--msaa 2`, `4`, or `8`) |
| `--fullscreen` | Desktop size | Starts in fullscreen (press **F11** anytime to toggle) |

### Honest notes on 16:9 widescreen (`--wide`)

Katana extends the 3D viewport horizontally to 16:9 while keeping 2D HUD sprites (`LAP`, `TIME`, coins, minimap, menus) centered at 4:3 aspect. Tested across menus, the Park Map, Blizzard Beach (circuit), Typhoon Lagoon (arena), and 2P/4P split-screen (`0 dropped`, `0 unsupported`, `0 without a scene`), three game-side 4:3 assumptions remain visible in 1-player `--wide`:

1. **1-player daytime sky quad**: Outdoor 1-player tracks submit their sky gradient as a 640 × 480 screen-space quad (`x = 0..640`), leaving black sky wedges above the horizon outside the central 4:3 band (visible at the top-left of panel 2 above).
2. **Extreme-edge frustum culling**: Because the game's own visibility culling still uses a 4:3 frustum, occasional terrain chunks near the far left/right 16:9 edges can clip (visible on the far-left water edge of Typhoon Lagoon in panel 4).
3. **2D menus**: Full-screen 2D menus such as the Park Map (`SELECT2`) pillarbox at 4:3; an off-screen pre-staged cursor sprite can briefly peek near the far-right 16:9 border.

**4-player split-screen widescreen (`--wide --scale 2`)** has none of the sky-quad artifacts: multiplayer uses a dark sky background, so all four quadrants widen cleanly to 16:9. Because of the 1-player sky-quad borders, `package_player.py` defaults to clean 4:3 `--scale 2` and leaves `--wide` opt-in.

---

## Controls and 2 to 4 player split-screen

![2-player, 3-player, and 4-player VS split-screen racing in 4:3 and 16:9](screenshots/split-screen-2p-3p-4p.png)

### Verified Dreamcast controls

Mappings were verified against Dreamcast `1ST_READ.BIN`'s standard-controller table (`table1` at `0x8C13BCD8` for device signature `0x000F06FE`) and live steering/acceleration/hop checks in `kr_play`:

| Action | Dreamcast | Default Keyboard (`bindings/*.txt`) | Gamepad (`bindings/*.txt`) |
| --- | --- | --- | --- |
| Steer / Menus | D-pad / Left Stick (proportional analog) | Arrow keys or `W A S D` | D-pad or Left Stick |
| Accelerate / Confirm | `A` | `Space`, `J`, or `Z` | South (`A` / Cross) |
| Brake (stop) / Back | `B` | `Left Shift`, `K`, or `X` | East (`B` / Circle) |
| Reverse | `D-pad Down` / `Stick Down` | `Down` or `S` | D-pad Down / Stick Down |
| Hop / Jump / Powerslide | `R-Trigger` | `E` or `Right Shift` | Right Trigger (`R2`) or `R1` |
| Use Item / Drift modifier | `X` | `Left Ctrl`, `U`, or `C` | West (`X` / Square) |
| Left Trigger (secondary) | `L-Trigger` | `Q` | Left Trigger (`L2`) or `L1` |
| Camera / Look Back | `Y` | `Left Alt`, `I`, or `V` | North (`Y` / Triangle) |
| Pause / Skip Logos & Intro | `Start` | `Enter` | Start |

> [!NOTE]
> On a standard Dreamcast controller, **A** accelerates and **R-Trigger** hops/powerslides (only the Dreamcast racing wheel profile maps gas to R-Trigger). **B** brakes to a stop; hold **Down** (`S` / D-pad Down) to reverse.

**Window & utility shortcuts** (built into `kr_play`):

- **Tab** (hold): fast forward (`fast-forward = key:Tab`)
- **F5** / **F9**: quick-save / quick-load state (stored in `states/`)
- **F11**: toggle fullscreen
- **F12**: save PNG screenshot
- **Esc**: quit

### Included bindings profiles (`bindings/`)

All four profiles follow [katana-recomp's bindings format](../katana-recomp/docs/input.md) and pass both `katana-recomp/tools/bindings.py` and `kr_play --bindings ... --print-bindings` with zero warnings:

| Profile | Ports | Intended setup |
| --- | :---: | --- |
| [bindings/keyboard.txt](../bindings/keyboard.txt) | 1 (`A`) | 1 player on keyboard or gamepad (default) |
| [bindings/2p-keyboard-pad.txt](../bindings/2p-keyboard-pad.txt) | 2 (`A`, `B`) | 2-player VS: keyboard on Port A + gamepad on Port B (or 2 gamepads) |
| [bindings/3p.txt](../bindings/3p.txt) | 3 (`A`–`C`) | 3-player VS: keyboard on Port A + 2 gamepads on Ports B–C |
| [bindings/4p.txt](../bindings/4p.txt) | 4 (`A`–`D`) | 4-player VS: keyboard on Port A + 3 gamepads on Ports B–D |

To play 2–4 players purely on gamepads (no keyboard on Port A), change `pads = auto` to `pads = A B` (2P), `pads = A B C` (3P), or `pads = A B C D` (4P) and set `keyboard = none` in your copy of the bindings file.

### Split-screen verification details

In **Main Menu → VS Race**, the **2 PLAYERS**, **3 PLAYERS**, and **4 PLAYERS** modes unlock automatically once `players = 2`, `3`, or `4` is active in your bindings file:

- **Character Select tip**: Each player's character carousel scrolls with **Up / Down** (Left/Right is ignored) and starts on Chip; pick distinct characters with Up/Down + `A`.
- **2 Players VS**: Loads the full-detail root track files (`/BLIZZ01.DDC` 451/451 sectors, `/BLIZZ01.VDC` 663/663 sectors) and renders 2 horizontal halves per presented frame.
- **3 Players VS & 4 Players VS**: Automatically switch to the disc's reduced-memory `/SMALL/` track assets (`/SMALL/BLIZZ01.DDC` 433/433 sectors, `/SMALL/BLIZZ01.VDC` 619/619 sectors) and compose all 4 quadrants per presented frame without half-screen flicker (3P places the course minimap in quadrant 4; 4P centers it).
- **Live multi-controller verification**: Tested in `kr_play` with `bindings/4p.txt` and staged SDL keyboard + 3 virtual gamepads (`KR_PLAY_INPUT` + `KR_LOG_INPUT`), confirming independent per-port navigation through Character Select and active 4-player driving on Blizzard Beach.

---

## Optional Windows texture pack (`tools/win_textures.py`)

![Stock Dreamcast VQ vs Windows texture pack comparison on Rock 'n' Roller Coaster and Blizzard Beach](screenshots/windows-textures-compare.png)

As documented in [docs/findings.md](findings.md), the Dreamcast version compresses almost all track and object textures with PowerVR2 VQ compression, while the Windows release stores the same art as **uncompressed 15-bit BGR555** — and includes higher-resolution (128 × 128 vs 64 × 64) versions of street signs, brick walls, and props on levels such as Rock 'n' Roller Coaster (`ROKNROL1`) and Blizzard Beach (`BLIZZ01`).

If you own both the Dreamcast and Windows discs, [tools/win_textures.py](../tools/win_textures.py) builds a ready-to-use `--textures` PNG pack outside any Git checkout using only Python's standard library:

```sh
python3 tools/win_textures.py \
    /path/to/game.gdi \
    /path/to/WDWQMRT_UK.ISO \
    /path/to/win-texpack
```

Then enable it in `options.txt` (`--textures /path/to/win-texpack`) or pass `--win-iso /path/to/WDWQMRT_UK.ISO` directly to `tools/package_player.py`.

### How `tools/win_textures.py` pairs and converts textures

- **Read-only multi-source input**: Accepts Dreamcast `.gdi`, `.chd`, or extracted `.DDC`/`.VDC` folders, and Windows `.iso` (`WDWQMRT_UK.ISO`), `LEVEL.PKR`, or extracted `.DFX`/`.VD3` folders.
- **Exact Dreamcast slot & digest parity**: Decodes `sPVR` bit-13 (`0x2000`) 13-variant car-paint slots (from `1ST_READ.BIN` `f_8c0ae6a0`) and replicates `katana-recomp`'s exact `kr_texture.c` channel expansion + `kr_texpack.c` 64-bit FNV-1a digest (`WIDTHxHEIGHT-DIGEST.png`). Verified at **100.00% digest match** against live `kr_play --dump-textures` (**601/601** non-YUV textures on `BLIZZ01`, **611/611** on `ROKNROL1`).
- **Structural geometry pairing (immune to index shifts)**: Matches Dreamcast `.DDC` and Windows `.DFX` textures through terrain faces, animated texture tables (`AniTexInfo`), and object model faces — handling index offsets such as `ROKNROL1`'s `+1` terrain shift with zero conflicts — plus a strict RGB visual fallback for 2D UI sprites.
- **Transparency, mirroring, and mipmap safety**:
  - `RGB565` and fully opaque textures force `alpha = 255` so pure black `0x0000` in Windows BGR555 never becomes transparent.
  - `ARGB4444` translucent textures combine uncompressed Windows RGB with Dreamcast's bilinearly resampled smooth 4-bit alpha.
  - `ARGB1555` cutout textures heal interior pure-black ink pinholes (such as the peace symbol inside `S4NPARK`'s *NO PARKING ANY TIME* sign) while keeping crisp 128 × 128 outer edges, and skip thin-strut punch-through cutouts (scaffolds, sawhorse legs) whose narrow bars would erode under OpenGL's box-filtered `glGenerateMipmap` (pass `--keep-thin-cutouts` to include them anyway).
  - Never downgrades resolution when Dreamcast carries higher native detail, skips byte-identical zero-gain textures, and guards color-swapped racer variants (`0x2000`) and Dreamcast-only UI icons by RGB MAE.

### Measured pack results

Built from USA V1.001 `game.gdi` + UK `WDWQMRT_UK.ISO`:

- **Pack size**: **3,629 unique PNG textures** (**521 higher-res**) across all **36 level sets** (18 root + 18 `/SMALL/`), built in ~1m50s (`11,744` structural + `5,177` visual pairs, `11,221` shared duplicates, `2,071` skipped by quality/size/thin-cutout guards).
- **Live verification in `kr_play --scale 2 --textures ... --wait-for-textures`**:
  - **Rock 'n' Roller Coaster (`ROKNROL1`)**: **504 textures drawn from pack** (`466` images read, **0 could not be**, 31 ms); identical `1,458` render requests, `1,210,062` triangles, and `741` texture decodes vs stock Dreamcast (`0 dropped`, `0 unsupported`).
  - **Blizzard Beach (`BLIZZ01`)**: **505 textures drawn from pack** (`468` images read, **0 could not be**, 44 ms); identical `1,369` render requests, `1,445,344` triangles, and `733` texture decodes vs stock Dreamcast (`0 dropped`, `0 unsupported`).

---

## VMU saves, quick states, and developer builds

- **VMU saves**: Packaged players automatically enable `--memory saves` and create `saves/A1.bin` (131,072 bytes). When the game asks to save your Adventure progress, choose **Yes** so progress persists across runs. See [docs/saves.md](saves.md).
- **Quick save states**: Press **F5** to save and **F9** to reload inside `states/` (`--states states`).
- **Manual developer build**: Use `tools/build_dc.py` directly if you also want `kr_headless` and intermediate build artifacts:

```sh
python3 tools/build_dc.py path/to/game.gdi path/to/work --cc gcc -j 4 --play
path/to/work/builds/kr-headless-*/kr_play path/to/work/boot/1ST_READ.BIN \
    --disc path/to/work/tracks --bindings bindings/keyboard.txt \
    --memory path/to/work/saves --scale 2
```

---

## What was tested vs. not tested

### Verified on Linux (WSLg / Xvfb)

- **Environment**: Linux x86_64, GCC, SDL3, Mesa 26.2 `llvmpipe` software OpenGL under Xvfb/WSLg.
- **Display modes**: `--scale 1` (640×480), `--scale 2` (1280×960), `--scale 3` (1920×1440), `--wide --scale 2` (1708×960), `--wide --scale 2 --msaa 4`, and `--fullscreen` across menus, Park Map, Blizzard Beach, Typhoon Lagoon, and 2P/4P split-screen — all visually inspected, `0 dropped`, `0 unsupported`.
- **Multiplayer & bindings**: 2P, 3P, and 4P VS split-screen races visually verified (including `/SMALL/` asset switching and zero multi-part flicker), all 4 `bindings/*.txt` profiles validated with zero warnings, and 4-player staged SDL keyboard + 3 virtual gamepads driven live into Blizzard Beach.
- **Windows texture pack**: Built from full retail `game.gdi` + `WDWQMRT_UK.ISO` across all 36 level sets; visually verified before/after in live `kr_play --textures --wait-for-textures` on `ROKNROL1` and `BLIZZ01`.
- **One-command packaging**: Full end-to-end build (`5,117` functions, `49` C files compiled with `gcc -O2 -j 4`) and direct player-mode launch tested on both `.gdi` directly (`2,700` frames, `1,205` render requests, `options.txt` + `disc.txt`, `textures/` `3,629` images with `490` drawn in 22 ms and `0` errors, `saves/A1.bin` 128 KB auto-created, `0 dropped`, `0 unsupported`) and `--extract-tracks` (`16/16` CD-DA tracks, `1708 × 960 (16:9) MSAA 4x`, `4 controllers in ports A to D`, `600` frames, `381` render requests, `0 dropped`, `0 unsupported`).

### Not tested yet

- **Native Windows host** builds, launches, and `play.bat` / `SDL3.dll` packaging (Windows code paths in `package_player.py` are unit-tested synthetically only).
- **Hardware GPU** frame pacing and 60 fps responsiveness (tests ran under Mesa `llvmpipe`).
- **Physical USB / Dreamcast gamepads** and keyboard ergonomics in human hands (multi-controller input was verified via staged SDL events).
- **Human speaker / headphone listening** of CD-DA music and sound effects (audio waveforms and CD-DA parity were verified programmatically in [docs/sound.md](sound.md)).
- **Visual walkthrough of all 18 levels** under the Windows texture pack (structural pairing ran across all 36 level sets; live visual inspection covered `ROKNROL1` and `BLIZZ01`).
