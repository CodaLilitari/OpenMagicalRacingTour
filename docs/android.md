# Android Port (`arm64-v8a`)

OpenMagicalRacingTour can be built as a private, locally signed **Android `arm64-v8a` APK** from your own verified Dreamcast US V1.001 disc image (`.gdi` or `.chd`) using [tools/package_android.py](../tools/package_android.py).

![OpenGL ES 3.0 19.5:9 Galaxy S24 Ultra touch overlay over Blizzard Beach gameplay](screenshots/android-s24-touch.png)

*OpenGL ES 3.0 (`--wide --scale 2`, 1708 × 960 internal) with the screen-space multi-touch overlay on a 19.5:9 (Galaxy S24 Ultra) landscape viewport.*

## Architecture

- **Pure C11 native game + libraries (`libmain.so`)**: All 7 clean-room Dreamcast library families ([`native/`](../native/)), 100% of reached Dreamcast game code ([`port/`](../port/)), the remaining recompiled SH-4 code, `libchdr` (`.chd` reader), and `katana-recomp`'s runtime compile directly to `arm64-v8a` via Android NDK Clang with 16 KB ELF segment alignment (`-Wl,-z,max-page-size=16384`).
- **AArch64 stack switching**: `katana-recomp`'s `kr_stack.c` already provides native AArch64 stack-switch assembly (`mmap` + `mprotect`), compiled with `-mbranch-protection=none` for ARMv9.2 devices (including Snapdragon 8 Gen 3).
- **OpenGL ES 3.0 renderer**: [patches/katana-recomp/0004-Android-OpenGL-ES-3.0-and-touch-controls.patch](../patches/katana-recomp/0004-Android-OpenGL-ES-3.0-and-touch-controls.patch) adds a `KR_GLES` path to `kr_gl.c` and `kr_play.c`: `#version 300 es` shaders with `highp` precision, `glClearDepthf`, `GL_RGBA` + `GL_TEXTURE_SWIZZLE_R/B` uploads (zero CPU swizzle copy), and `GL_NEAREST` depth attachment filtering.
- **SDL3 Android launcher (`android/`)**: [OpenMagicalRacingTourActivity.java](../android/src/io/github/codalilitari/openmagicalracingtour/OpenMagicalRacingTourActivity.java) subclasses `org.libsdl.app.SDLActivity`, enables edge-to-edge immersive landscape mode (`shortEdges` cutout support + `FLAG_KEEP_SCREEN_ON`), and persists Storage Access Framework (SAF) read permissions so picking a `.chd` once from `Downloads` survives restarts without copying the disc image.

## Touch controls & gamepads

The built-in multi-touch controller (`kr_touch.c`) renders directly onto the full display framebuffer after `kr_gl_present`, keeping the controls sharp at native screen resolution and tucked near the left/right edges of ultra-wide phones (19.5:9 / 20:9) without overlapping the in-game `LAP`/`TIME` HUD or minimap:

- **Left thumbstick**: Floating/anchored proportional analog steering (also drives the game's built-in analog-to-4-way menu navigation and reverse).
- **Right cluster**: `A` (Accelerate / Confirm), `B` (Brake / Back), `X` (Use Item / Magic), `Y` (Camera / Rear View).
- **Upper shoulders**: `R HOP` (Right Trigger — hop / powerslide) and `L` (Left Trigger).
- **Top utility bar**:
  - `START` — Pause / skip intro
  - `GAS` toggles auto-acceleration. Touch braking suspends it. Gamepad takeover and input release cancel the latch.
  - `SAVE` / `LOAD` — Quick save-state / quick load-state (`states/quick.state`)
  - `DISC` — Re-open Android's file picker to point `disc.txt` at a different `.chd`
  - `HUD` — Cycle touch opacity (Normal → Dim → Minimal restore pill)
- SDL3 routes Bluetooth or USB-C gamepad input. Patches `0005` and `0007` release held touches, pending actions and auto-gas when a button is pressed or either stick or trigger reaches the takeover threshold. Combined brake input suppresses auto-gas. Tap the display to restore the overlay.
- **Desktop preview**: Pass `--touch` (or `KR_TOUCH=1`) to desktop `kr_play` to preview and click-test the touch layout on Linux/Windows/macOS.

## Building your private APK

You need:
- Your own verified **Dreamcast USA V1.001** disc image (`.gdi` or `.chd`)
- Python 3.10+, Git, JDK 17+ (`javac`, `keytool`), CMake (and Ninja recommended)
- Android SDK (`platforms/android-34`, `build-tools/34.0.0`, `ndk/27.*`)
- Unpacked [SDL 3.4.2 source](https://github.com/libsdl-org/SDL/releases) (`--sdl-src`)

```sh
python3 tools/package_android.py \
    /path/to/game.gdi \
    /path/to/omrt-android-out \
    --sdl-src /path/to/SDL3-3.4.2 \
    -j 8
```

This writes a private, locally signed `OpenMagicalRacingTour-arm64.apk` (APK Signature Scheme v2/v3) **outside any Git checkout** (`--install` also runs `adb install -r` if a device is connected).

`--keep-build` retains the verified toolkit and boot image in `.android-build-work`. Each invocation stores its compiled objects, Java classes and package intermediates in a new `run-*` subfolder so that a mode change cannot pull in old files. Choose a fresh output if the toolkit or patches change. Use `-j 1` to limit compilation to one worker on a resource-constrained host.

### Converting your disc to a single-file `.chd`

Single-file `.chd` images compress the 19-track GD-ROM (~1.2 GB) into one ~526 MB file that Android's document picker opens cleanly with zero copying.

> [!IMPORTANT]
> If your `.gdi` was built from a Redump `.cue` dump (with non-zero pregap byte offsets in column 6, such as `529200` on `track19.bin`), do **not** run bare `chdman createcd -i game.gdi` directly — `chdman` ignores column 6 and shifts Track 19 by 225 sectors. Pass `--make-chd` to `tools/package_android.py` (which strips non-zero `.gdi` byte offsets before running `chdman createcd` and `chdman verify`), or trim each track by its `.gdi` offset first.

### Installing & playing on your phone

1. Copy `OpenMagicalRacingTour-arm64.apk` and your `MagicalRacingTour.chd` to your phone (or run `adb install -r OpenMagicalRacingTour-arm64.apk`).
2. Install and launch **OpenMagicalRacingTour**.
3. On first launch, tap your `MagicalRacingTour.chd` in Android's file picker (or drop it into `Android/data/io.github.codalilitari.openmagicalracingtour/files/disc/`).
4. VMU saves (`saves/A1.bin`), quick states (`states/`), optional `options.txt` (default `--wide --scale 2`), optional Windows `textures/`, and `last-run.log` live in `Android/data/io.github.codalilitari.openmagicalracingtour/files/`.

## Validation

The [current record](validation.md) covers the updated package and controller checks. The earlier desktop and Android build results follow.

- **Tested**:
  - OpenGL ES 3.0 live renderer (`-DKR_GLES=1` on Linux Mesa OpenGL ES 3.2): 4/4 GPU vs CPU parity checks pass at `99.9896%`–`99.9964%` (`menus_options`, `adventure_start`, `response_accel`, `multiplayer_2p`), matching desktop OpenGL 3.3 Core, plus `state_roundtrip` exact match and single-file `.chd` boot + Blizzard Beach gameplay.
  - Multi-touch state machine unit tests at native Galaxy S24 Ultra `3120 × 1440` resolution (simultaneous stick + A + R HOP, deadzone, auto-GAS + B brake override, edge-triggered top-bar actions, gamepad auto-hide) and visual inspection of the composited 19.5:9 overlay over Blizzard Beach.
  - Full `arm64-v8a` cross-compilation (`libmain.so` + `libSDL3.so` with NDK r27d, 16 KB ELF segment alignment, 97/97 `SDL_*` dynamic symbols resolved, `SDL_main` + `kr_stack_switch` exported), DEX verification (`OpenMagicalRacingTourActivity`), `aapt2 dump badging`, and `apksigner verify` (v2/v3).
  - Desktop OpenGL 3.3 Core build + GPU parity regression check and repo + `katana-recomp` unit test suites.
- **Not tested yet**:
  - Live execution on physical Android hardware (such as a Samsung Galaxy S24 Ultra): Adreno 750 driver behavior, real multi-touch ergonomics, AAudio latency, and Android SAF `content://` picker on One UI.
