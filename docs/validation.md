# Picture, sound and race validation

## v0.3.0

The game's code is recompiled from the disc, with the [native libraries](native-libraries.md) and one part written anew, [what the camera sees](../cleanroom/README.md). The checks below ran on Linux with Mesa's software renderer unless they say otherwise.

### The new camera against the original

| Check | Amount | Result |
| --- | ---: | --- |
| Every call in 16 scripted runs, the original and the new code on the same memory | 380,416 calls | Same results, order, time and stack |
| The same game twice, once with the new code, compared at every frame | 8 runs, 14,890 frames | Same |
| Made-up levels, without a game | 665,745 checks | All pass |

- 4,720 times an interrupt inside the routine for the camera's directions came 5 to 22 cycles later. [This is allowed](../cleanroom/README.md#checks).
- In the made-up levels 121,535 of 313,506 points lay beyond a 4:3 picture. None of them was left out.
- Ten mistakes planted in the new code were all found.
- The game's own code takes 2.6 to 3.0 ms a frame on a slow cloud machine, with the new camera and without.

### 16:9

![Test Track and Splash Mountain in 16:9, before with gaps at the sides and now without](screenshots/wide-sight.png)

I looked at nine pictures from the first minute of each of the 13 courses, and at races with two, three and four players on Blizzard Beach. Ground, walls, objects and other karts reach the edges in all of them. On five tracks the [readout](replays.md#local-mcp-tools) counted as many ground blocks as the game itself had put on its list (153, 120, 118, 91 and 62). Ten 4:3 pictures of the Blizzard Beach recording were the same to the last bit as from v0.2.0.

The camera was not all of it. Pirates of the Caribbean and Dinosaur still had black wedges where the sky met the old edges, and a planet was missing in Space Mountain. Thirteen drawing routines threw away what lay wholly beside a 4:3 picture. In 16:9 they now keep it ([mrt_sight.c](../native/mrt_sight.c)). One gap is left: in one of the nine pictures from Pirates a corner of the sky, 69 by 28 pixels, is missing. The game leaves it out in 4:3 as well.

**Online.** Two players on one machine raced on Blizzard Beach for 3,000 frames. With 16:9 on both sides there were no gaps. With 16:9 on one side both used the original sight. The fingerprints of the game's memory were the same on both sides at every frame, 2,960 and 2,963 of them. With the toolkit's `--rollback` a [known fault](handoff.md#v030) can put the two out of step while a film is skipped, as in v0.2.0.

A complete Windows race was sampled in 16:9. Continuous visual review across all courses remains open.

### Recordings

The [15 recordings](replays.md) ran twice: once to store the pictures of Mesa's software renderer, and once strictly, in the player that Setup had built from the source bundle. All 368 pictures were the same.

Fourteen of them have the same buttons as in v0.2.0. They gave the same race observations at 10,711 points, the same render and sound counters and the same memory card as the v0.2.0 reference, which came from Windows. That also shows that the player lost nothing with its old C for the game's code.

The second-place Adventure was driven again. In the old run one picture now came a field earlier at frame 7,820, and from there on its buttons no longer fit. v0.2.0 built without its C for the game's code does the same, so this is the time that the code on the disc takes. The new run stops before the finish line until one kart has passed. It finishes second in 4:10.5 and saves on a new card.

### Suites

| Check, on Linux x64 | Result |
| --- | --- |
| [Reference cases](reference-cases.md) with `--native --follow --play` | 19 of 19. The lowest share of pixels within tolerance is 99.9860% |
| [Save check](saves.md) with `--native` | 3 of 3 |
| Project tests | All pass, in CI on Linux with Python 3.10 and 3.13 and on Windows |
| Toolkit with patches 0001 to 0013 | 152 unit tests with one skip, the runtime tests and the live player tests |

The old C for the game's code used to write a line into the log after a save had been loaded, and the save check read it. Now the check reads the same four values from the game's memory.

OpenDemolition's reference cases were not run with patches 0012 and 0013, because its disc was not at hand. 0012 adds functions that no other game calls yet. 0013 changes nothing for a table without a `(constant)` row. Run the cases before either goes into the toolkit.

### Windows

The Windows Full package was unpacked under Wine 9.0 with no network and no other compiler. Its own Python read the GDI, and its own compiler built the player and the Movie Room in four minutes. That player went through all 15 recordings strictly. All 368 pictures were the same as on Linux. Wine lacks a copy function that Python uses on Windows (`CopyFile2`), so it was switched off in the test copy.

The [setup window](release.md#rebuild-the-window) is built in Windows CI alongside the project tests. The tests below used a native Windows x64 installation of the v0.3.0 candidate with an RTX 5070 Ti.

| Check | Observation |
| --- | --- |
| All 15 recordings | Compared with Mesa, all 11,637 race samples matched by route digest. Timing, render and audio counters and both card hashes matched too. |
| Exact picture hashes | 0 of 368 matched Mesa. Repeating the runs on the same NVIDIA driver matched all 368 local pictures. [Compare timing and race data](replays.md) before making local picture references. |
| Widescreen with HD options | Visibility counts and game state agreed at nine points on each of 13 courses, 117 checks in all. |
| CPU and GPU | All four scenes passed. At least 99.9756% of pixels were within 8/255 per channel. The other 15 [reference cases](reference-cases.md) also passed. |
| [VMU checks](saves.md) | Create, overwrite and reload all passed on a temporary card. |

A controller steered from live game data for three laps of Blizzard Beach Time Trial in 2:46.5 at 1708 × 960, 4× MSAA, Clear filtering, HD textures and 48 kHz audio. The run drew 7,074 frames with no pack failures. It sampled the picture and measured mixer output. Speaker listening and play on an Android device remain open.

On Pirates of the Caribbean, the black area at the top edge at frame 2640 measured 69 × 28 pixels in 16:9 and 45 × 28 in 4:3 at 1×. The shared part lined up in both views.

## v0.2.0

Windows Full ran offline with the UK Windows ISO and both CHD and GDI representations of the Dreamcast US V1.001 disc. The two installations agreed on all 19 track hashes, the disc layout, 334 Best detail textures and both standard sound banks. The final game executable came from a fresh build using the extracted tracks of an earlier player. The new and previous players occupied separate folders. Setup checked the complete installation after adding the optional packs and viewer. I tested a second clean upgrade that also built Movie Room. Both Windows programs had identical machine code across the entire 14,511,104-byte game code section. Their complete file hashes differ. The differences were confined to three build folder strings, the timestamps and the linker build identifier.

### Artwork

The [local recipe](hd-packs.md#pick-the-artwork) consumed 36 Dreamcast archives. Counting all twelve alternates where present and de-duplicating by runtime key gave 5,987 textures. A second Dreamcast-only build matched the original HD index. Every mixed-pack key used either the same output as its Dreamcast counterpart or a larger matched PC source.

| Local pack | Images | PC sources | Output pixels |
| --- | ---: | ---: | ---: |
| HD 2× | 5,987 | 0 | 102,207,488 |
| HD + PC | 5,987 | 334 | 99,925,056 |

The 5,653 shared images matched file by file. For the other 334, the source area excluding padding went from 969,633 to 4,802,890 pixels. The largest mean sampled color error was 11.02 on a 0–255 scale. Differences in padding account for the lower total number of pixels in HD + PC. The extra source data is localized to those matches.

### Final picture

The original presentation used a linear blit for the last resize. MSAA already handles triangle coverage, but a single bilinear sample can miss fine detail when the window is smaller than the render. At equal size there were also steps on diagonal artwork and a loss of contrast in small details. **Clear** works on the last resolved frame. It samples the footprint of each output pixel when shrinking, strengthens small variations and filters strong diagonal edges along their direction. It needs no history between frames. An unchanged presentation is available under **Original**.

A local EGL test used the vertex and fragment strings from patch 0011 with the desktop and ES preambles. Six synthetic inputs at each of six sizes passed under OpenGL core and again under OpenGL ES on Mesa llvmpipe. Both paths preserved solid color and orientation. At 2×, 3×, 4× and 6× reductions the checkerboard stayed within one channel step of the expected area average. At equal size the diagonal test produced 255 intermediate pixels, with the fine ramp’s squared gradient sum increasing by 3.6%. This checks shader behavior. It provides no phone performance measurement.

I compared sixteen pairs of frames at the same race positions on Blizzard Beach, Rock ’n’ Roller Coaster, Splash Mountain and Haunted Mansion. Each scene used disc artwork, HD 2×, HD + PC and Best detail. Captures used 1280 × 960 and 4× MSAA except for the Blizzard Beach Best detail pair, taken at 640 × 480 with MSAA off. Across 18,739,200 pixels, Clear changed 4,776,113. Every filtered channel stayed between the minimum and maximum of the original pixel and its four axial neighbors. Taking the final picture left the raw frame and race counters unchanged. Switching between HD 2× and HD + PC preserved the game state and sound measurements. In the raw frames, 42,310 pixels on Rock ’n’ Roller Coaster, 77,111 on Splash Mountain and 24,885 on Haunted Mansion differed by at least five steps in one channel. On Blizzard Beach at frame 5,100, just 21 pixels changed by a single step. That scene showed no meaningful advantage from the PC source.

Comparing the builds before and after the stream fix showed small rounding differences in the underlying MSAA images. Strict replay comparisons use the original size with MSAA off.

The line above the mountains at frame 5,100 on Blizzard Beach was already present in the raw picture. A private trace at x = 370 found an uninterrupted gradient underneath a later pair of textured strips at y = 193–195. The traced and ordinary raw frames had identical hashes. The final filter leaves the geometry in place.

### Audio

The [sound guide](sound.md) describes the user choices. Tests of the private bank used 417 entries covering 416 distinct recordings. Reusing the three installed data tracks and the PC sound bank gave matching input PCM hashes for all 417. The output held 61,427,559 mono samples with the expected length for every entry. Of those entries 387 used optional high-frequency extension. The peak estimate after fourfold interpolation reached −0.35 dBFS. The change in K-weighted RMS relative to each chosen source ranged from −0.34 to +0.29 dB. For all 82 loops, the last-to-first sample step was at most 0.701 times the 99.8th percentile of the interior steps.

An isolated mixer test exercised all 299 bank waveforms and the 4,496 full stream pages. It selected 3,465 uniquely identifiable pages. The other 1,031 pages used ordinary live decoding. The test also covered the transition to a refilled page. Those totals describe the test inputs. An actual race may play only a few of the available sounds.

[Fixing stream refills](sound.md#stream-refills) changed the activity counts and peaks. The original v0.1.0 measurements below describe that build only. A separate instrumented player then captured the original and restored stereo output through frame 5,100 on Blizzard Beach. Both runs reported identical race observations. The original 3,748,436 stereo frames at 44.1 kHz became 4,079,931 at 48 kHz. Neither mix hit a digital rail. The peaks were 17,257 and 14,939 in signed 16-bit units. Across seconds 50–80, mean sample bias dropped from +1,124 and +1,326 to −4 and −4 in signed 16-bit units. After removing each channel’s mean, the RMS changes were −0.53 dB on the left and −0.61 dB on the right. The release player reported the same counts and peak as the instrumented restored run. These measurements do not establish listener preference, especially for generated treble.

### Movies

The game plays an opening logo sequence, the credits and five language versions of the introduction. A standalone decoder read all seven 320 × 240 SFD files end to end. It produced 19,526 pictures and 28,708,214 stereo frames at 44.1 kHz, matching the expected sound length for each file. Scanning the disc also turned up `/ENGLISH/VINTRO.BAK`. Decoding that additional stream gave 2,884 pictures at 30 fps and 4,239,480 stereo frames. The regular English intro has 2,919 pictures at 30000/1001 fps. The decoded picture and audio checksums differ.

I also checked the 640 × 480 PC movies. Sampling the UK introduction once per second gave 96 non-blank frames. The median proportions of equal adjacent grayscale values in pairs were 99.9987% across and 99.9759% down. The same test on each of the other four PC files also exceeded 97% along both axes. All 96 sampled introduction thumbnails matched the Dreamcast sequence at the same index above 0.90 correlation. The credits ran for different lengths and the logos differed. The Windows file dimensions alone did not show a reason to switch sources. The [movie option](hd-packs.md#picture-and-video) uses Dreamcast decoding and timing throughout.

The movie shader ran against a CPU reference with seven synthetic inputs and five output sizes on both OpenGL core and OpenGL ES. Each API produced 5,934,222 channel values on Mesa llvmpipe. Maximum error was 3 levels out of 255, with mean absolute error under 0.087. These are implementation checks. They cannot say how much detail the original compression discarded.

In the Windows game I let the unskipped logo sequence run and continued to frame 9,505. The HD path drew all 1,712 decoded pictures. Toggling HD changed six captures during playback. All 14 stops agreed on frame numbers, render totals and audio counters. The Original 44.1 kHz meter reported two samples at a digital rail between stops 7,720 and 8,970 in the later demo, after the film. That result was the same with both picture modes.

For the English Adventure introduction, a second pair of runs skipped the logos and continued through the end of the intro to frame 7,660. Eleven of 14 raw images differed. All stops agreed on render counts and sound counters. Across the whole run, including the short logo segment, the HD shader drew 3,000 decoded pictures. Restored output reached 6,127,931 stereo frames and a peak of 30,301 without hitting a digital rail.

A separate [Movie Room](hd-packs.md#movie-room) test passed 1,228,800 luma values and 307,200 chroma values from a padded input through the CPU scaler. Each matched a double-precision calculation. The 48 kHz converter matched the expected frame counts for 25 input lengths and four block patterns. Against a separate direct calculation the worst absolute difference across 1,439,392 channel values was below 0.00000022 on a scale where 1 is full amplitude. I exercised pause, picture switch while paused, mute, full-screen requests, resume and exit with synthetic SDL events. When the simulated device stopped reading, playback switched to silent output in about three seconds.

Windows Full played all eight films to completion through the launcher’s Python bridge. The viewer read 22,410 pictures and 32,947,694 stereo frames and produced 35,861,437 at 48 kHz. Each film matched the rounded-up output length on its own. A second showing of the opening logos with Original sound kept all 2,516,640 stereo frames at 44.1 kHz. A Windows Forms test also selected the logos from the chooser and returned to it at the end. Playback tests used SDL dummy video and audio drivers. They check the viewer, timing, dispatch and data counts. A human check of the physical screen and speakers is still useful.

### Disc audio and pacing

In an instrumented, paced Adventure run, 41 of 46 race frames longer than 40 ms spent most of their time waiting for the disc audio input. One 4 KiB read took about 620 ms on this machine. The device queue held about 61 ms. Buffering the installed tracks brought the longest observed disc audio wait in a repeat below 2.8 ms. The repeat still had slow frames, including a 1.93 s data read during a course load.

To separate the reader change from fluctuations in drive load, I delayed six reads by 650 ms each on two music tracks in separate private test builds. Both used the same 5,600 updates, inputs, artwork and sound. Both drew all 3,458 requested frames and sent the same 14,658,580 input bytes by count and rolling checksum to the mixer. From frame 2,570 through 5,599, the direct reader stalled for all three injected race reads. It had three queue restarts and a worst frame of 667.3 ms. With two 512 KiB buffers and read-ahead, the three race delays ran in the background. That interval had no restarts and a worst frame of 20.4 ms. Release sources contain neither delay injection nor the probe.

A synthetic drive test also delayed completion until the mixer joined the job and refused selected job requests. It checked stereo samples across block boundaries, a track change, pause, repeat and reopening the disc. This buffer is for real-time file playback. The headless meters and direct CHD playback use their usual readers.

A paced Windows replay of the winning recording used the installed HD + PC artwork, HD movies, Clear, 2× scale, 4× MSAA, coach and Restored sound with an SDL dummy audio device. It completed 20,432 updates in 343.39 seconds including startup, menus and saving. The race clock read 4:02.5. All 10,529 requested frames drew and the full card matched. The output queue reported no dropped late sound and no restart during frames 2,570–17,120. There were eight restarts outside that race interval. This is one run on one machine. Loading can still stall and these counters do not measure hardware latency.

### Controller recordings

The [recording set](replays.md) covers ten three-lap time trials, three collection arenas and two Big Thunder Mountain Railroad Adventure runs. The player reads ordinary controller inputs from boot. Every run that can save starts with its own blank VMU.

The v0.1.0 controls for all 13 individual courses and the first-place Adventure still passed all 345 of their original image checks and matched their render totals. The winning card matched in full. The newly serviced stream refills can affect when the game polls controls. In the other Adventure, the v0.1.0 tape first differed in position at frame 4,240 and failed its picture check at 5,120. Moving a steering change one frame earlier only fixed the beginning of that race. For v0.2.0 I drove a new second-place race, recorded the controller inputs and verified them in a fresh process. I checked the result on screen and read it back from the saved card. The earlier release keeps its own recording and reference report.

| Adventure recording | Finish | Time | Best lap | Save |
| --- | ---: | ---: | ---: | ---: |
| `adventure` | 2 | 4:23.1 | 1:21.3 | 0% |
| `win` | 1 | 4:02.5 | 1:14.7 | 5% |

Each configuration exercised 244,386 updates and drew all 124,850 render requests. Each also rejected 253 source triangles with invalid coordinates or depth and reported no unsupported primitives. All five matched on 11,511 observations of active play, controller inputs, course, render counts and both VMU digests. The second row isolates the audio change. The last three rows allow pictures to differ and still require the full timing comparison.

| Picture and artwork | Sound | Identical pictures | Stereo frames | Peak | Bank starts | Stream pages |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Original | Original | 368/368 | 179,622,739 | 30,294 | 0 | 0 |
| Original | HD + PC | 368/368 | 195,507,754 | 29,156 | 10,070 | 102 |
| Clear, 2×, 4× MSAA, HD + PC artwork, HD movies and coach | Restored | 0/368 | 195,507,754 | 29,163 | 10,070 | 102 |
| Full PC and coach | HD Dreamcast | 0/368 | 195,507,754 | 29,615 | 10,070 | 0 |
| HD 2× artwork and HD movies | HD Dreamcast | 0/368 | 195,507,754 | 29,615 | 10,070 | 0 |

The pre-device meters found zero samples at either digital rail. Each enhanced stream produced exactly the number of output frames expected for the change from 44.1 to 48 kHz, rounded up per run. Peak is the largest absolute signed 16-bit sample. The bank and stream columns count hits including repeats. HD + PC, Full PC and Dreamcast HD reported 11,025, 8,469 and 11,025 image reads respectively, with no read failures.

Against v0.1.0, two unchanged recordings had different race digests. On Blizzard Beach, both sampled timers were one tick lower at frame 8,754, and the render request counter was one higher at 8,878. On the winning Adventure, both sampled timers were one tick lower at 3,520. Coordinates and the remaining sampled game values matched in those two runs. I checked the recorded observations against both versions’ digests. This is why comparisons use the strict report from the player being tested.

### Split screen

A separate two-controller race at Blizzard Beach used the native multiplayer input sequence. On frames 2,970 and 3,220, Clear changed pixels on both halves of the screen at 640 × 480 and at 854 × 480. Reading the raw picture twice around the filtered picture gave the same bytes both times, with unchanged race and audio counters. Changing from Original audio to 48 kHz live processing without a bank preserved both images at 640 × 480. The widescreen test also used the Restored bank, HD + PC artwork, HD movies and the coach. The outer edges could still show missing terrain in this version. [v0.3.0](#169) ended that.

### Windows setup and upgrades

The [launcher](play.md) was exercised with synthetic UI inputs, real installed files and the bundled tools in an environment with only Windows on the search path. An upgrade using a copy of the v0.1.0 tracks and three test cards retained all 19 track hashes. It copied exactly the A1, B2 and D2 cards. A loose file and a simulated quick state stayed in the test source folder. The copy operation refused to overwrite existing cards. A separate game test loaded those three card images and matched their expected progress and race results.

I tested the two [update modes](updates.md) with local fixtures and used the published v0.1.0 Windows and source bundles as download targets with a simulated older version. Both paths verified the archive and extracted files. Tests covered a settings file left off, a wrong digest, a changed release, a modified staged copy, an existing destination and an unsuitable archive layout. A default-off startup made no request. The launcher checks again before offering to open the unpacked copy. It leaves installation and memory-card transfer to the user.

### Native and toolkit checks

Windows passed all 19 native checks, including a quick-state round trip and four GPU comparisons. These are tolerance checks against a reference renderer, so individual pixels can differ. I applied all eleven patches to the pinned toolkit. Its Linux suite ran 151 tests with one skip. Runtime and player integration tests also passed. Windows CHD tests used the bundled FLAC decoder and passed 18 of 19 cases. The directory link test skipped for lack of Windows symlink privileges and passed on Linux. Linux in turn skipped the Windows DLL search case, which passed on Windows. An independent run of the 21 pinned OpenDemolition cases matched its US V1.001 reference. The toolkit commit at `32898f6` remains unchanged.

### Desktop and Android builds

The Windows project suite ran 152 tests without a skip. A separate Windows Forms exercise passed 70 checks, including the pack picker, upgrade path, update settings and returning from Movie Room.

On Linux under WSL with Xvfb, the Tk launcher built a player for a direct-read GDI with GCC. It remembered the settings on reopening. The Dreamcast sound bank matched the Windows bank byte for byte. Preparing a second bank with signal processing alone used all 417 Dreamcast entries, with no PC disc or model weights. Setup found the resulting Restored option and saved it.

On that player, Blizzard Beach and the first-place Adventure ran with Clear, HD movies and that Restored bank on Mesa software rendering. The runs matched the Windows Original reference across 35,282 updates, 17,976 render requests, 1,312 samples of active play and the winning card. Picture comparisons allow different pixels in this mode. The meter counted 28,225,460 stereo frames at 48 kHz with no samples at a digital rail. The command-line Movie Room also played the extra intro from an extracted track using SDL dummy drivers. It left the test player unchanged.

A local Android API 26 build linked the arm64-v8a player library. Its load segments had at least 16 KiB alignment. All 99 imported SDL names resolved against the corresponding SDL3 library. This checks compilation and linking only. I did not sign an APK, test a phone or play the whole Adventure campaign.

## v0.1.0 · Native validation on 26 December 2026

The playable Windows and Linux builds use Dreamcast US V1.001. The [UK Windows lab](https://github.com/CodaLilitari/wdwracing-recomp) checks translated routines separately. The earlier native checks below used `fdb14374` plus the initial fixes and `katana-recomp` at `32898f6` with patches 0001–0007. The release adds three project-local patches. 0008 allows specified presentation options in private comparisons. 0009 removes a MinGW name collision. 0010 extends opt-in widescreen backgrounds.

### Setup and replay comparison

I exercised the Windows launcher controls with an off-screen instance using the same window code as the shipping executable. The clean run used bundled Python, Clang, SDL3 and libFLAC with no Git, system Python or compiler on the search path. The CHD and UK ISO went through all 36 artwork comparisons in a path containing spaces and accented characters. Reopening, checking the tracks, saving both stock and detail profiles, choosing a different destination and locating the first player again all passed. A moved installation started from a different working directory, read all 334 installed images and opened all 16 audio tracks. The native file dialogs were not driven in this test.

A second clean build used the original 19-track GDI without Windows media. Adding the original UK `LEVEL.PKR` afterward produced the same 334 PNG hashes as the CHD and ISO route. All 19 extracted track hashes matched too. Neither adding the second texture pack to an existing player nor switching back to Best detail changed its executable.

I replayed the [15 recordings](replays.md) under three presentations at 640 × 480. Each run covered 245,030 updates, 124,976 render requests, 11,549 active race observations and both complete Adventure card images. The player reported zero unsupported primitives and 208 rejected source triangles. A matching race digest compares the recorded observations. It cannot prove that every intermediate memory location is identical.

| Presentation | Sampled images equal to stock | Changed | Race observation digests matching stock | Failed pack reads |
| --- | ---: | ---: | ---: | ---: |
| Original artwork | 368 | 0 | 15/15 | N/A |
| Best detail and practice coach | 21 | 347 | 15/15 | 0 |
| Full PC and practice coach | 0 | 368 | 15/15 | 0 |

Both presentations with enhancements matched the card hashes and all per-recording counters. The changed images include the optional HUD. The local MCP test reached Blizzard Beach at frame 2,550 with 1,472 render requests, read a 640 × 480 PNG with image sharing enabled, then restarted on frame one.

#### Agent control in a real player

A local [MCP Python client](https://py.sdk.modelcontextprotocol.io/client/) 2.4.1 connected over standard input and output. With default options it saw four tools. Adding the recording directory and image permission exposed seven tools. The client listed 15 recordings and 368 checkpoints and replayed Blizzard Beach to frame 2,550. An overlong sequence and an unknown recording left the frame unchanged. A three-step sequence then advanced exactly 70 frames.

To check steering, I loaded the second Blizzard Beach checkpoint twice and confirmed identical state at frame 4,050. Holding the accelerator and steering left for 70 frames put the kart at `[13101, 14493, 4550]` in raw game coordinates. Repeating from that same state with right steering produced `[15482, 13437, 4821]`. The forward vectors and the two PNG hashes also differed.

The client replayed the winning Adventure recording through all 22 checkpoint images and matched the stock digest for 914 active observations. Reset returned to frame one. Closing the client left the isolated session folder empty. The installed memory card’s timestamp and contents remained unchanged. The [replay comparison](replays.md) separately checked the generated Adventure cards.

### Widescreen margins

Blizzard Beach submitted untextured sky triangles from x = 0 through 640 at reciprocal depth 0.000001 even when the GL view spanned 854 pixels. Other outdoor tracks used a second clip mode or a different background depth. The port identifies the observed materials and the renderer continues the two matching vertical edges into the side margins. The original triangles and simulation inputs stay unchanged.

I sampled two images per course with and without the change in otherwise matching Windows runs at 854 × 480. All 26 central 640 × 480 regions matched byte for byte. The sides changed in 18 pictures across nine courses. The others stayed unchanged. At frame 2,550 on Blizzard Beach the side margins went from 33,047 black pixels to zero. With `--classic` both sampled Blizzard Beach frames matched the old renderer everywhere. At 1708 × 960 with 4× MSAA the largest difference in the center was one channel step out of 255. The change addresses the gradient. Pillarboxed menus are a [separate limitation](play.md#widescreen-and-classic-presentation). Missing terrain at the far edges was another until [v0.3.0](#169).

### Earlier native suite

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

### Windows course replays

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

### Adventure progress and sound

I started two new Adventure games and saved each Big Thunder Mountain Railroad result to its own fresh VMU. Each input sequence ran again in a separate process with a blank card. All 45 saved pictures and both full card images matched their respective earlier runs.

| Finish | Time | Best lap | File completion | What persisted |
| --- | ---: | ---: | ---: | --- |
| Second | 4:33.9 | 1:22.7 | 0% | Both times |
| First | 4:02.5 | 1:14.7 | 5% | Times, trophy and course unlocks |

Winning changed the unlocked-course mask from `0x80` to `0x184`. Fresh processes loaded the save and entered Dinosaur and Blizzard Beach. Changing the effects and music settings, saving and reloading kept the win, the 13 course records and character 3. A control run with no settings change reproduced the one changed byte in the progress data after visiting the park map. See the [save layout and control run](saves.md) for the flag interpretation. These tests cover the first win and the next two course entries.

In the normal player, scripted `--agent-stdio` mode mutes output. I relinked a separate diagnostic player with a counter as the mixer sink. It matched the winning run at 3,728 input and state queries, all 22 pictures and every byte of the final card. It produced 340 complete seconds of measurements, with no entirely silent second in either channel after the first three seconds. Between seconds 43 inclusive and 285 exclusive, each of the 242 seconds contained at least 43,295 left and 43,353 right samples at absolute magnitude 64 or above, out of 44,100 per channel. This detects sustained silence. It does not measure audible quality.

### Independent check of the winning input sequence

A fixed shift between the player and the CPU-only runner failed to reproduce the finish. The first native poll in a virtual frame sometimes precedes the host controller update at scanline 480. A diagnostic build logged the buttons at 20,431 reads in [mrt_maple.c](../native/mrt_maple.c). It still matched the normal 22 sampled images, controller replies and winning card. All 954 button changes arrived in order. The game saw 574 on the scheduled video frame and 380 one frame later. The CPU-only replay used the actual poll frames.

The independent Windows headless run then matched the entire memory card, all 340 pairs of per-second audio activity counts and six sampled graphics comparisons. The least similar pair still had 99.9883% of pixels within tolerance. Linux reproduced the same six software frame hashes, mixer digest and card. The diagnostic code only recorded observations. The player and both headless runs used controller commands to drive and save.

### Paced Windows playback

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

### Cross-platform checks

In the seven-patch round each host passed 82 project tests. All 20 pairs of software-rendered RGB images from Windows and Linux matched exactly. The Linux OpenGL ES build ran the four additional comparisons, including two-player split screen. The smallest percentage within tolerance was 99.9860%. The Linux suite for the seven-patch toolkit passed 150 tests, with one Windows-only test skipped. The remaining DLL test passed on Windows.

#### v0.1.0 checks

The original 100 project tests passed on Windows x64 and Linux with the ten patches. Three more MCP tests cover batch validation, local recording selection and checkpoint takeover. The Linux toolkit suite passed 150 tests and skipped the Windows DLL case, which passed separately on Windows. The runtime and live play suites passed on Linux. The live test used an isolated Xvfb display. It measured 99.9760% of pixels within 8/255 of the CPU preview and passed texture, input, save-state, read-back, pacing, rollback and online test cases. The original shared display directory was read-only, so a direct Xvfb startup there failed before rendering.

A separate Windows headless runner built from the same toolkit and ten patches matched all 21 pinned US V1.001 cases in OpenDemolition, including queue and texture probes. No changes were made to either upstream project.

### Coverage of the native libraries

The seven native library tables contain 164 addresses.

### Terrain layout

For each of 36 Dreamcast DDC files and 18 UK Windows DFX files, read the terrain pointer from the relocated level and its vertex count at `+0x18`. The unsigned pointer at `+0x34` minus the pointer at `+0x30` is exactly eight times that count in all 54 files. Every face's three vertex indices are in range. The Dreamcast routine that draws the ground also multiplies the starting vertex by eight. This is the terrain vertex stride. Terrain faces are 12 bytes. These measurements cover the two specified releases.

### Remaining checks

A physical phone, USB or Bluetooth controller, listening over speakers or headphones, visible-window display timing, a full saved Adventure campaign and a comparison with original hardware remain open. Generic changes remain [local patches](../patches/katana-recomp). Repeat the [cross-project checks](../AGENTS.md) if those patches change.
