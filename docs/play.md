# Play OpenMagicalRacingTour

Build and run **Walt Disney World Quest: Magical Racing Tour** (Dreamcast USA V1.001) in an SDL3/OpenGL window from your own disc image, with higher internal resolution, optional 16:9 widescreen and MSAA, 1 to 4 players split-screen, customizable keyboard and gamepad bindings, Dreamcast VMU saves, optional Windows artwork, final-picture filtering and 48 kHz stereo.

> [!IMPORTANT]
> Keep your disc image, extracted files, compiled player folder, and all texture and sound packs **private and outside any Git checkout**. Both [tools/package_player.py](../tools/package_player.py) and [tools/win_textures.py](../tools/win_textures.py) refuse to write inside a Git working tree.

## One-time Windows setup

Use [Windows Full v0.3.0](https://github.com/CodaLilitari/OpenMagicalRacingTour/releases/download/v0.3.0/OpenMagicalRacingTour-v0.3.0-windows-x64-full.zip) on x64 Windows with .NET Framework 4.8 and an OpenGL 3.3 display. This community build is unsigned. [Compare its checksum](release.md) before use.

1. Extract the **whole ZIP** into a writable folder outside Git, for example `D:\Games\TourSetup`. Keep at least **3 GiB free** on the destination drive. Allow **4 GiB** for the HD packs. Short paths help older Windows tools. Leave `windows-x64.zip` inside the setup folder unopened.
2. Double-click **Setup.exe**. Drag your Dreamcast US V1.001 CHD or GDI into the window, or click **Browse**. For GDI, leave the track files in their original locations. If you already have an installed player, [reuse its tracks](updates.md#reuse-a-player) by selecting `tracks/disc.toc`. A PlayStation image or the PC edition alone cannot provide this player.
3. Optionally drop in the UK Windows ISO or its original `LEVEL.PKR`. Both files can be selected together by dropping the two disc images. The comparison runs locally. The ISO supplies optional sounds as well as artwork. `LEVEL.PKR` supplies only artwork. Both can be added later.
4. Pick the **Install folder**. Choose an empty folder or a parent for a new `MagicalRacing-v0.3.0` folder. Choose **Settings** to adjust controls and rendering presets. **Done** returns to the main page.
5. To make the [HD packs](hd-packs.md), choose **HD Packs** and **Select HD packs**. This returns to the main page. To set individual options, use the arrows in **HD Packs** and click **Done**. Originals are required for the first build.
6. **Build & play** or **Set up & play** verifies the discs, extracts three data tracks and sixteen audio tracks, builds the player and starts it. **Install only** leaves the player ready without opening a game window. Allow several minutes. **Details** shows the current work. Keep setup open while it runs.

![Setup with optional UK artwork selected](screenshots/setup.png)

### Picture and sound

**HD movies** keeps the original frame rate and language. It draws directly from the decoded picture and upscales during playback. You can toggle it in **Settings** or **HD Packs**. Choose **Use originals** in HD Packs to reset the picture, movies, sound and artwork together. It keeps installed packs on disk.

To watch a film outside the game, return to the installed player page in Windows Full and choose [Movie Room](hd-packs.md#movie-room). All eight entries play directly from the verified tracks, including the extra intro in the English folder. **Space** pauses, **Tab** swaps picture modes and **Esc** returns.

Start with **2× scale**, **4× MSAA** and **Clear** for a 1280 × 960 window in classic mode. Try **Original** with the same resolution and MSAA to compare. Clear processes the finished game image once, including the game HUD and all split-screen views. It smooths diagonal steps and restores some local contrast. The final pass also averages samples when a large render is reduced to a smaller window. If the GPU cannot run the pass, the game keeps the original presentation.

Sound and artwork are independent. Use the arrows next to **Sound** to cycle between available choices. Choose **Done**, then **Save settings** or **Play**.

| Setting | What you hear |
| --- | --- |
| Original | The standard 44.1 kHz stereo mix. This is the default. |
| HD | A 48 kHz mix of your Dreamcast recordings. Setup prepares this bank automatically. |
| HD + PC | Available with the UK ISO. Uses matched, gain-adjusted PCM effects and higher-rate English lines. Other recordings use Dreamcast sources. |
| HD • Dreamcast | With the PC bank installed, this choice plays Dreamcast-only HD. |
| Restored | Available once you build [a local 48 kHz bank](sound.md#build-a-restored-bank). Select it after reopening Setup. |

All modes fix a problem where long speech and other streamed sounds could repeat their opening instead of advancing.

Setup keeps the Dreamcast bank in `sound.omra`, the optional UK matches in `sound-pc.omra` and a separately built restoration in `restored.omra`. Store these files with your private player. The lower-level developer command `tools/package_player.py` omits bank preparation.

For the command line, `tools/setup_player.py` accepts `--clear-picture` and `--sound hd`. HD uses the best installed bank. Use `--sound hd-dc` to choose only the Dreamcast bank. For a single launch, append `--original-sound` or `--original-picture` to `play.bat` or `play.sh`. Returning both to Original leaves all installed packs and saves in place.

[Updates](updates.md) is off by default. A newer Setup is downloaded and checked separately when requested. Upgrading from an older version requires a new player folder. When reusing tracks, **Copy cards** can copy your backed-up VMU cards. Quick states belong to their original build. Quick states from v0.2.0 and v0.1.0 do not fit this version.

### Which artwork should I choose?

Click the artwork button to cycle through the choices. You can change artwork independently of screen resolution.

| Choice | What appears in the player | First use |
| --- | --- | --- |
| Dreamcast | The original textures | Dreamcast image only |
| HD 2× | 5,987 double-size textures | Dreamcast image only |
| HD + PC | Same coverage, using the higher-detail Windows sources for 334 images before upscaling | Dreamcast plus UK Windows disc or LEVEL.PKR |
| Best detail | 334 replacements with more usable pixels, including 87 first seen on Haunted Mansion and 49 on Splash Mountain | UK Windows disc or `LEVEL.PKR` |
| Full PC | 3,629 replacements including same-size uncompressed artwork and approximate visual matches | UK Windows disc or `LEVEL.PKR` |

Best detail is selected when you first supply a Windows image. It keeps the Dreamcast texture unless the geometry agrees, at least one used dimension increases, neither decreases and mean sampled RGB difference is at most 12 out of 255. It also applies the usual cutout guards. Size and colour agreement do not guarantee an artistic improvement. Full PC can change colour, edges and fine details even when the source size stays the same. Artwork profiles leave course logic and the audio selection alone.

Adding a missing pack later uses the three data tracks from your installation. Profiles with PC artwork also need the Windows image you choose. Use **Add artwork**, **Add sounds**, **Add both** or **Add & play** as appropriate. Each installed profile can be selected again without either disc. The launcher checks the UK image or archive by size and SHA-256. For a remastered ISO with a different file layout, try its unmodified `LEVEL.PKR` if it matches the UK release.

### Return to the track

![Returning player with HD + PC artwork installed](screenshots/setup-ready.png)

Open **Setup.exe** again and select **Play**. The setup folder contains `omrt-last-player.json` with the last player location. The player has its own `omrt-player.json`, `options.txt` and private `tracks/` folder. You can move the player as a unit and use **Switch** or **Change** to select it. Choose **Save settings** or **Play** to remember the new location. **Check files** verifies the extracted track hashes and checks the installed sound banks and artwork files. It never restores missing files automatically.

You can also run `play.bat` directly. It carries your practice setting into the game. Launching the raw player executable alone uses the normal HUD unless `OMRT_COACH=1` is set. Keep `saves/` and `states/` with your player and back them up before changing installations. Manual changes to managed options, the launcher script or the player are preserved. If you prefer editing `options.txt` directly, launch the standalone player.

![Local players, screen and practice settings](screenshots/setup-settings.png)

Use Tab and Shift+Tab to focus controls, Space or Enter to activate, and the arrow keys to change settings. Escape returns from a panel or closes idle setup. You can paste a full image path with Ctrl+V on the main page. On a slower GPU start at 1× with MSAA off. The optional [practice coach](replays.md) appears only in solo gameplay.

### Setup from source

Use the [source bundle](https://github.com/CodaLilitari/OpenMagicalRacingTour/releases/download/v0.3.0/OpenMagicalRacingTour-v0.3.0-source.zip) or a recursive clone. `python3 -B Setup.pyw` opens the Tk setup window with compiler, SDL and direct-image options. On Windows the source version can download pinned portable tools on request. Windows Full already includes the offline tools. For Linux use the development packages described below, Tk for the window and libFLAC for compressed audio.

```sh
python3 -B tools/setup_player.py /discs/game.chd /games/player --cc gcc \
    --windows /discs/WDWQMRT_UK.ISO --textures detail --coach --scale 2 --msaa 4
/games/player/play.sh
```

For a Windows source build, `--cache D:\Tools\OMRT --download` downloads verified compiler, SDL3 and FLAC packages into a separate cache. Omit `--download` for a populated cache. In Windows Full use `python\python.exe -B tools\setup_player.py` with your disc, output folder and `--bundled`. To conserve disk space in a source build use `--direct` and keep the source image available.

## Developer packaging with direct image access

### What you need

- Your own **Dreamcast USA V1.001** disc image (`.gdi` with all track files beside it, or `.chd`). The packager extracts `/1ST_READ.BIN` and checks its SHA-256 against [data/known-files.json](../data/known-files.json).
- Python 3.10 or newer (standard library only — no `pip` packages needed).
- Git, GCC or Clang, SDL 3.4 or newer with its development files (`pkg-config` on Linux, or `--sdl PATH_TO_SDL3`), and an OpenGL 3.3+ display. SDL 3.2, which some Linux distributions still ship, lacks the PNG functions the player uses. Check with `pkg-config --modversion sdl3`.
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
| `options.txt` | Display, bindings, saves, states, artwork and sound options. Command-line flags override these. |
| `disc.txt` | Path to your `.gdi`/`.chd` image (or local `tracks/` when built with `--extract-tracks`) |
| `bindings/` | Tested 1P, 2P, 3P, and 4P keyboard + gamepad profiles copied from [bindings/](../bindings/) |
| `saves/` | Dreamcast VMU memory unit folder (`--memory saves`, creates `saves/A1.bin`) |
| `states/` | Quick save-state folder (`--states states`, F5 save / F9 load) |
| `textures/` | Optional Windows texture pack (created when `--win-iso` is passed) |
| `play.sh` / `play.bat` | Convenience launcher |
| `README.txt` | Quick-start controls and settings card |
| `last-run.log` | Written automatically on each launch in player mode for diagnostics |

By default `tools/package_player.py` reads your `.gdi` or `.chd` directly — including all 16 CD-DA music tracks — without copying disc data. Pass `--extract-tracks` if you prefer an unpacked `tracks/` folder (data + all 16 `trackNN.raw` audio tracks) beside the executable.

---

## Widescreen, higher resolution, and MSAA

![Widescreen 16:9, internal resolution scaling, and MSAA comparison](screenshots/widescreen-resolution.png)

Edit `options.txt` beside your packaged executable (or pass flags on the command line) to configure resolution and antialiasing:

| Option | Resolution | Notes |
| --- | --- | --- |
| `--scale 1` | 640 × 480 (4:3) | Native Dreamcast internal resolution |
| `--scale 2` *(default)* | 1280 × 960 (4:3) | Clean 2× integer scale with zero sky-quad or menu caveats |
| `--scale 3` | 1920 × 1440 (4:3) | Crisp 3× internal rendering for 1440p/4K displays |
| `--wide --scale 2` | 1708 × 960 (16:9) | Shows more of the track on both sides; 2D HUD stays centered and unstretched |
| `--wide --scale 2 --msaa 4` | 1708 × 960 (16:9) | Adds 4× multisample antialiasing (`--msaa 2`, `4`, or `8`) |
| `--fullscreen` | Desktop size | Starts in fullscreen (press **F11** anytime to toggle) |

### Widescreen and classic presentation

The 3D view opens out to 16:9 and shows the whole track up to the edges of the picture:

![Test Track and Splash Mountain in 16:9. Left v0.2.0 with gaps at the sides, right v0.3.0 without](screenshots/wide-sight.png)

*Left v0.2.0, right v0.3.0 at the same spots.*

The game itself leaves out what its 4:3 camera cannot see. Up to v0.2.0 walls, the edge of the road, other karts and parts of the night sky were therefore missing at the far left and right. Since v0.3.0 [the new camera](../cleanroom/README.md) knows how wide the picture is, and so does the code that draws. Once in a while a corner of the sky is still missing, as it is in 4:3. More in sight also means that a few things come to life a little earlier, so a race in 16:9 can go slightly differently from one in 4:3. Online, the wider sight is on only if every player uses 16:9. Otherwise the old gaps are back for that session.

The HUD stays centered in the original 4:3 area. Outdoor tracks draw a gradient with the original screen width, and the renderer continues its colour bands across the two side margins ([measurements](validation.md#widescreen-margins)). Menus such as the Park Map keep their side bars, and a staged cursor can peek in at one edge. `--classic` is for the game as it was: with the gaps, and without the sky extension and the practice display. Classic 4:3 at 2× remains the default.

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

- **Pack size**: **3,629 unique PNG textures** (**521 flagged as larger on at least one axis in the earlier broad comparison**) across all **36 level sets** (18 root + 18 `/SMALL/`), built in ~1m50s (`11,744` structural + `5,177` visual pairs, `11,221` shared duplicates, `2,071` skipped by quality/size/thin-cutout guards).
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

### Windows x64 developer build validation on 26 December 2026

The Dreamcast port built with Clang, the Windows SDK and the SDL3 3.4.2 VC development files. The GUI build ships with `SDL3.dll`, `play.bat`, controller profiles and a `disc.txt` pointing to a private disc. Start the executable from that folder. For this direct developer build, update `disc.txt` if the disc moves. One-time Setup uses relative paths for its extracted tracks.

From PowerShell, with a private CHD and the extracted SDL development folder, use a new external output directory.

```powershell
python -B tools/package_player.py D:\private\game.chd D:\private\player --cc clang --sdl D:\SDK\SDL3-3.4.2 -j 1
```

For `--extract-tracks` from a CHD, set `KR_LIBFLAC` to the matching 64-bit libFLAC DLL if Python cannot find it. The extracted package and the direct-disc package were checked separately. `--keep-build` reuses a matching toolkit and validates the current disc and extracted files. Use a fresh output directory for an old or changed toolkit. See [the validation record](validation.md) for the scope of the Windows runs.

If the sound breaks up at scene changes, try `--extract-tracks` in a fresh private package folder. On the test machine this used about 1.02 GiB for the data and audio tracks. The Windows player had fewer audio queue restarts with the unpacked files during two scripted trials. It opened the same game and wrote the same Adventure save through either route. The queue measurements used a silent SDL device. They cannot predict how another sound device will behave.

### Further tests

- Interactive Windows startup from Explorer and human testing of the default bindings.
- Visible-window frame pacing, display sync and hands-on responsiveness. The [Windows timing check](validation.md) used an NVIDIA GPU with a hidden window, vertical sync disabled and a silent SDL device.
- **Physical USB / Dreamcast gamepads** and keyboard ergonomics in human hands (multi-controller input was verified via staged SDL events).
- **Human speaker / headphone listening** of CD-DA music and sound effects (audio waveforms and CD-DA parity were verified programmatically in [docs/sound.md](sound.md)).
- **Visual walkthrough of all 18 levels** under the Windows texture pack (structural pairing ran across all 36 level sets; live visual inspection covered `ROKNROL1` and `BLIZZ01`).
