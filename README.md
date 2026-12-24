# OpenMagicalRacingTour

**Walt Disney World Quest: Magical Racing Tour** (Crystal Dynamics and Eidos, 2000) came out for PlayStation, Dreamcast and Windows. This project studies all three and aims for a native PC port of the best one, the Dreamcast version. It follows [OpenDemolition](https://github.com/CodaLilitari/OpenDemolition) and [OpenMKGold](https://github.com/CodaLilitari/OpenMKGold): the game's own code, native replacements for the console's libraries, and your own disc for the data.

> [!NOTE]
> **There is nothing to play yet.** As of 23 December 2026 the recompiled Dreamcast program boots, plays its films, answers the controller in the menus and runs its demo races, without a window or sound output. A race under the player's control has not been tested.

![The title screen, Main Street, and demo races on Dinosaur and Space Mountain](docs/screenshots/first-run.png)

*The recompiled Dreamcast version running on Linux on 23 December 2026, drawn by katana-recomp's preview renderer.*

## Why the Dreamcast version

| | PlayStation | Dreamcast | Windows |
| --- | --- | --- | --- |
| Made by | Crystal Dynamics | Prolific Publishing | LTI Gray Matter |
| Character models | The original ones | Up to several times the polygons | The same as Dreamcast |
| Track textures | Mostly 16 colours, some at a quarter of the size | VQ-compressed, with mipmaps | Uncompressed, slightly cleaner |
| Players on one screen | 2 | 4 | Not checked |
| Tools we already have | [psyq-recomp](https://github.com/CodaLilitari/psyq-recomp) | [katana-recomp](https://github.com/CodaLilitari/katana-recomp), and it boots | None in this family |

Windows textures could later become an optional pack made from a player's own Windows disc. The [findings](docs/findings.md) have the numbers.

## What is here

- [docs/findings.md](docs/findings.md): the three discs, how their art compares, what is known about the code, and the file formats
- [docs/formats.md](docs/formats.md): binary specifications for archives, levels, animations, splines, signals, textures, and sound formats
- [docs/symbols.md](docs/symbols.md): evidence-backed symbol tables (`symbols/`) for Dreamcast, PlayStation, and Windows
- [docs/library-boundary.md](docs/library-boundary.md): Dreamcast `1ST_READ.BIN` library boundary tables, runtime profile, hardware accesses, callbacks, and native replacement plan
- [docs/handoff.md](docs/handoff.md): where the work stands, the plan, and what to do next
- [tools/mrt.py](tools/mrt.py): identifies your files, unpacks the archives, and lists levels, textures, and sound files
- [tools/build_dc.py](tools/build_dc.py): builds the recompiled Dreamcast program from your own disc image
- [tools/profile_boundary.py](tools/profile_boundary.py): runs the scripted Dreamcast boundary profile scenarios and merges the runtime table
- [data/known-files.json](data/known-files.json): sizes and hashes of the discs that were studied
- [patches/katana-recomp](patches/katana-recomp): what the toolkit needs for this game

```
git clone --recursive https://github.com/CodaLilitari/OpenMagicalRacingTour
cd OpenMagicalRacingTour
python -m unittest discover -s tests
python tools/build_dc.py path/to/game.gdi path/to/a/work/folder
```

The build needs Python 3.10 or newer, Git, and GCC or Clang. It has only been run on Linux.

## No game files

This repository has no game data, no code from the game or its SDK, and no recompiler output. You need your own disc. Please do not upload game files to issues or pull requests.

## Credits

- **Andrei Kiralv**: project lead
- **Red** (Claude, by Anthropic): survey of the three discs, file readers, toolkit changes and first boot
- [ravenDS/WDWRacing-tools](https://github.com/ravenDS/WDWRacing-tools) and [kryzalt/WDW-Overdrive](https://github.com/kryzalt/WDW-Overdrive): earlier work on this game. None of their code is used here.

## Licence

Apache License 2.0 with an [attribution addendum](LICENSE-ADDENDUM.md). See [NOTICE](NOTICE).

This project is not affiliated with or endorsed by Disney, Crystal Dynamics, Eidos, Square Enix or Sega. All trademarks belong to their owners.
