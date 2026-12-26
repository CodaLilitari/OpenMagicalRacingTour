# OpenMagicalRacingTour

**Walt Disney World Quest: Magical Racing Tour** (Crystal Dynamics and Eidos, 2000) came out for PlayStation, Dreamcast and Windows. This project studies all three and aims for a native PC port of the best one, the Dreamcast version. It follows [OpenDemolition](https://github.com/CodaLilitari/OpenDemolition) and [OpenMKGold](https://github.com/CodaLilitari/OpenMKGold): the game's own code, native replacements for the console's libraries, and your own disc for the data.

> [!NOTE]
> **Playable on Linux (and packageable for Android `arm64-v8a`) from your own Dreamcast US V1.001 disc.** All seven Dreamcast SDK / CRI / Audio64 library families ([`native/`](native/)) and **100% of reached Dreamcast game code** (1,425 / 1,425 reached routines + 16 runtime-entered routines in [`port/`](port/)) are ported in C and run in an SDL3/OpenGL (or OpenGL ES 3.0 on Android) window with sound, all 16 CD-DA music tracks, VMU saves, higher internal resolution, optional 16:9 widescreen and MSAA, 1 to 4 player split-screen, keyboard/gamepad bindings, multi-touch controls on Android, and an optional uncompressed Windows texture pack. All 13/13 playable tracks (10 circuits and 3 arenas) have been driven to completion on Linux; native Windows host builds, physical Android hardware runs, hardware GPU pacing, physical gamepads, and human speaker listening have not been tested yet. See [docs/play.md](docs/play.md) and [docs/android.md](docs/android.md).

## Quick start (build and play)

You need your own **Dreamcast USA V1.001** disc image (`.gdi` or `.chd`), Python 3.10+, Git, GCC or Clang, SDL3 development files, and an OpenGL 3.3+ display:

```sh
git clone --recursive https://github.com/CodaLilitari/OpenMagicalRacingTour
cd OpenMagicalRacingTour
python3 -m unittest discover -s tests

# One-command player build (writes a self-contained player folder OUTSIDE Git)
python3 tools/package_player.py /path/to/game.gdi /path/to/omrt-player --cc gcc -j 4
/path/to/omrt-player/OpenMagicalRacingTour
```

Add `--win-iso /path/to/WDWQMRT_UK.ISO` to build and enable the optional uncompressed Windows texture pack from your own Windows disc, `--wide --scale 2 --msaa 4` for 16:9 widescreen with 4× MSAA, or `--players 2` / `3` / `4` for split-screen bindings. See [docs/play.md](docs/play.md) for options, controls, and caveats.

## Screenshots

![Widescreen 16:9, internal resolution scaling, and MSAA comparison](docs/screenshots/widescreen-resolution.png)

*4:3 native (`--scale 1`) vs 16:9 widescreen (`--wide --scale 2 --msaa 4`, 1708 × 960) and internal scale sharpness on Blizzard Beach and Typhoon Lagoon.*

![2-player, 3-player, and 4-player VS split-screen racing in 4:3 and 16:9](docs/screenshots/split-screen-2p-3p-4p.png)

*2, 3, and 4 players VS split-screen on Blizzard Beach (including `/SMALL/` asset switching in 3P/4P and 16:9 widescreen 4-player split-screen).*

![Stock Dreamcast VQ vs Windows texture pack comparison on Rock 'n' Roller Coaster and Blizzard Beach](docs/screenshots/windows-textures-compare.png)

*Optional Windows texture pack built from a player's own discs via [tools/win_textures.py](tools/win_textures.py): 128 × 128 signs/bricks and uncompressed 15-bit surfaces replacing Dreamcast VQ textures.*

![Blizzard Beach playable baseline race](docs/screenshots/blizzard-beach-a1.png)

*Playable baseline run on Blizzard Beach; see [docs/baseline.md](docs/baseline.md) for full-race captures across all 13 tracks and [docs/saves.md](docs/saves.md) for VMU save verification.*

## Why the Dreamcast version

| | PlayStation | Dreamcast | Windows |
| --- | --- | --- | --- |
| Made by | Crystal Dynamics | Prolific Publishing | LTI Gray Matter |
| Character models | The original ones | Up to several times the polygons | The same as Dreamcast |
| Track textures | Mostly 16 colours, some at a quarter of the size | VQ-compressed, with mipmaps | Uncompressed (and higher-res on select tracks) |
| Players on one screen | 2 | 4 | Not checked |
| Tools we already have | [psyq-recomp](https://github.com/CodaLilitari/psyq-recomp) | [katana-recomp](https://github.com/CodaLilitari/katana-recomp), playable | Optional texture pack via [tools/win_textures.py](tools/win_textures.py) |

The [findings](docs/findings.md) have the numbers across all three discs.

## What is here

- The [recomp.board manifest](.recomp.json) identifies the Dreamcast disc and records the status of both builds.
- [docs/play.md](docs/play.md): player guide — one-command packaging, widescreen/resolution/MSAA, controls, 2–4 player split-screen, and optional Windows textures
- [docs/android.md](docs/android.md): Android (`arm64-v8a`) OpenGL ES 3.0 port, multi-touch controls, `.chd` setup, and one-command APK build ([tools/package_android.py](tools/package_android.py), [`android/`](android/))
- [docs/baseline.md](docs/baseline.md): full playable baseline verification across all 13/13 tracks and Adventure Mode
- [docs/sound.md](docs/sound.md) & [docs/saves.md](docs/saves.md): CD-DA + sound driver model (`0001`–`0003`) and Dreamcast VMU save verification
- [docs/reference-cases.md](docs/reference-cases.md): deterministic scripted reference cases (`tools/check_cases.py`)
- [docs/findings.md](docs/findings.md): the three discs, how their art compares, what is known about the code, and the file formats
- [docs/formats.md](docs/formats.md): binary specifications for archives, levels, animations, splines, signals, textures, and sound formats
- [docs/symbols.md](docs/symbols.md): evidence-backed symbol tables (`symbols/`) for Dreamcast, PlayStation, and Windows
- [docs/port.md](docs/port.md): C port of 100% of reached Dreamcast game code (`port/`, 1,439 routines verified against original)
- [docs/native-libraries.md](docs/native-libraries.md): clean-room native replacements for all 7 Dreamcast SDK / CRI / Audio64 libraries (`native/`)
- [docs/library-boundary.md](docs/library-boundary.md): Dreamcast `1ST_READ.BIN` library boundary tables, runtime profile, hardware accesses, callbacks, and native replacement plan
- [docs/handoff.md](docs/handoff.md): where the work stands, test receipts, and open decisions
- [bindings/](bindings/): tested 1P, 2P, 3P, and 4P keyboard + gamepad profiles for `kr_play`
- [tools/package_player.py](tools/package_player.py): one-command player builder and self-contained folder packager
- [tools/win_textures.py](tools/win_textures.py): read-only optional Windows texture pack builder for `kr_play --textures`
- [tools/build_dc.py](tools/build_dc.py): developer build script (`kr_headless` and `kr_play`)
- [tools/mrt.py](tools/mrt.py): identifies your files, unpacks the archives, and lists levels, textures, and sound files
- [tools/profile_boundary.py](tools/profile_boundary.py): runs the scripted Dreamcast boundary profile scenarios and merges the runtime table
- [data/known-files.json](data/known-files.json): sizes and hashes of the discs that were studied
- [patches/katana-recomp](patches/katana-recomp): what the toolkit needs for this game

## No game files

This repository has no game data, no code from the game or its SDK, no texture packs, and no recompiler output. You need your own disc. Please do not upload game files to issues or pull requests.

## Credits

- **Andrei Kiralv**: project lead
- **Red** (Claude, by Anthropic): survey of the three discs, file readers, toolkit changes and first boot
- **Vespera** (Antigravity, Google DeepMind): full 13-track playable baseline, sound/save verification, scripted reference cases, library boundary, native Dreamcast libraries, C port of reached game code, symbols/formats, and player packaging
- [ravenDS/WDWRacing-tools](https://github.com/ravenDS/WDWRacing-tools) and [kryzalt/WDW-Overdrive](https://github.com/kryzalt/WDW-Overdrive): earlier work on this game. None of their code is used here.

## Licence

Apache License 2.0 with an [attribution addendum](LICENSE-ADDENDUM.md). See [NOTICE](NOTICE).

This project is not affiliated with or endorsed by Disney, Crystal Dynamics, Eidos, Square Enix or Sega. All trademarks belong to their owners.
