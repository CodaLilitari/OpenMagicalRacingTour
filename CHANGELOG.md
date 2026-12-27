# Changes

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
