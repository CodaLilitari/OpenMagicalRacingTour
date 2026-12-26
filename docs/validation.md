# Native validation on 26 December 2026

The playable Windows and Linux builds use Dreamcast US V1.001. The [UK Windows lab](https://github.com/CodaLilitari/wdwracing-recomp) checks translated routines separately. The earlier native checks below used `fdb14374` plus the initial fixes and `katana-recomp` at `32898f6` with patches 0001–0007. The release adds three project-local patches. 0008 allows specified presentation options in private comparisons. 0009 removes a MinGW name collision. 0010 extends opt-in widescreen backgrounds.

## Setup and replay comparison

I exercised the Windows launcher controls with an off-screen instance using the same window code as the shipping executable. The clean run used bundled Python, Clang, SDL3 and libFLAC with no Git, system Python or compiler on the search path. The CHD and UK ISO went through all 36 artwork comparisons in a path containing spaces and accented characters. Reopening, checking the tracks, saving both stock and detail profiles, choosing a different destination and locating the first player again all passed. A moved installation started from a different working directory, read all 334 installed images and opened all 16 audio tracks. The native file dialogs were not driven in this test.

A second clean build used the original 19-track GDI without Windows media. Adding the original UK `LEVEL.PKR` afterward produced the same 334 PNG hashes as the CHD and ISO route. All 19 extracted track hashes matched too. Neither adding the second texture pack to an existing player nor switching back to Best detail changed its executable.

I replayed the [15 recordings](replays.md) under three presentations at 640 × 480. Each run covered 245,030 updates, 124,976 render requests, 11,549 active race observations and both complete Adventure card images. The player reported zero unsupported primitives and 208 rejected source triangles. A matching race digest compares the recorded observations. It cannot prove that every intermediate memory location is identical.

| Presentation | Sampled images equal to stock | Changed | Race observation digests matching stock | Failed pack reads |
| --- | ---: | ---: | ---: | ---: |
| Original artwork | 368 | 0 | 15/15 | N/A |
| Best detail and practice coach | 21 | 347 | 15/15 | 0 |
| Full PC and practice coach | 0 | 368 | 15/15 | 0 |

Both presentations with enhancements matched the card hashes and all per-recording counters. The changed images include the optional HUD. The local MCP test reached Blizzard Beach at frame 2,550 with 1,472 render requests, read a 640 × 480 PNG with image sharing enabled, then restarted on frame one.

### Agent control in a real player

A local [MCP Python client](https://py.sdk.modelcontextprotocol.io/client/) 2.4.1 connected over standard input and output. With default options it saw four tools. Adding the recording directory and image permission exposed seven tools. The client listed 15 recordings and 368 checkpoints and replayed Blizzard Beach to frame 2,550. An overlong sequence and an unknown recording left the frame unchanged. A three-step sequence then advanced exactly 70 frames.

To check steering, I loaded the second Blizzard Beach checkpoint twice and confirmed identical state at frame 4,050. Holding the accelerator and steering left for 70 frames put the kart at `[13101, 14493, 4550]` in raw game coordinates. Repeating from that same state with right steering produced `[15482, 13437, 4821]`. The forward vectors and the two PNG hashes also differed.

The client replayed the winning Adventure recording through all 22 checkpoint images and matched the stock digest for 914 active observations. Reset returned to frame one. Closing the client left the isolated session folder empty. The installed memory card’s timestamp and contents remained unchanged. The [replay comparison](replays.md) separately checked the generated Adventure cards.

## Widescreen margins

Blizzard Beach submitted untextured sky triangles from x = 0 through 640 at reciprocal depth 0.000001 even when the GL view spanned 854 pixels. Other outdoor tracks used a second clip mode or a different background depth. The port identifies the observed materials and the renderer continues the two matching vertical edges into the side margins. The original triangles and simulation inputs stay unchanged.

I sampled two images per course with and without the change in otherwise matching Windows runs at 854 × 480. All 26 central 640 × 480 regions matched byte for byte. The sides changed in 18 pictures across nine courses. The others stayed unchanged. At frame 2,550 on Blizzard Beach the side margins went from 33,047 black pixels to zero. With `--classic` both sampled Blizzard Beach frames matched the old renderer everywhere. At 1708 × 960 with 4× MSAA the largest difference in the center was one channel step out of 255. The change addresses the gradient. Culling at the far edges and pillarboxed menus are [separate limitations](play.md#widescreen-and-classic-presentation).

## Earlier native suite

| Host | Native checks | Lowest fraction within tolerance, four CPU/GPU pairs | VMU steps |
| --- | ---: | ---: | ---: |
| Windows x64 | 19/19 | 99.9756% | 3/3 |
| Linux x86-64 | 19/19 | 99.9860% | 3/3 |

The [native suite](reference-cases.md) uses 13 scripts covering boot, menus, Adventure startup, track entry, input and two players. It also checks input divergence, a state round-trip and four CPU versus OpenGL frame pairs. The image comparison allows a channel difference of eight. The reference is another renderer in the same project. Original-console accuracy and human perception require separate evidence.

- **Gameplay sound.** I reproduced silence after the common movie sequence. During the second installation, the alternate DMA callback slot at `0x8C191440` still contained its old value. Clearing the registration in [native shutdown](../native/mrt_sound.c) restored gameplay audio. The 50-second acceleration test changed from `aa5b8dfef070f899` to `5abcf4b57b2a8a25`. The final three seconds now contain 130,614 and 130,763 active samples out of 132,300 per channel. Haunted Mansion and Space Mountain have different final mixes. See [sound](sound.md).
- **Save data.** Separate processes created and overwrote a five-block Adventure save, then loaded it read-only. The inner checksum changed from `0x5eb2` to `0x5e9f`. The game applied effects, music and voice values of `70,47,80` and character 2. The VMU file was unchanged after the read. See [saves](saves.md).
- **Build inputs.** Fresh extraction and reuse checks include the boot image, the three data tracks, all 16 audio tracks and the toolkit revision and patches. A baseline update requires a matching runner record. The historical reference files remain unchanged.
- **Android.** The ARM64 build has the same application ID and signing certificate as the earlier private package. The v2 and v3 signatures and ZIP alignment passed. Both native libraries have 16 KiB ELF load alignment. The standalone touch test exposed simultaneous accelerator and brake in patch `0004` and passed with `0005`. Patch `0007` covers thumb movement between buttons, both sticks and trigger takeover at three screen sizes. This is a build and input-module check. Testing on an Android device remains open.
- **Disc conversion.** The GDI stores a 529,200-byte offset on track 19. Converting with `--make-chd` stages unique track files and validates a candidate before replacing any prior CHD. A fresh conversion of the offset-bearing GDI passed `chdman verify` and the boot hash check. SHA-256 checks showed all 19 input files unchanged. The new CHD was byte-identical to the previous private image.

## Windows course replays

A separate tool used kart positions, lap counts and collection flags reported by a diagnostic player to choose controller commands. I replayed the same commands with the uninstrumented Windows GUI binary, checked the level opened and every command's frame and render counters, then compared the saved RGB frame files by SHA-256. These runs used the private CHD at 640 by 480, hidden and unthrottled, with the audio output disabled. The times and collection results below come from the game's results screens. Each time trial covered three laps.

| Course | File | Result | Matched frames | Rejected triangles |
| --- | --- | --- | ---: | ---: |
| Blizzard Beach | `blizz01` | 2:46.6 | 13 | 0 |
| Dinosaur | `ctx1` | 3:34.3 | 16 | 0 |
| Space Mountain | `prace3` | 4:31.6 | 18 | 22 |
| Pirates of the Caribbean | `carib1` | 3:22.5 | 15 | 115 |
| Splash Mountain | `splash01` | 3:17.1 | 15 | 6 |
| Haunted Mansion | `hauntm01` | 4:09.0 | 17 | 4 |
| Big Thunder Mountain Railroad | `thunder1` | 4:02.8 | 17 | 0 |
| Jungle Cruise | `jungle01` | 2:53.4 | 14 | 56 |
| Tomorrowland Speedway | `auto01` | 3:05.1 | 15 | 0 |
| Rock 'n' Roller Coaster | `roknrol1` | 3:54.8 | 17 | 5 |
| Disney Studios | `mgmhw1` | 30/30, WINNER! | 55 | 0 |
| Test Track | `ttrack1` | 30/30, WINNER! | 53 | 0 |
| Typhoon Lagoon | `typhoon1` | 30/30, WINNER! | 58 | 0 |

The 13 completed course replays matched at all 323 sampled frames. The player drew all 103,515 render requests across those 13 courses. A second pass with the unpacked tracks reproduced the same 13 results and both Adventure saves. The `dropped` field counts triangles that `collect` rejects in `runtime/play/kr_gl.c` when a vertex has nonpositive reciprocal depth or nonfinite depth or coordinates. These runs reported 208 such triangles and zero unsupported primitives. A sampled match establishes reproducibility at those frames. It cannot establish continuous visual fidelity or frame pacing.

## Adventure progress and sound

I started two new Adventure games and saved each Big Thunder Mountain Railroad result to its own fresh VMU. Each input sequence ran again in a separate process with a blank card. All 45 saved pictures and both full card images matched their respective earlier runs.

| Finish | Time | Best lap | File completion | What persisted |
| --- | ---: | ---: | ---: | --- |
| Second | 4:33.9 | 1:22.7 | 0% | Both times |
| First | 4:02.5 | 1:14.7 | 5% | Times, trophy and course unlocks |

Winning changed the unlocked-course mask from `0x80` to `0x184`. Fresh processes loaded the save and entered Dinosaur and Blizzard Beach. Changing the effects and music settings, saving and reloading kept the win, the 13 course records and character 3. A control run with no settings change reproduced the one changed byte in the progress data after visiting the park map. See the [save layout and control run](saves.md) for the flag interpretation. These tests cover the first win and the next two course entries.

In the normal player, scripted `--agent-stdio` mode mutes output. I relinked a separate diagnostic player with a counter as the mixer sink. It matched the winning run at 3,728 input and state queries, all 22 pictures and every byte of the final card. It produced 340 complete seconds of measurements, with no entirely silent second in either channel after the first three seconds. Between seconds 43 inclusive and 285 exclusive, each of the 242 seconds contained at least 43,295 left and 43,353 right samples at absolute magnitude 64 or above, out of 44,100 per channel. This detects sustained silence. It does not measure audible quality.

## Independent check of the winning input sequence

A fixed shift between the player and the CPU-only runner failed to reproduce the finish. The first native poll in a virtual frame sometimes precedes the host controller update at scanline 480. A diagnostic build logged the buttons at 20,431 reads in [mrt_maple.c](../native/mrt_maple.c). It still matched the normal 22 sampled images, controller replies and winning card. All 954 button changes arrived in order. The game saw 574 on the scheduled video frame and 380 one frame later. The CPU-only replay used the actual poll frames.

The independent Windows headless run then matched the entire memory card, all 340 pairs of per-second audio activity counts and six sampled graphics comparisons. The least similar pair still had 99.9883% of pixels within tolerance. Linux reproduced the same six software frame hashes, mixer digest and card. The diagnostic code only recorded observations. The player and both headless runs used controller commands to drive and save.

## Paced Windows playback

With the packaged GUI at 1280 by 960, the player read a sequence of 954 keyboard changes from SDL's own event queue. The test ran in a hidden window with display sync off. The host clock paced the run at a nominal 60 updates a second, while an SDL dummy device drained the sound queue. Each run reached the first-place save and matched 20,432 updates, 10,529 render requests and every byte of the card. The detailed CHD run checked every key transition. The low-overhead runs logged sound without tracing file loads, individual render presentations or keys.

A start is the first buffer fill. Each additional start is a refill after the queue ran dry. Late drops count the opposite condition, where playback fell so far behind the player had to discard queued audio. Neither count measures whether the underlying game mixer is delivering silence.

| Disc and logging | Time on host | Queue restarts | During the race | Late drops |
| --- | ---: | ---: | ---: | ---: |
| CHD, detailed logging | 342.83 s | 17 | 4 | 0 |
| CHD, sound logging | 342.13 s | 10 | 0 | 0 |
| 19 tracks, sound logging | 344.20 s | 1 | 1 | 0 |
| 19 tracks, repeat | 341.23 s | 0 | 0 | 0 |

I ran the unpacked tracks twice to check repeatability. The short trial also covered the first 2,700 frames and had no restart. In the low-logging CHD run the queue restarted nine times over that same interval. Device scheduling, file cache and other machine activity were not controlled. I chose the unpacked tracks for the local Windows player folder based on the lower total number of restarts. These timings describe the test machine only. A silent device cannot establish what a listener hears.

The Windows player also passed ten comparisons of the touch overlay in its own framebuffer. A virtual SDL pad at rest or with small right-stick movement left the overlay visible. Either stick beyond the takeover threshold, either trigger and the brake hid it. A new simulated touch after release restored it. The trigger and brake cases also checked the reported controller values. These checks exercise the running player's event handling and drawing. The Android driver and physical controls are still untested.

## Cross-platform checks

In the seven-patch round each host passed 82 project tests. All 20 pairs of software-rendered RGB images from Windows and Linux matched exactly. The Linux OpenGL ES build ran the four additional comparisons, including two-player split screen. The smallest percentage within tolerance was 99.9860%. The Linux suite for the seven-patch toolkit passed 150 tests, with one Windows-only test skipped. The remaining DLL test passed on Windows.

### v0.1.0 checks

The original 100 project tests passed on Windows x64 and Linux with the ten patches. Three more MCP tests cover batch validation, local recording selection and checkpoint takeover. The Linux toolkit suite passed 150 tests and skipped the Windows DLL case, which passed separately on Windows. The runtime and live play suites passed on Linux. The live test used an isolated Xvfb display. It measured 99.9760% of pixels within 8/255 of the CPU preview and passed texture, input, save-state, read-back, pacing, rollback and online test cases. The original shared display directory was read-only, so a direct Xvfb startup there failed before rendering.

A separate Windows headless runner built from the same toolkit and ten patches matched all 21 pinned US V1.001 cases in OpenDemolition, including queue and texture probes. No changes were made to either upstream project.

## Coverage of the C routines

The seven native library tables contain 164 addresses. Of the 1,425 statically reached entries, 1,423 are in the port table and two in the console table. The port table has another 16 indirect entries for a total of 1,439. The archived direct comparisons cover 973, with 6,685,911 calls. The remaining 466 have no direct comparison in that evidence. The archived rewind pairs total 48,212 rows. See [the port notes](port.md) for those earlier runs.

## Terrain layout

For each of 36 Dreamcast DDC files and 18 UK Windows DFX files, read the terrain pointer from the relocated level and its vertex count at `+0x18`. The unsigned pointer at `+0x34` minus the pointer at `+0x30` is exactly eight times that count in all 54 files. Every face's three vertex indices are in range. The Dreamcast draw routine in [collide.c](../port/collide.c) also multiplies the starting vertex by eight. This is the terrain vertex stride. Terrain faces are 12 bytes. These measurements cover the two specified releases.

## Remaining checks

A physical phone, USB or Bluetooth controller, listening over speakers or headphones, visible-window display timing, a full saved Adventure campaign and a comparison with original hardware remain open. Generic changes remain [local patches](../patches/katana-recomp). Repeat the [cross-project checks](../AGENTS.md) if those patches change.
