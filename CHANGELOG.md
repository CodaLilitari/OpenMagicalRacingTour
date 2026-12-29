# Changes

## v0.3.0 · Widescreen on all 13 courses

### Play

- **Wider views for one to four players.** The game leaves out what its 4:3 camera cannot see, so walls, the edge of the road, other karts and parts of the night sky were missing at the far left and right. [New camera code](cleanroom/README.md) knows how wide the picture is, for one to four players. Online it is on only if everybody uses 16:9. 4:3 keeps the original view. One [small gap in the Pirates sky](docs/validation.md#v030) appears in both views.
- Save files work as before. Quick states from older versions do not fit, so finish the race first.
- Upgrade into a fresh folder, as described in the [player guide](docs/play.md).

### Local tools

- `race_sight` says what the camera leaves out and why.
- The [MCP server](docs/replays.md#local-mcp-tools) can run the player in 16:9, at 2× resolution and with multisampling: `--wide`, `--scale 2`, `--msaa`.
- `tools/replay.py --renew` makes the [recordings](docs/replays.md) strict on your own graphics driver.

### Build

- The game's code comes from your own disc, as before. The folder `port/` is gone. New C for the game itself is written in a [clean room](cleanroom/README.md), by an author who has never seen the original. What the camera sees is the first part.
- The repository was rebuilt at the same address. Start from a fresh recursive clone. Pushing from an earlier checkout can bring back retired files.
- Headless builds from the source ZIP now use the bundled toolkit metadata. You can run `tools/build_dc.py` without a Git checkout.
- The [tracker](.recomp.json) describes the current [static recompilation](docs/port.md) and separates the required Dreamcast disc from optional UK PC inputs.
- Linux builds need SDL 3.4 or newer. The guides now say so.
- [tools/package_release.py](docs/release.md#make-the-files-of-a-release) makes the files of a release, and CI builds the Windows setup window.
- Toolkit patch `0012` tells a game how wide the picture is and lets a local tool ask it a question. Patch `0013` lets native code change a number in the game's code.
- Vespera and Coda made the [Android version](docs/android.md) together. The credits now say so.

## v0.2.0 · Local HD packs and optional updates

### Play

- [HD Packs](docs/hd-packs.md) builds 5,987 replacements from your Dreamcast disc. Add the UK PC release for 334 higher-detail sources. Every selected image goes through a 2× local filter. The recipe ships with the launcher and source.
- **HD movies** scales all seven videos in the player from decoded picture data, including the five language versions of the intro. No converted video files are needed.
- [Movie Room](docs/hd-packs.md#movie-room) opens all seven films and an eighth intro stored as `VINTRO.BAK` on the Dreamcast disc. Pause and flip between native and HD without running the game.
- [Updates](docs/updates.md) starts off. Check once, check when Setup opens, or automatically download verified releases to a new folder. Only the user can open a downloaded Setup.
- **Clear** smooths diagonal edges and improves small details in the final picture. It works with the original and PC artwork, including split screen. **Original** keeps the previous presentation.
- **HD** plays the entire mix at 48 kHz in stereo. Use only the Dreamcast disc or import the UK ISO for 237 matching effects and 21 higher-rate English lines. Change picture, artwork and sound independently in Settings. **Original** is the default for picture and sound.
- [Build a Restored bank](docs/sound.md#build-a-restored-bank) locally to prepare each supported effect and voice at 48 kHz. High-frequency extension is optional and uses your own local model. No recordings, weights or game data are included.
- Fixed a streaming fault that could repeat the first second and a half of speech or music. This fix also applies to Original.
- The player reads disc music ahead during play to reduce interruptions on busy drives. This works with installed tracks and GDI files.
- Upgrade from the previous player’s tracks/disc.toc in a fresh folder. You can copy VMU cards explicitly. Quick states stay with the build that made them.

### Verify

- [Replays and local MCP tools](docs/replays.md) can inspect the filtered picture, compare race observations and measure output rate, activity, peak level and source matches without opening a sound device.
- The source and Windows bundles include the toolkit at `32898f6` with eleven project patches. See the [validation record](docs/validation.md) for the replay, mixer and graphics checks.

## v0.1.0 · 26 December 2026

### Play

- [Windows Full](docs/release.md) includes an offline x64 setup window with drag and drop, settings, extraction, verification and remembered installations. Bring a Dreamcast US V1.001 CHD or GDI and its tracks. Source users can also use the Tk window or the command line.
- Add the UK Windows ISO or its original `LEVEL.PKR` to try **Best detail** with 334 larger matches, or **Full PC** with 3,629 replacements. Restore Dreamcast textures or add a pack later without rebuilding the player.
- The optional practice coach shows checkpoint deltas on circuits and points toward remaining pickups in arenas. It only reads the solo race state. The new widescreen background extension fills uncovered sky at the edges of several courses.
- The Windows player supports local VMU saves, controller and keyboard play, and extracted audio tracks. The fixes cover gameplay audio after movies, input handoff, portable paths and playback from a moved install. Keep an existing save folder when you upgrade.

### Build and check

- The [source bundle](docs/release.md) includes the pinned toolkit build files with ten project patches. A recursive clone remains the development route.
- [Controller recordings and comparisons](docs/replays.md) cover ten circuits, three arenas and two Adventure finishes. Local MCP tools allow frame stepping, state checks, reset and optional images.
- The [validation record](docs/validation.md) separates measured behavior from physical hardware and listening tests still to do. [The tracker manifest](.recomp.json) describes the Dreamcast project. The [Windows recompilation lab](https://github.com/CodaLilitari/wdwracing-recomp) has its own manifest and release.

See [project history](docs/handoff.md) and [credits](NOTICE) for Red’s and Vespera’s work on the original port. No game assets or game-derived executable are included in the player downloads.
