# v0.3.0 release contents

[Download the release](https://github.com/CodaLilitari/OpenMagicalRacingTour/releases/tag/v0.3.0) and the accompanying `OpenMagicalRacingTour-v0.3.0-SHA256SUMS.txt`. Check the ZIP you chose before extracting. On Windows use `Get-FileHash -Algorithm SHA256 .\OpenMagicalRacingTour-v0.3.0-windows-x64-full.zip` and compare the 64 hexadecimal characters with its line in the text file. Linux users can use `sha256sum`. The Windows launcher is unsigned.

| Download | Contents |
| --- | --- |
| `OpenMagicalRacingTour-v0.3.0-windows-x64-full.zip` | Windows x64 offline setup with `Setup.exe`, a local Python runtime, the source bundle and a compact compiler archive. Start with the [player guide](play.md). |
| `OpenMagicalRacingTour-v0.3.0-source.zip` | Source for the player, native libraries, setup, tools, tests and the pinned, prepatched toolkit build files. Use Python 3.10+ and your own build environment. |
| `OpenMagicalRacingTour-v0.3.0-replays.zip` | Fifteen input recordings and reference reports for [replay comparisons](replays.md). |

**New in v0.3.0** · The [16:9 view](play.md#widescreen-and-classic-presentation) uses [new camera code](../cleanroom/README.md) to show more of each course. Local tools can ask [what the camera leaves out](replays.md#local-mcp-tools). The [HD recipes](hd-packs.md), the [Movie Room](hd-packs.md#movie-room) and the opt-in [updates](updates.md) are as in v0.2.0. Installation and local imports work offline with Windows Full. The separate [restoration command](sound.md#build-a-restored-bank) requires additional Python packages. No models, model weights or prepared audio banks are included.

The player and its data are created on your computer from your own Dreamcast image, and so is the game's code in it. Each release bundle excludes game executables, recompiler output, disc images, sound, converted textures, memory cards and Android packages. The bundled guides link to the tagged game screenshots and toolkit input notes on GitHub. Those links are the only documentation changes from the tagged project. The included launcher previews use fictional paths and a procedurally drawn theme. The separate [PC lab](https://github.com/CodaLilitari/wdwracing-recomp) has its own release.

## Source provenance

The source bundle uses the v0.3.0 project tree and [katana-recomp at `32898f6`](https://github.com/CodaLilitari/katana-recomp/tree/32898f6d86a27077add62aa07f313b76f545db6a) with patches 0001 through 0013 applied. Its toolkit subset includes `runtime/`, `recomp/`, `tools/`, `third_party/` and notices. GitHub’s automatic source archive lacks these files. For an editable toolkit use a recursive clone. Keep experiments in a separate copy.

The release receipt `omrt-source.json` lists the commit, patch digests and paths and SHA-256 values of the project and toolkit files. Setup validates the toolkit and the embedded compiler archive before use. Keep the extracted setup and your private player in separate folders. The Tk setup in the source release can use [pinned portable downloads](../tools/portable.py) or an installed compiler.

### Make the files of a release

[tools/package_release.py](../tools/package_release.py) makes all of them from a clean checkout. The same input gives the same files, byte for byte. Without the options it makes the source bundle alone.

```sh
python3 -B tools/package_release.py OUT --date 2026-12-29 --setup-exe Setup.exe \
    --windows-parts OpenMagicalRacingTour-v0.3.0-windows-x64-full.zip --replays FOLDER
```

`Setup.exe` comes from the next step. The Python runtime and the compiler archive are taken from an earlier Windows Full ZIP and have to match [the inputs below](#offline-tool-inputs). For `FOLDER`, copy only `README.md`, `recordings/` and `reports/` from the replay set. The script adds the licence files and `NOTICE` itself.

### Rebuild the window

From a recursive clone or the extracted source on Windows x64, run the following in PowerShell with .NET Framework 4.8 installed. Use a new folder outside Git.

```powershell
python -B tools\build_launcher.py D:\Build\TourWindow --previews
```

The [build script](../tools/build_launcher.py) compiles [the drawing code](../launcher/Artwork.cs), [window](../launcher/Launcher.cs) and [preview tool](../launcher/Preview.cs) with the Framework compiler. It constructs a multiresolution icon from the drawing code and uses the application manifest for DPI scaling and normal user privileges. Preview images use synthetic inputs. Only the launcher entry point goes into `Setup.exe`. The executable expects the Windows Full directory layout. Compiler timestamps can differ across builds.

### Offline tool inputs

The full package uses the x64 UCRT tools in [LLVM-MinGW 20261215](https://github.com/mstorsjo/llvm-mingw/releases/tag/20261215), the MinGW development archive from [SDL 3.4.2](https://github.com/libsdl-org/SDL/releases/tag/release-3.4.2) and the Win64 decoder from [FLAC 1.5.0](https://github.com/xiph/flac/releases/tag/1.5.0). [The download definitions](../tools/portable.py) identify the complete upstream archives by exact filename, length and SHA-256.

The nested `windows-x64.zip` is a selection of Clang and LLD executables and support libraries, C headers, x86-64 runtime and import libraries, the SDL3 headers, import library and DLL, and `libFLAC.dll`. It omits the other target architectures, general shell utilities and the redundant GCC stdarg header. Its SHA-256 is `ceb298f9f9b4a307624887e24e43e8eff9c119c6addd71fddd4308738b69c448`. Tool notices are in `sdk/notices` and the individual component directories inside that archive. Additional notices come from [MinGW-w64](https://github.com/mingw-w64/mingw-w64/tree/6bbf64ca2c67b4571e8bd46024f6cdfe2f9c4875).

The interpreter comes from [Astral’s 20261215 build](https://github.com/astral-sh/python-build-standalone/releases/tag/20261215), `cpython-3.13.18+20261215-x86_64-pc-windows-msvc-install_only_stripped.tar.gz`, SHA-256 `8eeb270d51cc9cd544cb6c314719f170b251859b61016ec7915494d016ef5932`. The package includes the interpreter, runtime DLLs, standard library and Tk. It omits package management, test and development components. A local `python313._pth` selects the packaged library and project tools. See `python/LICENSE.txt` and `python/licenses`.

For attribution and distribution terms see [NOTICE](../NOTICE), [LICENSE](../LICENSE), [the addendum](../LICENSE-ADDENDUM.md), the corresponding files in `katana-recomp` and each third-party component’s own notices.
