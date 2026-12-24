#!/usr/bin/env python3
"""Build the recompiled Dreamcast version from your own disc image, for development.

    python tools/build_dc.py game.gdi WORK [--cc gcc] [-j 2]

WORK is a folder outside any Git checkout. It gets:

    WORK/katana-recomp   the toolkit with patches/katana-recomp applied
    WORK/tracks          the disc's data tracks as 2048-byte sectors, and disc.toc
    WORK/boot            1ST_READ.BIN
    WORK/builds          the generated C and the runner

All of that but the toolkit comes from the game: keep it to yourself. The build takes about a
minute and a half on two cores. At the end the command for a headless run is printed.
Needs Python 3.10+, Git, and GCC or Clang.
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
    parser.add_argument("-j", "--jobs", default="2")
    args = parser.parse_args()
    work = args.work.resolve()
    if any((parent / ".git").exists() for parent in (work, *work.parents)):
        raise SystemExit(f"{work} is inside a Git checkout. Choose a folder outside it.")
    work.mkdir(parents=True, exist_ok=True)
    toolkit = patched_toolkit(work)
    tools, python = toolkit / "tools", (sys.executable, "-B")
    boot = work / "boot/1ST_READ.BIN"
    if not (work / "tracks/disc.toc").is_file():
        run(*python, tools / "dcdisc.py", "tracks", args.image, work / "tracks")
    if not boot.is_file():
        run(*python, tools / "dcdisc.py", "extract", args.image, work / "boot", "/1ST_READ.BIN")
    if hashlib.sha256(boot.read_bytes()).hexdigest() != expected_boot_hash():
        raise SystemExit("this is not the US Dreamcast release (T36804N V1.001); see data/known-files.json")
    (work / "builds").mkdir(exist_ok=True)
    run(*python, tools / "headless.py", boot, "--disc", work / "tracks", "--scratch", work / "builds",
        "--cc", args.cc, "-j", args.jobs, "--build-only")
    runners = sorted((work / "builds").glob("kr-headless-*/kr_headless*"), key=lambda p: p.stat().st_mtime)
    runner = next(p for p in reversed(runners) if p.name in ("kr_headless", "kr_headless.exe"))
    print(f"\nRunner: {runner}\nTry: KR_DISC={work / 'tracks'} KR_TIMEOUT=60 {runner} {boot}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
