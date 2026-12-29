"""Watch the original US disc's movies independently of any race or memory card."""

from __future__ import annotations

import argparse
import hashlib
import os
from pathlib import Path
import shlex
import subprocess
import tempfile

import build_dc as bd
import disc_inputs

PROGRAM = "MovieRoom.exe" if os.name == "nt" else "MovieRoom"

# US V1.001 ISO directory extents, relative to track 19 (LBA 286244).
# The order is shared with the Windows chooser. The backup is never substituted
# into the game. Only the checked track is inherited by the viewer.
FILMS = {
    "logos": ("Opening logos", 51618, 29061120),
    "credits": ("End credits", 24943, 54630400),
    "english": ("English intro", 97300, 49549312),
    "french": ("French intro", 127971, 49545216),
    "german": ("German intro", 158633, 49545216),
    "italian": ("Italian intro", 189618, 49545216),
    "spanish": ("Spanish intro", 237338, 49545216),
    "backup": ("English folder - VINTRO.BAK", 73401, 48945152),
}


def build(folder, toolkit, compiler, sdl=None):
    """Compile the separate viewer with the same film decoder as the player."""
    folder = bd.external_folder(folder)
    target = folder / PROGRAM
    if os.path.lexists(target):
        raise ValueError("The Movie Room destination is occupied.")
    rt = toolkit / "runtime"
    flags = []
    if sdl:
        prefix = Path(sdl) / "x86_64-w64-mingw32"
        flags = ["-I", str(prefix / "include"), "-L", str(prefix / "lib"), "-lSDL3",
                 "-Wl,--no-insert-timestamp", "-s"]
    else:
        flags = shlex.split(subprocess.run(["pkg-config", "--cflags", "--libs", "sdl3"],
                                           capture_output=True, check=True, text=True, timeout=30).stdout)
    cmd = [str(compiler), "-std=c11", "-O2", "-I", str(rt / "include"),
           str(Path(__file__).with_suffix(".c")), str(rt / "src/kr_film.c"),
           str(rt / "lib/kr_mpeg.c"), "-o", str(target), *flags, "-lm"]
    subprocess.run(cmd, cwd=folder, check=True, timeout=180,
                   env=dict(os.environ, TMPDIR=str(folder), TMP=str(folder), TEMP=str(folder)))
    return target


def check_program(folder, meta):
    import setup_player as setup
    program = setup.checked_file(folder, PROGRAM)
    if bd.file_hash(program) != meta["sha256"].get(PROGRAM):
        raise ValueError("Movie Room has changed. Keep the player and install in another folder.")
    return program


def watch(folder, key, *, temporary=False):
    import setup_player as setup
    if not isinstance(key, str) or key not in FILMS:
        raise ValueError("Choose a film from the Movie Room.")
    folder = Path(folder).resolve(strict=True)
    meta, settings = setup.load(folder)
    if setup.disc_path(folder) != folder / "tracks":
        raise ValueError("Movie Room needs a player with extracted tracks.")
    label, sector, length = FILMS[key]
    print(f"Checking the original for {label}...", flush=True)
    track = setup.checked_file(folder, "tracks/track19.iso")
    with track.open("rb") as f:
        digest = hashlib.sha256()
        for block in iter(lambda: f.read(1 << 20), b""):
            digest.update(block)
        if digest.hexdigest() != disc_inputs.DATA_TRACK_SHA256["track19.iso"]:
            raise ValueError("The movie track has changed. Use a verified US V1.001 installation.")
        f.seek(0)

        def play(exe):
            print(f"Playing {label}. Press Esc in the movie window to return.", flush=True)
            flags = [] if settings.sound == "original" else ["--hd-sound"]
            subprocess.run([str(exe), str(sector * 2048), str(length), label, *flags],
                           stdin=f, cwd=exe.parent, check=True)

        if PROGRAM in meta["sha256"]:
            play(check_program(folder, meta))
        elif temporary:
            with tempfile.TemporaryDirectory(dir=bd.external_folder(folder.parent)) as tmp:
                work = Path(tmp)
                play(build(work, bd.patched_toolkit(work), os.environ.get("CC") or "cc"))
        else:
            raise ValueError("Choose a player made with Windows Full v0.2.0 or newer for Movie Room.")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("player", type=Path, help="An extracted player folder")
    parser.add_argument("film", choices=FILMS)
    args = parser.parse_args()
    try:
        watch(args.player, args.film, temporary=os.name != "nt")
    except (OSError, ValueError, subprocess.SubprocessError) as error:
        parser.error(str(error))
