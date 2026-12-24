#!/usr/bin/env python3
"""Build the recompiled Dreamcast version from your own disc image, for development.

    python tools/build_dc.py game.gdi WORK [--cc gcc] [-j 2] [--play] [--play-only]

WORK is a folder outside any Git checkout. It gets:

    WORK/katana-recomp   the toolkit with patches/katana-recomp applied
    WORK/tracks          the disc's data tracks as 2048-byte sectors, disc.toc, and (with
                         --play or --play-only) CDDA audio tracks (trackNN.raw)
    WORK/boot            1ST_READ.BIN
    WORK/builds          the generated C and the runner(s)

All of that but the toolkit comes from the game: keep it to yourself. The build takes about a
minute on four cores. At the end the commands to run are printed.
Needs Python 3.10+, Git, and GCC or Clang (plus SDL3 for --play / --play-only).
"""

from __future__ import annotations

import argparse
import hashlib
import json
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
BUILD = "dreamcast-us"
PLAY_NAME = "OpenMagicalRacingTour"
DISC_NAME = "Walt Disney World Quest: Magical Racing Tour (USA V1.001)"


def run(*command, **options):
    print("+", " ".join(str(part) for part in command), flush=True)
    subprocess.run([str(part) for part in command], check=True, **options)


def expected_boot_hash():
    builds = json.loads((ROOT / "data/known-files.json").read_text(encoding="utf-8"))["builds"]
    return next(build["boot_file"]["sha256"] for build in builds if build["id"] == BUILD)


def patched_toolkit(work):
    """A clone of the submodule with this repository's patches, made once."""
    source, target = ROOT / "katana-recomp", work / "katana-recomp"
    if not (source / "tools/headless.py").is_file():
        raise SystemExit("katana-recomp is missing: run `git submodule update --init`")
    if target.exists():
        print(f"using {target} as it is")
        return target
    run("git", "clone", "--quiet", "--no-hardlinks", source, target)
    for patch in sorted((ROOT / "patches/katana-recomp").glob("*.patch")):
        run("git", "-C", target, "apply", "--index", patch)
    return target


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("image", type=Path, help="your GDI or CHD")
    parser.add_argument("work", type=Path)
    parser.add_argument("--cc", default="gcc")
    parser.add_argument("-j", "--jobs", type=int, default=2)
    parser.add_argument("--play", action="store_true", help="also extract CDDA audio and build the SDL3 window player (kr_play)")
    parser.add_argument("--play-only", action="store_true", help="extract CDDA audio and build only kr_play (skip kr_headless)")
    parser.add_argument("--sdl", type=Path, help="optional SDL3 archive or install prefix passed to katana-recomp/tools/play.py")
    args = parser.parse_args()
    if args.jobs < 1:
        parser.error("-j/--jobs must be at least 1")
    work = args.work.resolve()
    if any((parent / ".git").exists() for parent in (work, *work.parents)):
        raise SystemExit(f"{work} is inside a Git checkout. Choose a folder outside it.")
    work.mkdir(parents=True, exist_ok=True)
    toolkit = patched_toolkit(work)
    tools, python = toolkit / "tools", (sys.executable, "-B")
    boot = work / "boot/1ST_READ.BIN"
    if not (work / "tracks/disc.toc").is_file():
        run(*python, tools / "dcdisc.py", "tracks", args.image, work / "tracks")
    if (args.play or args.play_only) and not any((work / "tracks").glob("track*.raw")):
        run(*python, tools / "dcdisc.py", "audio", args.image, work / "tracks")
    if not boot.is_file():
        run(*python, tools / "dcdisc.py", "extract", args.image, work / "boot", "/1ST_READ.BIN")
    if hashlib.sha256(boot.read_bytes()).hexdigest() != expected_boot_hash():
        raise SystemExit("this is not the US Dreamcast release (T36804N V1.001); see data/known-files.json")
    (work / "builds").mkdir(exist_ok=True)
    if not args.play_only:
        run(*python, tools / "headless.py", boot, "--disc", work / "tracks", "--scratch", work / "builds",
            "--cc", args.cc, "-j", str(min(args.jobs, 4)), "--build-only")
        runners = sorted((work / "builds").glob("kr-headless-*/kr_headless*"), key=lambda p: p.stat().st_mtime)
        runner = next(p for p in reversed(runners) if p.name in ("kr_headless", "kr_headless.exe"))
        print(f"\nHeadless runner: {runner}\nTry: KR_DISC={work / 'tracks'} KR_TIMEOUT=60 {runner} {boot}")
    if args.play or args.play_only:
        play_cmd = [*python, tools / "play.py", boot, "--scratch", work / "builds",
                    "--cc", args.cc, "-j", str(min(args.jobs, 8)),
                    "--name", PLAY_NAME, "--disc-name", DISC_NAME]
        if args.sdl:
            play_cmd.extend(["--sdl", args.sdl])
        run(*play_cmd)
        players = sorted((work / "builds").glob("kr-headless-*/kr_play*"), key=lambda p: p.stat().st_mtime)
        player = next(p for p in reversed(players) if p.name in ("kr_play", "kr_play.exe"))
        print(f"\nLive player: {player}\nTry: {player} {work / 'tracks'}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
