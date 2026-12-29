# How the player is built

[Windows setup and Linux builds](play.md) · [Release files](release.md) · [Test results](validation.md#v030)

OpenMagicalRacingTour is a **static recompilation** of the US V1.001 Dreamcast game. If an older listing brought you here under “source port”, the build changed in v0.3.0. Use a fresh clone or a current [release](https://github.com/CodaLilitari/OpenMagicalRacingTour/releases/latest).

Setup checks the 19 tracks, extracts the original program and uses [katana-recomp](https://github.com/CodaLilitari/katana-recomp) to compile it for your computer. The project supplies [native libraries](native-libraries.md) and [camera routines](../cleanroom/README.md) for the wider view. The resulting player, generated code and disc contents stay on your machine.

| Build with [build_dc.py](../tools/build_dc.py) | Dreamcast libraries | Camera visibility |
| --- | --- | --- |
| Default | Project replacements | Project camera |
| `--no-cleanroom` | Project replacements | Recompiled from disc |
| `--baseline` | Recompiled from disc | Recompiled from disc |

The optional [UK PC artwork and sound](hd-packs.md) work alongside the Dreamcast game. The Windows version of this player still needs your Dreamcast disc. The [PC research project](https://github.com/CodaLilitari/wdwracing-recomp) studies the UK Windows executable separately.

Windows and Linux have been tested with the [race recordings](replays.md). The [Android build guide](android.md) covers creating a private ARM64 package. Gameplay on a phone still needs testing.
