"""Build and launch a private desktop player from a release bundle or a recursive clone."""
from __future__ import annotations

import argparse
from dataclasses import asdict, dataclass
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
import zipfile

import build_dc as bd
import package_player as pkg
import portable

import hd_recipe
import movie_room
import sound_pack

VERSION = "v0.2.0"
SOUND_CHOICES = ("original", "hd", "hd-dc", "restored")
MANAGED = "omrt-player.json"
PROFILES = ("dreamcast", "detail", "full", *hd_recipe.PROFILES)


@dataclass(frozen=True)
class Settings:
    players: int = 1
    scale: int = 2
    msaa: int = 0
    wide: bool = False
    fullscreen: bool = False
    coach: bool = False
    textures: str = "dreamcast"
    clear_picture: bool = False
    sound: str = "original"
    hd_movies: bool = False

    def validate(self):
        if (type(self.players) is not int or self.players not in pkg.PLAYER_BINDINGS
                or type(self.scale) is not int or not 1 <= self.scale <= 8
                or type(self.msaa) is not int or self.msaa not in pkg.VALID_MSAA
                or self.textures not in PROFILES
                or self.sound not in SOUND_CHOICES
                or any(type(v) is not bool for v in (self.wide, self.fullscreen, self.coach,
                                                       self.clear_picture, self.hd_movies))):
            raise ValueError("Unknown player settings")
        return self


def checked_file(folder, name):
    path = folder / name
    if path.is_symlink() or path.resolve() != path or not path.is_file():
        raise ValueError(f"Expected a local copy of {name}")
    return path


def load(folder):
    root = Path(folder).resolve(strict=True)
    meta = json.loads(checked_file(root, MANAGED).read_text("utf-8"))
    if not isinstance(meta, dict) or meta.get("schema") != 1:
        raise ValueError("Unknown setup version")
    exe = checked_file(root, pkg.player_binary_name())
    for name in ("options.txt", "disc.txt", exe.name, *(["SDL3.dll"] if pkg.WINDOWS else [])):
        if bd.file_hash(checked_file(root, name)) != meta["sha256"][name]:
            raise ValueError(f"{name} changed outside Setup. Changes preserved. Use the player directly.")
    for name in (sound_pack.NAME, sound_pack.PC_NAME):
        if name in meta["sha256"] and bd.file_hash(checked_file(root, name)) != meta["sha256"][name]:
            raise ValueError(f"{name} changed. The original installation is preserved.")
    return meta, Settings(**meta["settings"]).validate()


def _write(path, text):
    if path.is_symlink() or path.resolve() != path:
        raise ValueError(f"Refusing a linked output at {path}")
    with tempfile.TemporaryDirectory(dir=path.parent) as tmp:
        f = Path(tmp) / "new"
        f.write_text(text, encoding="utf-8", newline="\n")
        f.replace(path)


def _store(root, settings, installed, version, artwork=None, *, viewer=None):
    names = ("options.txt", "play.bat" if pkg.WINDOWS else "play.sh", MANAGED)
    originals = {n: checked_file(root, n).read_bytes() for n in names if os.path.lexists(root / n)}
    modes = {n: (root / n).stat().st_mode & 0o777 for n in originals}
    try:
        if MANAGED in originals:
            # Retain only an existing viewer receipt. Saving new settings must
            # never enroll a different program left next to the player.
            viewer = json.loads(originals[MANAGED])["sha256"].get(movie_room.PROGRAM)
        _store_settings(root, settings, installed, version, artwork, viewer)
    except Exception:
        for name, value in originals.items():
            if checked_file(root, name).read_bytes() != value:
                _write(root / name, value.decode("utf8"))
                if not pkg.WINDOWS:
                    (root / name).chmod(modes[name])
        raise


def _store_settings(root, settings, installed, version, artwork, viewer=None):
    available = packs(dict(installed_textures=installed, **({"packs": artwork} if artwork is not None else {})))
    settings.validate()
    if settings.textures != "dreamcast":
        if settings.textures not in available:
            raise ValueError("The selected artwork is missing. Build it with HD Packs or add the Windows disc.")
        checked_file(root, available[settings.textures] + "/manifest.tsv")
    checked_file(root, pkg.PLAYER_BINDINGS[settings.players])
    options = pkg.format_options_txt(
        bindings_rel=pkg.PLAYER_BINDINGS[settings.players],
        wide=settings.wide, scale=settings.scale, msaa=settings.msaa, fullscreen=settings.fullscreen,
        textures_rel=available.get(settings.textures))
    if settings.clear_picture or settings.hd_movies or settings.sound != "original" or settings.textures in hd_recipe.PROFILES:
        if version == "v0.1.0":
            raise ValueError("Use a new player folder for the new picture and sound options. Keep your older player.")
        if settings.clear_picture:
            options += "--clear-picture\n"
        if settings.hd_movies:
            options += "--hd-movies\n"
        if settings.sound != "original":
            bank = sound_pack.RESTORED if settings.sound == "restored" else sound_pack.NAME
            if settings.sound == "hd" and (root / sound_pack.PC_NAME).is_file():
                bank = sound_pack.PC_NAME
            if settings.sound == "restored" and not (root / bank).is_file():
                raise ValueError("Build the optional local restored.omra first, or choose HD sound.")
            sound_pack.verify(checked_file(root, bank))
            options += f"--hd-sound\n--sound-pack {bank}\n"
    # In player mode the runtime resolves path arguments from options.txt beside the executable.
    # Keep a portable disc.txt for the launcher and use --disc so shortcuts can start in any folder.
    if checked_file(root, "disc.txt").read_text(encoding="utf8").strip() == "tracks":
        options += "--disc tracks\n"
    _write(root / "options.txt", options)
    # The regular player still works independently, even without Python.
    if pkg.WINDOWS:
        launch = '@echo off\r\nsetlocal\r\nset "OMRT_COACH=%d"\r\n"%%~dp0%s" %%*\r\n' % (
            settings.coach, pkg.player_binary_name())
        _write(root / "play.bat", launch)
    else:
        launch = ('#!/usr/bin/env sh\nset -eu\nDIR="$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)"\n'
                  f'export OMRT_COACH={int(settings.coach)}\nexec "$DIR/{pkg.player_binary_name()}" "$@"\n')
        _write(root / "play.sh", launch)
        (root / "play.sh").chmod(0o755)
    files = ["options.txt", "disc.txt", pkg.player_binary_name(), "play.bat" if pkg.WINDOWS else "play.sh"]
    if pkg.WINDOWS:
        files.append("SDL3.dll")
    if version != "v0.1.0":
        files.extend(name for name in (sound_pack.NAME, sound_pack.PC_NAME) if (root / name).is_file())
    meta = dict(schema=1, version=version, settings=asdict(settings), installed_textures=installed, packs=available,
                sha256={name: bd.file_hash(checked_file(root, name)) for name in files})
    if viewer:
        meta["sha256"][movie_room.PROGRAM] = viewer
    _write(root / MANAGED, json.dumps(meta, sort_keys=True, indent=2) + "\n")


def packs(meta):
    first = meta["installed_textures"]
    if first not in PROFILES:
        raise ValueError("Unknown installed profile")
    known = {} if first == "dreamcast" else {first: "textures"}
    more = meta.get("packs", known)
    if (not isinstance(more, dict) or not known.items() <= more.items()
            or any(k not in PROFILES[1:] or v != known.get(k, "textures-" + k)
                   for k, v in more.items())):
        raise ValueError("Unknown texture folder")
    return dict(more)


def _validate(folder):
    folder = bd.external_folder(Path(folder).resolve(strict=True))
    meta, _ = load(folder)
    script = "play.bat" if pkg.WINDOWS else "play.sh"
    if bd.file_hash(checked_file(folder, script)) != meta["sha256"][script]:
        raise ValueError(f"Custom {script} preserved. Use your launcher directly.")
    return folder, meta


def configure(folder, settings):
    folder, meta = _validate(folder)
    _store(folder, settings, meta["installed_textures"], meta["version"], packs(meta))


def disc_path(folder):
    folder = Path(folder).resolve(strict=True)
    saved = checked_file(folder, "disc.txt").read_text(encoding="utf8").strip()
    if saved == "tracks":
        return folder / saved
    if not Path(saved).is_absolute():
        raise ValueError("Unexpected disc location")
    return Path(saved)


def disc_descriptor(tracks):
    """A portable GDI for the next release, pointing only to verified local track files."""
    import disc_inputs
    rows = []
    for line in disc_inputs.EXPECTED_TOC:
        index, media, lba, _, name = line.split()
        if media == "audio":
            name = f"track{int(index):02d}.raw"
        rows.append(f"{index} {lba} {'0 2352' if media == 'audio' else '4 2048'} {name} 0")
    path = Path(tracks) / "installed.gdi"
    with path.open("x", encoding="ascii", newline="\n") as f:
        f.write(str(len(rows)) + "\n" + "\n".join(rows) + "\n")
    return path


def from_tracks(disc):
    return Path(disc).name.lower() == "disc.toc"


def reuse_tracks(source, dest):
    """Copy only verified data and CD audio to a new stage. Never write to source."""
    import disc_inputs
    source = Path(source).resolve(strict=True)
    print("Checking the previous player's 19 tracks...", flush=True)
    saved = json.loads(checked_file(source, "omrt-tracks.json").read_text(encoding="utf8"))
    original = disc_inputs._tracks(source, fresh=False)
    if saved["tracks_sha256"] != original:
        raise ValueError("The selected player's tracks changed. Use your original CHD or GDI.")
    dest.mkdir(parents=True)
    for name in original:
        with checked_file(source, name).open("rb") as src, (dest / name).open("xb") as out:
            shutil.copyfileobj(src, out, 1 << 20)
    with (dest / "disc.toc").open("x", encoding="ascii", newline="\n") as toc:
        toc.write("# number type lba frames file\n" + "\n".join(disc_inputs.EXPECTED_TOC) + "\n")
    if disc_inputs._tracks(dest, fresh=False) != original:
        raise ValueError("The copy of the installed tracks differs from the source")
    disc = disc_descriptor(dest)
    # Make the copy a self-contained, verifiable disc export. The regular
    # package builder rechecks the receipt and the boot file before building.
    sources = [bd.file_hash(disc)] + [original[r[4].name] for r in disc_inputs.gdi_rows(disc)]
    with (dest / "omrt-tracks.json").open("x", encoding="utf8") as f:
        json.dump({"source_sha256": sources, "tracks_sha256": original}, f, indent=2)
    return disc


def transfer_cards(player, stage):
    """Opt in per new installation. No scripts, settings, loose files or quick states."""
    source, dest = player / "saves", stage / "saves"
    if (not (player / MANAGED).is_file() or source.resolve() != source
            or dest.resolve() != dest or not source.is_dir() or not dest.is_dir()):
        raise ValueError("Use a previous player with its own saves folder, or turn off Copy cards.")
    copied = 0
    for letter in "ABCD":
        for slot in (1, 2):
            name = f"{letter}{slot}.bin"
            if not os.path.lexists(source / name):
                continue
            path = checked_file(source, name)
            if path.stat().st_size != 128 * 1024:
                raise ValueError(f"Unexpected size for {name}. Keep the original and check the card.")
            content = path.read_bytes()
            if len(content) != 128 * 1024:
                raise ValueError(f"{name} changed. Close the previous player first.")
            with (dest / name).open("xb") as f:
                f.write(content)
            if bd.file_hash(path) != bd.file_hash(dest / name):
                raise ValueError(f"{name} changed during transfer. Close the previous player first.")
            copied += 1
    print(f"Copied {copied} memory cards. Quick states stay with their original player.", flush=True)


def installed_image(folder, work):
    """Read the original image or address verified data tracks from private scratch."""
    import disc_inputs
    if work.parent != folder:
        raise ValueError("The temporary data map must be a child of the player folder")
    disc = disc_path(folder)
    if disc == folder / "tracks":
        print("Checking installed Dreamcast data...", flush=True)
        # Only the three data tracks are needed to read the assets.
        rows = []
        for row in disc_inputs.EXPECTED_TOC:
            index, media, lba, _, name = row.split()
            if media != "data":
                continue
            path = checked_file(folder, "tracks/" + name)
            if bd.file_hash(path) != disc_inputs.DATA_TRACK_SHA256[name]:
                raise ValueError(f"Installed {name} differs from US V1.001")
            rows.append(f'{index} {lba} 4 2048 "../tracks/{name}" 0')
        disc = work / "levels.gdi"
        disc.write_text(str(len(rows)) + "\n" + "\n".join(rows) + "\n", encoding="ascii")
    elif not disc.is_file() or disc.suffix.lower() not in (".chd", ".gdi"):
        raise ValueError("Direct disc reading requires the original disc in its saved location")
    return disc


def add_art(folder, windows, settings):
    """Build an additional pack using verified installed tracks. Never replace a pack."""
    import win_textures
    settings.validate()
    folder, meta = _validate(folder)
    available = packs(meta)
    kind = settings.textures
    art = kind != "dreamcast" and kind not in available
    audio_target = folder / sound_pack.PC_NAME
    audio = (meta["version"] != "v0.1.0" and sound_pack.is_disc(windows)
             and not os.path.lexists(audio_target))
    if not (art or audio):
        raise ValueError("These files are already available. Choose Save settings.")
    if art and kind in hd_recipe.PROFILES and meta["version"] == "v0.1.0":
        raise ValueError("Set up a new player for HD packs. Your original files are untouched.")
    if not windows and kind != "hd":
        raise ValueError("Choose the UK Windows disc or LEVEL.PKR to install this artwork.")
    windows = Path(windows).resolve(strict=True) if windows else None
    target = folder / ("textures-" + kind)
    if art and os.path.lexists(target):
        raise ValueError(f"Existing {target.name} preserved. Choose another profile.")
    with tempfile.TemporaryDirectory(prefix=".omrt-art-", dir=folder) as tmp:
        work = Path(tmp)
        disc = installed_image(folder, work)
        toolkit = bd.patched_toolkit(work)
        old = os.environ.get("KR_LIBFLAC")
        try:
            needs_flac = disc.suffix.lower() == ".chd"
            hd = art and kind in hd_recipe.PROFILES
            compiler = os.environ.get("CC") or ("clang" if pkg.WINDOWS else "cc")
            if (hd or needs_flac) and (bd.ROOT / portable.KIT_NAME).is_file():
                compiler, _, dll = portable.offline(work, needs_flac)
                if needs_flac and dll:
                    os.environ["KR_LIBFLAC"] = str(dll)
            stage, bank = work / "images", work / "sounds"
            if hd:
                stats = hd_recipe.build(disc, stage, toolkit=toolkit, compiler=compiler,
                                        windows=windows if kind == "hd-pc" else None)
            elif art:
                print("Matching Windows artwork to Dreamcast levels...", flush=True)
                stats = win_textures.build_pack(disc, windows, stage, toolkit=toolkit, detail_only=kind == "detail")
                if not stats.written_images or not any(stage.glob("*.png")):
                    raise ValueError("No usable Windows textures found. Check your Windows disc.")
            if audio:
                print("Preparing the local sound bank...", flush=True)
                sound_pack.build(disc, bank, toolkit=toolkit, windows=windows)
                sound_pack.verify(bank)
        finally:
            if old is None:
                os.environ.pop("KR_LIBFLAC", None)
            else:
                os.environ["KR_LIBFLAC"] = old
        _, current = _validate(folder)
        if current != meta or (art and os.path.lexists(target)) or (audio and os.path.lexists(audio_target)):
            raise ValueError("The installation changed during import. Preserving your files.")
        moved = []
        try:
            if art:
                stage.rename(target)
                moved.append((target, stage))
                available[kind] = target.name
            if audio:
                bank.rename(audio_target)
                moved.append((audio_target, bank))
            _store(folder, settings, meta["installed_textures"], meta["version"], available)
        except Exception:
            for dest, original in reversed(moved):
                dest.rename(original)
            raise
    return stats.written_images if art else 0


def state_path():
    base = bd.ROOT
    if (base / ".git").exists():
        base = base.parent
    return base / "omrt-last-player.json"


def last_player():
    path = state_path()
    if not path.is_file() or path.is_symlink() or path.stat().st_size > 32768:
        return None
    try:
        data = json.loads(path.read_text("utf8"))
        if (not isinstance(data, dict) or data.get("schema") != 1
                or not isinstance(data.get("player"), str) or not data["player"]):
            return None
        dest = (path.parent / data["player"]).resolve()
        if (dest / MANAGED).is_file():
            return dest
    except (OSError, ValueError, RuntimeError):
        pass
    return None


def remember(folder):
    folder = Path(folder).resolve(strict=True)
    load(folder)
    path = state_path()
    bd.external_folder(path.parent)
    existing = None
    if os.path.lexists(path):
        existing = json.loads(checked_file(path.parent, path.name).read_text("utf8"))
        if (not isinstance(existing, dict) or set(existing) != {"player", "schema"}
                or existing["schema"] != 1 or not isinstance(existing["player"], str)):
            raise ValueError("Custom setup state preserved")
    try:
        location = os.path.relpath(folder, path.parent)
    except ValueError:
        location = str(folder)
    if existing and existing["player"] == location:
        return
    _write(path, json.dumps({"schema": 1, "player": location}, indent=2) + "\n")


def launch(folder):
    folder = Path(folder).resolve()
    _, settings = load(folder)
    env = dict(os.environ, OMRT_COACH=str(int(settings.coach)))
    return subprocess.Popen([str(folder / pkg.player_binary_name())], cwd=folder, env=env)


def create(disc, folder, settings, *, windows=None, tracks=True, cache=None, download=False,
           compiler=None, sdl=None, jobs=1, bundled=False, copy_cards=False):
    """Stage alongside a new output directory. Never merge into another installation."""
    disc, dest = Path(disc).resolve(strict=True), Path(folder).absolute()
    settings.validate()
    if dest.is_symlink() or dest.resolve() != dest or (dest.exists() and (not dest.is_dir() or any(dest.iterdir()))):
        raise ValueError("Choose a new or empty player folder outside Git. Keep your previous installation.")
    prior = disc.parent.parent if from_tracks(disc) else None
    if not disc.is_file() or (not prior and disc.suffix.lower() not in (".gdi", ".chd")):
        raise ValueError("Select a US V1.001 .chd or .gdi, or a previous player's tracks/disc.toc")
    if prior and (disc.parent.name != "tracks" or dest.is_relative_to(prior) or not tracks):
        raise ValueError("Use tracks/disc.toc and a fresh folder outside the old player, with direct read off.")
    if copy_cards and not prior:
        raise ValueError("Copy cards requires the previous player's tracks/disc.toc.")
    if settings.textures in hd_recipe.PC_PROFILES and (not windows or not Path(windows).exists()):
        raise ValueError("Select your Windows ISO, LEVEL.PKR or unpacked levels for a Windows texture profile")
    if bundled and any((cache, download, compiler, sdl)):
        raise ValueError("Bundled tools cannot be combined with downloads or other build tools")
    if download and not cache:
        raise ValueError("Downloads require a separate cache folder")
    parent = bd.external_folder(dest.parent)
    if cache is not None and Path(cache).resolve().is_relative_to(dest):
        raise ValueError("Keep the tools cache separate from the new player folder")
    old = {k: os.environ.get(k) for k in ("TEMP", "TMP", "TMPDIR", "KR_LIBFLAC")}
    oldtmp = tempfile.tempdir
    with tempfile.TemporaryDirectory(prefix=".omrt-build-", dir=parent) as temp:
        work, stage = Path(temp), Path(temp) / "player"
        try:
            os.environ.update(TEMP=temp, TMP=temp, TMPDIR=temp)
            tempfile.tempdir = temp
            if bundled:
                compiler, sdl, dll = portable.offline(work, disc.suffix.lower() == ".chd")
                if dll:
                    os.environ["KR_LIBFLAC"] = str(dll)
            elif cache is not None:
                if compiler or sdl:
                    raise ValueError("Select either portable tools or an existing compiler and SDL3")
                compiler, sdl, dll = portable.prepare(cache, work, disc.suffix.lower() == ".chd", download=download)
                if dll:
                    os.environ["KR_LIBFLAC"] = str(dll)
            cc = str(compiler or os.environ.get("CC") or ("clang" if pkg.WINDOWS else "cc"))
            if not shutil.which(cc):
                raise ValueError(f"Compiler unavailable. Choose portable tools or locate {cc}.")
            if prior:
                disc = reuse_tracks(disc.parent, stage / "tracks")
            print("Checking disc and building the player...", flush=True)
            pkg.package_player(disc, stage, cc=cc, sdl=Path(sdl) if sdl else None,
                               win_source=Path(windows) if settings.textures in ("detail", "full") else None,
                               detail_only=settings.textures == "detail", extract_tracks=tracks,
                               players=settings.players, jobs=jobs, prepare_sound=True,
                               sound_source=Path(windows) if windows else None)
            if settings.textures in hd_recipe.PROFILES:
                hd_recipe.build(disc, stage / "textures", toolkit=bd.patched_toolkit(work), compiler=cc,
                                windows=windows if settings.textures == "hd-pc" else None)
            if tracks:
                _write(stage / "disc.txt", "tracks\n")
                if not prior:
                    disc_descriptor(stage / "tracks")
            if copy_cards:
                transfer_cards(prior, stage)
            if settings.textures != "dreamcast" and not any((stage / "textures").glob("*.png")):
                raise ValueError("No usable textures found. Check the source discs.")
            notes = stage / "README.txt"
            if notes.is_file():
                _write(notes, "This card describes your first setup. Use Setup for later changes.\n"
                       "Use play.bat or play.sh to include the optional practice display.\n"
                       "Picture and sound are separate in Settings. HD plays the local bank at 48 kHz.\n"
                       "Original keeps the 44.1 kHz mix. HD adds matched UK PC sounds if installed. HD-DC uses only Dreamcast audio.\n"
                       "HD Packs builds artwork from the disc and upscales movies during playback.\n"
                       "To upgrade, select tracks/disc.toc in a new Setup. Copy cards is optional.\n"
                       "Manual edits to options.txt put the player in manual mode.\n\n"
                       + notes.read_text(encoding="utf8"))
            viewer = None
            if tracks and bundled:
                print("Preparing Movie Room...", flush=True)
                viewer = bd.file_hash(movie_room.build(stage, bd.patched_toolkit(work), cc, sdl))
            _store(stage, settings, settings.textures, VERSION, viewer=viewer)
            load(stage)
            if dest.exists():
                # Windows cannot rename a directory over an empty directory.
                if dest.is_symlink() or dest.resolve() != dest or any(dest.iterdir()):
                    raise ValueError("Destination changed while building")
                dest.rmdir()
            stage.rename(dest)
        finally:
            tempfile.tempdir = oldtmp
            for key, val in old.items():
                if val is None:
                    os.environ.pop(key, None)
                else:
                    os.environ[key] = val
    load(dest)
    print("Player ready in", dest, flush=True)
    return dest


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("disc", type=Path)
    parser.add_argument("player", type=Path)
    parser.add_argument("--windows", type=Path)
    parser.add_argument("--textures", choices=PROFILES, default="dreamcast")
    parser.add_argument("--cache", type=Path, help="Use portable Windows tools from this external ZIP cache")
    parser.add_argument("--download", action="store_true", help="Allow downloading missing verified tools to --cache")
    parser.add_argument("--bundled", action="store_true", help="Use the tools in the Windows Full package offline")
    parser.add_argument("--cc")
    parser.add_argument("--sdl", type=Path)
    parser.add_argument("--direct", action="store_true", help="Read the original disc on demand to save space")
    parser.add_argument("--wide", action="store_true")
    parser.add_argument("--fullscreen", action="store_true")
    parser.add_argument("--coach", action="store_true")
    parser.add_argument("--clear-picture", action="store_true")
    parser.add_argument("--hd-movies", action="store_true", help="Upscale video directly from the movie decoder")
    parser.add_argument("--copy-cards", action="store_true", help="Copy VMU cards when upgrading from tracks/disc.toc")
    parser.add_argument("--hd-packs", action="store_true", help="Select HD textures, movies, sound and Clear")
    parser.add_argument("--sound", choices=("original", "hd", "hd-dc"), default="original")
    parser.add_argument("--msaa", type=int, choices=pkg.VALID_MSAA, default=0)
    parser.add_argument("--scale", type=int, choices=range(1, 9), default=2)
    parser.add_argument("--players", type=int, choices=range(1, 5), default=1)
    parser.add_argument("-j", "--jobs", type=int, choices=range(1, 9), default=1)
    a = parser.parse_args()
    if a.hd_packs:
        a.textures = "hd-pc" if a.windows else "hd"
        a.sound = "hd"
        a.clear_picture = a.hd_movies = True
    settings = Settings(a.players, a.scale, a.msaa, a.wide, a.fullscreen, a.coach, a.textures,
                        a.clear_picture, a.sound, a.hd_movies)
    try:
        create(a.disc, a.player, settings, windows=a.windows, tracks=not a.direct, cache=a.cache,
               download=a.download, compiler=a.cc, sdl=a.sdl, jobs=a.jobs, bundled=a.bundled, copy_cards=a.copy_cards)
    except (OSError, ValueError, KeyError, RuntimeError, zipfile.BadZipFile, subprocess.SubprocessError) as exc:
        parser.exit(1, f"setup: {exc}\n")


if __name__ == "__main__":
    main()
