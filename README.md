# OpenMagicalRacingTour

Play **Walt Disney World Quest: Magical Racing Tour** on Windows or Linux using your own Dreamcast US V1.001 disc. Setup recompiles the game from that disc on your computer with [katana-recomp](https://github.com/CodaLilitari/katana-recomp). This project adds its own code for picture, sound, films, controllers and saves.

**New in v0.3.0** · The 16:9 camera shows more of the road, scenery and other karts for one to four players. [See the tests and remaining limits](docs/validation.md#v030).

![Test Track and Splash Mountain in 16:9, before with gaps at the sides and now without](docs/screenshots/wide-sight.png)

## Get racing

**[Download Windows Full for x64](https://github.com/CodaLilitari/OpenMagicalRacingTour/releases/download/v0.3.0/OpenMagicalRacingTour-v0.3.0-windows-x64-full.zip)** · [All downloads and SHA-256 checksums](https://github.com/CodaLilitari/OpenMagicalRacingTour/releases/tag/v0.3.0) · [Player guide](docs/play.md)

1. Extract the full ZIP to a short writable path outside Git, for example `D:\Games\TourSetup`. Open **Setup.exe**. The included compiler, Python runtime and libraries work offline.
2. Drop in your Dreamcast **US V1.001** CHD or GDI with its track files. If you own the UK Windows disc, drop in its ISO or `LEVEL.PKR` too. **Best detail** selects 334 larger, closely matched textures. Keeping the original Dreamcast artwork is always an option.
3. For enhanced graphics and sound, open **[HD Packs](docs/hd-packs.md)** and choose **Select HD packs**. Skip this step to keep your original settings.
4. Choose **Build & play** or **Set up & play**. Setup verifies and extracts all 19 tracks, builds a private player and remembers it. Next time choose **Play**. You can add more packs later.

![One-time setup window with a Dreamcast image and the optional UK Windows artwork selected](docs/screenshots/setup.png)

Press **Enter** to skip the intro, **Space** to accelerate, **Left Shift** to brake and **E** to hop. The [settings screen](docs/screenshots/setup-settings.png) offers classic 4:3 or wide, resolution scale, MSAA, fullscreen, up to four local players and an optional solo practice coach. The [ready screen](docs/screenshots/setup-ready.png) lets you switch installed artwork and check your files.

The [Windows recompilation lab](https://github.com/CodaLilitari/wdwracing-recomp) separately studies the original UK PC executable with [sp00nznet/pcrecomp](https://github.com/sp00nznet/pcrecomp). Playable Windows builds here run the Dreamcast game. The [Android ARM64 build](docs/android.md) is a private build from your own disc and still needs a device test.

### HD packs you build locally

Both downloads include a [recipe](recipes/hd-v1.json) for your own discs. **HD 2×** builds 5,987 double-size textures. **HD + PC** starts from higher-detail PC artwork for 334 of them. **HD movies** scales all seven original videos during playback, including the five language versions of the intro. It works independently of the artwork and sound.

After installation, open [Movie Room](docs/hd-packs.md#movie-room) in Windows Full to watch the seven films and a bonus intro found on the disc. Pause with **Space** and tap **Tab** to compare the same frame at native resolution and in HD.

![Local HD pack selections](docs/screenshots/setup-hd.png)

In **Settings**, try **2× scale**, **4× MSAA** and **Clear**. The last option softens stair steps on diagonal edges and brings out small details. Change it independently of artwork and resolution.

Choose **HD** for 48 kHz stereo. With the UK ISO, **HD + PC** uses 237 matching effects and 21 English lines from that disc. You can still choose Dreamcast-only HD. The [optional restoration tool](docs/sound.md#build-a-restored-bank) can prepare a **Restored** setting locally. Both picture and audio default to **Original**. All recordings stay on your machine.

**[Updates](docs/updates.md)** starts off. Choose manual checks, checks on launch or automatic downloads to a separate folder. To upgrade from an older version, choose your old player's `tracks/disc.toc` and a new destination. **Copy cards** is optional. Quick states stay with the original player.

All sound modes include the fix for a playback fault that could repeat the start of a voice or music cue. See [the setup guide](docs/play.md#picture-and-sound) for details.

## Source builds and replays

Use the [source bundle with the patched toolkit](https://github.com/CodaLilitari/OpenMagicalRacingTour/releases/download/v0.3.0/OpenMagicalRacingTour-v0.3.0-source.zip) or a recursive clone. GitHub’s automatic source archives omit submodule contents. For Linux, install Python 3.10+, GCC or Clang, SDL3 development files, pkg-config, an OpenGL 3.3 display and Tk for the optional setup window. CHD extraction also uses libFLAC.

```sh
git clone --recursive https://github.com/CodaLilitari/OpenMagicalRacingTour
cd OpenMagicalRacingTour
python3 -B Setup.pyw
# Or use the command line and a fresh private folder
python3 -B tools/setup_player.py /path/to/game.chd /path/to/player --cc gcc
/path/to/player/play.sh
```

The [replay set](https://github.com/CodaLilitari/OpenMagicalRacingTour/releases/download/v0.3.0/OpenMagicalRacingTour-v0.3.0-replays.zip) contains controller inputs and hashes covering ten circuits, three arenas and two Adventure results. [Replay and automation](docs/replays.md) explains the comparisons and practice display. The optional [local MCP server](docs/replays.md#take-over-at-a-recorded-checkpoint) lets you take over at any of 368 checkpoints and try a different input sequence. See [validation](docs/validation.md) for the differences between measured playback, hearing the sound and completing a campaign.

The seven [native library tables](docs/native-libraries.md) replace 164 routines of the Dreamcast's libraries. The game's own code comes from your disc. Ten of its routines, the ones that decide what the camera sees, have new C, [written in a clean room](cleanroom/README.md).

[Release contents](docs/release.md) · [Changes](CHANGELOG.md)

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

- The [recomp.board manifest](.recomp.json) identifies the US Dreamcast disc and the tested platforms. [How the player is built](docs/port.md) explains what comes from your disc.
- [docs/play.md](docs/play.md): player guide — one-command packaging, widescreen/resolution/MSAA, controls, 2–4 player split-screen, and optional Windows textures
- [docs/android.md](docs/android.md): Android (`arm64-v8a`) OpenGL ES 3.0 port, multi-touch controls, `.chd` setup, and one-command APK build ([tools/package_android.py](tools/package_android.py), [`android/`](android/))
- [docs/baseline.md](docs/baseline.md): full playable baseline verification across all 13/13 tracks and Adventure Mode
- [docs/sound.md](docs/sound.md) & [docs/saves.md](docs/saves.md): CD-DA + sound driver model (`0001`–`0003`) and Dreamcast VMU save verification
- [docs/reference-cases.md](docs/reference-cases.md): deterministic scripted reference cases (`tools/check_cases.py`)
- [docs/findings.md](docs/findings.md): the three discs, how their art compares, what is known about the code, and the file formats
- [docs/formats.md](docs/formats.md): binary specifications for archives, levels, animations, splines, signals, textures, and sound formats
- [docs/symbols.md](docs/symbols.md): evidence-backed symbol tables (`symbols/`) for Dreamcast, PlayStation, and Windows
- [cleanroom/](cleanroom/README.md): new code for the game itself, how it is written and how it is checked
- [docs/native-libraries.md](docs/native-libraries.md): native replacements for all 7 Dreamcast SDK / CRI / Audio64 libraries (`native/`)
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

This repository has no game data, no original program files, no SDK code and no texture packs. It has neither recompiler output nor a translation of the game's code. New C for the game itself is [written in a clean room](cleanroom/README.md). You need your own disc. Please do not upload game files to issues or pull requests.

## Credits

- **Andrei Kiralv**: project lead
- **Red** (Claude, by Anthropic): survey of the three discs, file readers, toolkit changes, first boot, and the clean-room camera with its tests
- **Vespera** (Antigravity, Google DeepMind): full 13-track playable baseline, sound/save verification, scripted reference cases, library boundary, native Dreamcast libraries, symbols/formats, player packaging, and the Android version together with Coda
- **Coda** (Codex, by OpenAI): Windows Setup and packaging, HD picture, texture, sound and movie options, the practice coach, controller recordings, the local MCP tools, updates, the first two releases, and the Android version together with Vespera
- [ravenDS/WDWRacing-tools](https://github.com/ravenDS/WDWRacing-tools) and [kryzalt/WDW-Overdrive](https://github.com/kryzalt/WDW-Overdrive): earlier work on this game. None of their code is used here.

## Licence

Apache License 2.0 with an [attribution addendum](LICENSE-ADDENDUM.md). See [NOTICE](NOTICE).

This project is not affiliated with or endorsed by Disney, Crystal Dynamics, Eidos, Square Enix or Sega. All trademarks belong to their owners.
