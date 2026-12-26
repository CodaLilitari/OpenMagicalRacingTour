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

VERSION = "v0.1.0"
MANAGED = "omrt-player.json"
PROFILES = ("dreamcast", "detail", "full")


@dataclass(frozen=True)
class Settings:
    players: int = 1
    scale: int = 2
    msaa: int = 0
    wide: bool = False
    fullscreen: bool = False
    coach: bool = False
    textures: str = "dreamcast"

    def validate(self):
        if (type(self.players) is not int or self.players not in pkg.PLAYER_BINDINGS
                or type(self.scale) is not int or not 1 <= self.scale <= 8
                or type(self.msaa) is not int or self.msaa not in pkg.VALID_MSAA
                or self.textures not in PROFILES
                or any(type(v) is not bool for v in (self.wide, self.fullscreen, self.coach))):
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
    return meta, Settings(**meta["settings"]).validate()


def _write(path, text):
    if path.is_symlink() or path.resolve() != path:
        raise ValueError(f"Refusing a linked output at {path}")
    with tempfile.TemporaryDirectory(dir=path.parent) as tmp:
        f = Path(tmp) / "new"
        f.write_text(text, encoding="utf-8", newline="\n")
        f.replace(path)


def _store(root, settings, installed, version, artwork=None):
    names = ("options.txt", "play.bat" if pkg.WINDOWS else "play.sh", MANAGED)
    originals = {n: checked_file(root, n).read_bytes() for n in names if os.path.lexists(root / n)}
    modes = {n: (root / n).stat().st_mode & 0o777 for n in originals}
    try:
        _store_settings(root, settings, installed, version, artwork)
    except Exception:
        for name, value in originals.items():
            if checked_file(root, name).read_bytes() != value:
                _write(root / name, value.decode("utf8"))
                if not pkg.WINDOWS:
                    (root / name).chmod(modes[name])
        raise


def _store_settings(root, settings, installed, version, artwork):
    available = packs(dict(installed_textures=installed, **({"packs": artwork} if artwork is not None else {})))
    settings.validate()
    if settings.textures != "dreamcast":
        if settings.textures not in available:
            raise ValueError("This texture profile is missing. Select your Windows disc to add it.")
        checked_file(root, available[settings.textures] + "/manifest.tsv")
    checked_file(root, pkg.PLAYER_BINDINGS[settings.players])
    options = pkg.format_options_txt(
        bindings_rel=pkg.PLAYER_BINDINGS[settings.players],
        wide=settings.wide, scale=settings.scale, msaa=settings.msaa, fullscreen=settings.fullscreen,
        textures_rel=available.get(settings.textures))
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
    meta = dict(schema=1, version=version, settings=asdict(settings), installed_textures=installed, packs=available,
                sha256={name: bd.file_hash(checked_file(root, name)) for name in files})
    _write(root / MANAGED, json.dumps(meta, sort_keys=True, indent=2) + "\n")


def packs(meta):
    first = meta["installed_textures"]
    if first not in PROFILES:
        raise ValueError("Unknown installed profile")
    known = {} if first == "dreamcast" else {first: "textures"}
    more = meta.get("packs", known)
    if (not isinstance(more, dict) or not known.items() <= more.items()
            or any(k not in ("detail", "full") or v != known.get(k, "textures-" + k)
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


def add_art(folder, windows, settings):
    """Build an additional pack using verified installed tracks. Never replace a pack."""
    import disc_inputs
    import win_textures
    settings.validate()
    folder, meta = _validate(folder)
    available = packs(meta)
    kind = settings.textures
    if kind == "dreamcast" or kind in available:
        raise ValueError("This artwork is already available. Choose Save settings.")
    if not windows:
        raise ValueError("Choose the UK Windows disc or LEVEL.PKR to install this artwork.")
    windows = Path(windows).resolve(strict=True)
    target = folder / ("textures-" + kind)
    if os.path.lexists(target):
        raise ValueError(f"Existing {target.name} preserved. Choose another profile.")
    disc = disc_path(folder)
    with tempfile.TemporaryDirectory(prefix=".omrt-art-", dir=folder) as tmp:
        work = Path(tmp)
        if disc == folder / "tracks":
            print("Checking installed Dreamcast data...", flush=True)
            # Only the three data tracks are needed to locate matching artwork.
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
        toolkit = bd.patched_toolkit(work)
        old = os.environ.get("KR_LIBFLAC")
        try:
            if disc.suffix.lower() == ".chd" and (bd.ROOT / portable.KIT_NAME).is_file():
                _, _, dll = portable.offline(work, True)
                os.environ["KR_LIBFLAC"] = str(dll)
            print("Matching Windows artwork to Dreamcast levels...", flush=True)
            stage = work / "images"
            stats = win_textures.build_pack(disc, windows, stage, toolkit=toolkit, detail_only=kind == "detail")
            if not stats.written_images or not any(stage.glob("*.png")):
                raise ValueError("No usable Windows textures found. Check your Windows disc.")
        finally:
            if old is None:
                os.environ.pop("KR_LIBFLAC", None)
            else:
                os.environ["KR_LIBFLAC"] = old
        _, current = _validate(folder)
        if current != meta or os.path.lexists(target):
            raise ValueError("The installation changed while matching artwork. Preserving your files.")
        stage.rename(target)
        available[kind] = target.name
        try:
            _store(folder, settings, meta["installed_textures"], meta["version"], available)
        except Exception:
            target.rename(stage)
            raise
    return stats.written_images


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
           compiler=None, sdl=None, jobs=1, bundled=False):
    """Stage alongside a new output directory. Never merge into another installation."""
    disc, dest = Path(disc).resolve(strict=True), Path(folder).absolute()
    settings.validate()
    if dest.is_symlink() or dest.resolve() != dest or (dest.exists() and (not dest.is_dir() or any(dest.iterdir()))):
        raise ValueError("Choose a new or empty player folder outside Git. Keep your previous installation.")
    if not disc.is_file() or disc.suffix.lower() not in (".gdi", ".chd"):
        raise ValueError("Select a Dreamcast US V1.001 .chd or .gdi file")
    if settings.textures != "dreamcast" and (not windows or not Path(windows).exists()):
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
            print("Checking disc and building the player...", flush=True)
            pkg.package_player(disc, stage, cc=cc, sdl=Path(sdl) if sdl else None,
                               win_source=Path(windows) if settings.textures != "dreamcast" else None,
                               detail_only=settings.textures == "detail", extract_tracks=tracks,
                               players=settings.players, jobs=jobs)
            if tracks:
                _write(stage / "disc.txt", "tracks\n")
            if settings.textures != "dreamcast" and not any((stage / "textures").glob("*.png")):
                raise ValueError("No usable Windows textures found. Check both discs.")
            notes = stage / "README.txt"
            if notes.is_file():
                _write(notes, "This card describes your first setup. Use Setup for later changes.\n"
                       "Use play.bat or play.sh to include the optional practice display.\n"
                       "Manual edits to options.txt put the player in manual mode.\n\n"
                       + notes.read_text(encoding="utf8"))
            _store(stage, settings, settings.textures, VERSION)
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
    parser.add_argument("--msaa", type=int, choices=pkg.VALID_MSAA, default=0)
    parser.add_argument("--scale", type=int, choices=range(1, 9), default=2)
    parser.add_argument("--players", type=int, choices=range(1, 5), default=1)
    parser.add_argument("-j", "--jobs", type=int, choices=range(1, 9), default=1)
    a = parser.parse_args()
    settings = Settings(a.players, a.scale, a.msaa, a.wide, a.fullscreen, a.coach, a.textures)
    try:
        create(a.disc, a.player, settings, windows=a.windows, tracks=not a.direct, cache=a.cache,
               download=a.download, compiler=a.cc, sdl=a.sdl, jobs=a.jobs, bundled=a.bundled)
    except (OSError, ValueError, KeyError, RuntimeError, zipfile.BadZipFile, subprocess.SubprocessError) as exc:
        parser.exit(1, f"setup: {exc}\n")


if __name__ == "__main__":
    main()
