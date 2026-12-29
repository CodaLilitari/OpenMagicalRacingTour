# Practice, replays and local control

## In the game

Enable **Practice coach** in Setup → Settings, then start with **Play** or the installed `play.bat` or `play.sh`. The default is off. In a solo circuit the display follows lap progress and compares times at sixteenth-lap checkpoints. In a collection arena it counts pickups and points toward the nearest remaining one. The arrow shows direction in the kart’s local frame. It cannot tell you whether a wall or a shortcut lies in the way.

The [coach](../native/mrt_coach.h) reads bounded views of the US V1.001 game data. It draws a separate HUD and keeps its own history. It has no control over steering, physics, progress flags or the VMU. It stays out of demos, classic mode, online and split-screen play. Use `OMRT_COACH=1` to enable it in a direct player launch.

## Run a recording

Download the [v0.3.0 replay ZIP](https://github.com/CodaLilitari/OpenMagicalRacingTour/releases/download/v0.3.0/OpenMagicalRacingTour-v0.3.0-replays.zip) and extract it outside Git. It contains 15 JSON recordings, a reference report and explanations. You need a player made from your own Dreamcast US V1.001 image. The recordings contain controller inputs, counters and expected digests. They carry no game files, frames, savestates, recorded sound or memory cards.

From the Windows Full setup directory use PowerShell, adjusting the three paths. Use a new name for each report. Start with one course.

```powershell
$player = 'D:\Games\MagicalRacing-v0.3.0'
$cases = 'D:\Games\OpenMagicalRacingTour-v0.3.0-replays'
$work = 'D:\Games\TourChecks'
.\python\python.exe -B tools\replay.py "$player\OpenMagicalRacingTour.exe" "$player\tracks" "$cases\recordings\blizz01.json" --scratch "$work\temp" --report "$work\blizzard.json" --timing-only --compare "$cases\reports\stock.json"
```

This compares the whole race, the render counts and the saves, and allows other pictures. Use `"$cases\recordings"` in place of the single file to run the full set. Linux users can run `python3 -B tools/replay.py` with a native player and equivalent paths. An original CHD or GDI works in place of the extracted tracks. The hidden OpenGL window needs a display and a graphics driver. The player runs unthrottled with audio output disabled. The driver provides private temporary space and a new card only to cases that require one.

### Inspect the final picture and audio

`--clear-picture` captures the filtered game picture at the window size. Leave it off for raw reference frames. Different dimensions or changed pixels are expected. To require the same controls, timing, race observations and card outcomes, compare to an earlier successful stock report.

```powershell
.\python\python.exe -B tools\replay.py "$player\OpenMagicalRacingTour.exe" "$player\tracks" "$cases\recordings\blizz01.json" --scratch "$work\temp" --compare "$cases\reports\stock.json" --timing-only --scale 2 --msaa 4 --clear-picture --sound-pack "$player\sound.omra" --report "$work\hd.json"
```

`--sound-check` measures the 44.1 kHz mix. `--hd-sound` tests the 48 kHz output path. `--sound-pack FILE` also selects HD and requires an observed bank match. All three keep the sound device closed. The report records stereo frames, individual channel samples at or above 64 in magnitude, samples at either digital rail, peak magnitude, matching bank starts and matched stream pages. A zero page count can simply mean the recording did not exercise a matching stream.

### Compare two presentations

A strict run compares pictures to the pixel, and those depend on the graphics driver. The hashes in the pack come from Mesa's software renderer. So make your own set first. The second command is then your reference, and the third compares another presentation with it.

```powershell
.\python\python.exe -B tools\replay.py "$player\OpenMagicalRacingTour.exe" "$player\tracks" "$cases\recordings" --scratch "$work\temp" --renew "$work\mine"
.\python\python.exe -B tools\replay.py "$player\OpenMagicalRacingTour.exe" "$player\tracks" "$work\mine" --scratch "$work\temp" --report "$work\stock.json"
.\python\python.exe -B tools\replay.py "$player\OpenMagicalRacingTour.exe" "$player\tracks" "$work\mine" --scratch "$work\temp" --report "$work\detail.json" --compare "$work\stock.json" --timing-only --coach --textures "$player\textures"
```

Use the folder recorded for the selected profile in `omrt-player.json`. For example, if you added Best detail after initial setup, use `textures-detail`. The controlled player ignores the normal settings file. Give resolution, MSAA, wide mode and artwork explicitly.

To repeat the Dreamcast HD comparison after adding that pack to a player, use the following command. If you built the player with HD from the start, the directory can be `textures` instead of `textures-hd`. To inspect the opening films from boot, start a fresh local control session with `--hd-movies --allow-images` and use `race_step` and `race_screen` before skipping the logos.

```powershell
.\python\python.exe -B tools\replay.py "$player\OpenMagicalRacingTour.exe" "$player\tracks" "$work\mine" --scratch "$work\temp" --report "$work\hd-dc.json" --compare "$work\stock.json" --timing-only --hd-movies --textures "$player\textures-hd" --sound-pack "$player\sound.omra"
```

- A **strict** run uses 640 × 480, no MSAA and stock artwork by default. It compares the hash of each sampled PPM, the frame and draw counters, the requested level, the render totals and the complete cards from the two Adventure runs. Driver or renderer differences can change the pictures. A visual mismatch returns a nonzero exit even if the race finished.
- **`--timing-only`** still records changed pictures. It allows them while retaining the input, counter, course, card and pack-read checks. **`--compare`** requires an earlier passing strict report and matches each route hash, active sample count and digest of live race observations. Use `reports/stock.json` with the recordings from the release for a known reference when the local graphics driver draws differently. Never substitute a relaxed result for a strict reference.
- **`--keep-frames`** saves all sampled PPMs under a private external path. Keep them off Git. The reports list frame numbers and SHA-256 hashes.
- **`--renew FOLDER`** plays the same buttons and writes the recordings again, with this player's own pictures, counters and cards. With the result, strict runs work on your graphics driver too.

Use the strict reference from the same release.

- **Pictures.** The hashes in this pack were made on Linux with Mesa 25.2.8 and its software renderer, llvmpipe. Anyone can install that. Set `LIBGL_ALWAYS_SOFTWARE=1` for a strict run there. With a graphics card use `--timing-only --compare`, or a set of your own.
- **16:9.** A recording needs the sight that it was made with, because [what is in sight changes a race a little](play.md#widescreen-and-classic-presentation). The replay tool and `race_checkpoint` therefore always ask for the original sight (`OMRT_SIGHT=original`). With `--wide` you see the old gaps at the sides.
- **Buttons.** Fourteen recordings have the same buttons as in v0.2.0 and give the same race. The second-place Adventure was [driven again](validation.md#recordings) and ends at 4:10.5. The winning run remains at 4:02.5. Both start with a fresh, temporary card.

| Report | Picture | Sound |
| --- | --- | --- |
| `stock.json` | Strict, original | Original |

The release covers all ten three-lap time trials, all three 30/30 arenas, a second-place Adventure save and a first-place save on Big Thunder Mountain Railroad. See [the results](validation.md) for timing, coverage and outstanding hardware checks.

## Local MCP tools

[tools/mrt_mcp.py](../tools/mrt_mcp.py) serves one local client over standard input and output using the [MCP lifecycle](https://modelcontextprotocol.io/specification/2025-11-25/basic/lifecycle) and [tool calls](https://modelcontextprotocol.io/specification/2025-11-25/server/tools). A client can start the following process with absolute paths. Substitute your own folders.

```powershell
.\python\python.exe -B tools\mrt_mcp.py --player D:\Games\MagicalRacing-v0.3.0\OpenMagicalRacingTour.exe --disc D:\Games\MagicalRacing-v0.3.0\tracks --scratch D:\Games\TourChecks\temp
```

| Tool | Effect |
| --- | --- |
| `race_state` | Read frame number, render count and current player-one observations. The first query starts a fresh offline session. |
| `race_step` | Advance 1 to 7,200 frames holding optional `p1` and `p2` buttons. Omitted pads release all buttons. |
| `race_sequence` | Validate and play up to 128 consecutive input steps and 7,200 frames total. Returns the last state. |
| `race_recordings` | With `--recordings`, list available names, levels, lengths, checkpoint counts and temporary card requirements. |
| `race_checkpoint` | With `--recordings`, start a fresh offline player at a chosen point in a recording and leave it ready for your inputs. |
| `race_reset` | Close this game and boot a fresh instance from the same source. |
| `race_sight` | Read what the camera leaves out of the picture right now and why: ground blocks, objects, lights and scenery, counted for each player's view. In 4:3 and with `--wide`. |
| `race_screen` | Requires `--allow-images`. Returns a local PNG and current state. Set `presented` to `false` for the raw frame or `true` for the final game picture. With `--clear-picture` the default is the filtered view. Use a client you trust with those images. |
| `race_audio` | Requires `--sound-check`, `--hd-sound` or `--sound-pack FILE` at startup. Reports the cumulative offline counters above. No sound samples or local paths are returned. |

For example, pass `{"frames":10,"p1":["start"]}` to `race_step`, followed by `{"frames":90}` to release. Available buttons are `start`, `a`, `b`, `x`, `y`, `up`, `down`, `left`, `right`, `lt` and `rt`. Add `--wide`, `--scale 2` or `--msaa 2|4|8` at startup to look at the 16:9 view, a sharper picture or smoother edges. They apply to every session that server starts. The server takes player, input image and scratch paths at startup. No caller-supplied file paths, shell commands or persistent VMU are needed during a session. Close the client to end it.

## Take over at a recorded checkpoint

Give the server a folder at startup with `--recordings`. For example, from Windows Full, using the three PowerShell variables above, run the following command through a local MCP client.

```powershell
.\python\python.exe -B tools\mrt_mcp.py --player "$player\OpenMagicalRacingTour.exe" --disc "$player\tracks" --scratch "$work\temp" --recordings "$cases\recordings"
```

1. Call `race_recordings` with `{}`. The v0.3.0 pack has 15 routes and 368 checkpoints. Reading the list leaves the player closed.
2. Call `race_checkpoint` with `{"recording":"blizz01","checkpoint":1}`. This replaces the private session, starts at boot, follows the recording and stops at Blizzard Beach on frame 2,550 and render 1,472. The response includes the current game state and the number of matching and changed images through this checkpoint.
3. Take over. Call `race_sequence` with `{"steps":[{"frames":30,"p1":["a","right"]},{"frames":30,"p1":["a"]},{"frames":10}]}` to accelerate and steer, straighten, then release. Check that the resulting frame is 2,620. `race_state` reads the current state without advancing the game.
4. Repeat the same checkpoint for another experiment, or call `race_reset` with `{}` to return to frame one. Use `race_screen` only when you explicitly included `--allow-images` in the launch command.

The checkpoint numbers start at one. A new request replays all preceding controller steps, so a late checkpoint can take several seconds. Use a generous client timeout. The server reads at most 100 recording files totalling 8 MiB at startup. Each filename must match the recording name. The MCP client can only select those names. Each input sequence is checked in full before the first step and supports both controllers.

Checkpoint comparisons use the same code as the command-line replay. They return image counts and a digest of active observations through that point. Rendering can vary across systems. The ordinary replay command additionally checks end-of-process counters and the two saved VMUs. For image comparisons the server uses 640 × 480 and the original artwork by default. Pass `--coach` or `--textures` with an installed artwork directory to test enhancements. A temporary card exists only for recordings that request one. No test writes your installed saves.
