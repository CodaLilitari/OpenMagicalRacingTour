# Build the HD packs from your own discs

The [Windows Full and source bundles](release.md) include the [recipe](../recipes/hd-v1.json), the scaler and the sound and movie tools. Your own game supplies the pictures and recordings. Everything runs locally. Keep your finished player, extracted files and generated packs private.

## One-click selection

1. Start [Setup](play.md#one-time-windows-setup) and choose your **Dreamcast US V1.001** CHD or GDI. An existing extracted installation can also supply [tracks/disc.toc](updates.md#reuse-a-player).
2. If you own the UK Windows release, add its ISO for artwork and audio, or its original `LEVEL.PKR` for artwork alone.
3. Open **HD Packs** and click **Select HD packs**. This selects HD artwork, 48 kHz audio, HD movies and the Clear picture filter, then returns to the main page. It chooses HD + PC if the PC source is selected or that pack is already installed. It chooses Restored sound if its bank is present. For a custom selection, use the individual controls and click **Done**. **Use originals** selects the original picture, textures, movies and sound while leaving the packs on disk.
4. Choose **Build & play** or **Install only**. For an existing player, choose **Add & play** or **Save settings** as appropriate. Allow several minutes and 4 GiB of free space for a fresh build. Leave Setup open until it finishes. **Check files** verifies every generated HD texture.

![HD Packs with artwork, sound and movies selected](screenshots/setup-hd.png)

The Windows program starts with original settings. Supplying a Windows image by itself selects **Best detail**. The source launcher uses **HD Packs** as a preset. Apply it with **Build player** or **Save settings**.

## Pick the artwork

| Profile | Original material | What Setup builds |
| --- | --- | --- |
| Dreamcast | US disc | The game's built-in textures |
| HD 2× | US disc | 5,987 texture replacements at twice the stored width and height |
| HD + PC | US disc and UK PC artwork | 5,653 Dreamcast upscales and 334 upscales from higher-detail Windows matches |
| Best detail | US disc and UK PC artwork | Only the 334 matched Windows images at their own dimensions |
| Full PC | US disc and UK PC artwork | A broader set of 3,629 Windows images including same-size and approximate visual matches |

HD + PC evaluates usable image dimensions before padding. The replacement key always comes from the original Dreamcast texture. When the geometry matches, the selected PC source must increase at least one usable dimension without decreasing the other, pass the transparency checks, and have mean sampled colour error at most 12/255. The builder upscales the selected source. A more detailed image can occupy a smaller padded rectangle.

[The builder](../tools/hd_recipe.py) checks the 36 original VDC archives against the recipe and reads logical texture slots, including entries with twelve alternates. It de-duplicates by the runtime texture key. The [2× filter](../tools/hd_scale.c) uses a bounded cubic reconstruction that favours the smoother diagonal. It preserves the exact pixel coverage of hard cutouts and weights translucent colours by opacity. A 2× texture quadruples the pixel count. It cannot recover detail that the disc never contained.

The pack is built in a temporary folder on the destination drive. The recipe pins the expected image names, source choices and dimensions using a layout hash. A local index records the SHA-256 of every output. Setup checks the layout, every file, and the local receipt before moving a finished pack into place. Installed profiles use separate directories and can be switched without rebuilding. If the larger textures cost too much memory, choose Best detail or Dreamcast.

## Picture and video

**Clear** works on the final image after MSAA. It smooths stepped edges, limits sharpening and integrates a wider area when resizing a large frame to a small window. Try 2× scale and 4× MSAA to start. Use **Original** to disable that pass.

**HD movies** works independently. The player reads the original 320 × 240 video in `VLOGO.SFD`, `VCREDITS.SFD` and the English, French, German, Italian and Spanish versions of `VINTRO.SFD`. It draws from decoded YCbCr planes before the conversion to RGB565. Luma uses a cubic filter limited to the four adjacent values. Chroma uses bilinear interpolation at its own resolution. The existing movie quad, playback rate, language, sound and skip controls remain in charge. The scaler runs at render time, so it needs no separate video files. If the driver rejects the shader, playback uses the ordinary game texture.

## Movie Room

Open **Setup.exe** in Windows Full after installation and click **Movie Room** on the player page. Pick a row to play the opening logos, credits, any of the five intros or **VINTRO.BAK** from the English folder. That last file is an additional complete intro on the US disc. It has its own frame rate and duration. Watching it leaves the game’s intro selection, settings and saves alone.

![Movie Room with all eight films](screenshots/setup-movies.png)

| Key | Action |
| --- | --- |
| Space | Pause or resume |
| Tab | Switch between the native picture and HD, even while paused |
| M | Mute or restore the sound |
| F11 | Toggle full screen |
| Esc | Return to the chooser |

The viewer starts in HD. It reconstructs luma at 1280 × 960 and upscales the two chroma planes at half that size, then fits the 4:3 picture inside your window. Native uses the decoded 320 × 240 picture. Both use the film’s own stereo audio. Save **Original** sound for 44.1 kHz playback. Any saved HD or Restored sound setting uses 48 kHz with the player’s 48-tap sinc filter. No speech or music is replaced. The viewer checks the installed disc track before each showing. It never writes a converted video.

With a Linux source build, an extracted player, a C compiler and SDL 3.4 or newer with its development files available through `pkg-config`, run this from the source folder. It builds a temporary viewer next to the player and removes it after playback.

```sh
python3 -B tools/movie_room.py /games/my-player backup
```

The choices are `logos`, `credits`, `english`, `french`, `german`, `italian`, `spanish` and `backup`. Direct image mode has no extracted track for this viewer.

## Sound

**HD** plays the full mix in stereo at 48 kHz. The game keeps its own 44.1 kHz clock. The UK ISO supplies matches for 237 effects and 21 English voice lines. Choose Dreamcast-only HD to compare. The optional [Restored recipe](sound.md#build-a-restored-bank) prepares effects and speech offline. It supports a local FlashSR installation for suitable recordings. Weights and recordings are never downloaded by the builder. Music and movie audio retain the original performances. [Audio details](sound.md) explain resampling, loops, streaming and fallback.

## Command line

From the extracted source bundle with a suitable compiler and SDL 3.4 or newer installed, choose a new folder outside Git. Supply the original disc and optionally the UK image.

```sh
python3 -B tools/setup_player.py /discs/game.gdi /games/tour --cc gcc --hd-packs
python3 -B tools/setup_player.py /discs/game.gdi /games/tour-pc --cc gcc --hd-packs --windows /discs/WDWQMRT_UK.ISO
```

For a custom set, omit `--hd-packs` and combine `--textures hd` or `--textures hd-pc` with `--clear-picture`, `--hd-movies` and `--sound hd` as needed. `--sound hd-dc` selects only the Dreamcast bank. The player also accepts `--original-picture`, `--original-movies` and `--original-sound` for one launch. See [validation](validation.md) for tested coverage and remaining limits.
