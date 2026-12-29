#!/usr/bin/env python3
"""Build the native Dreamcast port from your own disc image, for development.

    python tools/build_dc.py game.gdi WORK [--cc gcc] [-j 2] [--play] [--play-only] [--baseline]

The game's own code is recompiled from your disc. By default its Dreamcast libraries are replaced
by the ones in `native/`, and its camera by the one in `cleanroom/`. Pass `--baseline` to build
everything as it is on the disc for side-by-side comparison.

WORK is a folder outside any Git checkout. It gets:

    WORK/katana-recomp   the toolkit with patches/katana-recomp applied
    WORK/tracks          verified data tracks, disc.toc and all 16 CDDA tracks (trackNN.raw)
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
import os
import subprocess
import sys
import tempfile
from pathlib import Path

from disc_inputs import file_hash, prepare_tracks

ROOT = Path(__file__).resolve().parents[1]
BUILD = "dreamcast-us"
PLAY_NAME = "OpenMagicalRacingTour"
DISC_NAME = "Walt Disney World Quest: Magical Racing Tour (USA V1.001)"

NATIVE_FAMILIES = (
    ("native/backup-us-v1.001.csv", "native/mrt_backup.c"),
    ("native/files-us-v1.001.csv", "native/mrt_files.c"),
    ("native/maple-us-v1.001.csv", "native/mrt_maple.c"),
    ("native/sound-us-v1.001.csv", "native/mrt_sound.c"),
    ("native/movies-us-v1.001.csv", "native/mrt_movies.c"),
    ("native/graphics-us-v1.001.csv", "native/mrt_graphics.c"),
    ("native/console-us-v1.001.csv", "native/mrt_console.c"),
)
# New C for the game itself (cleanroom/README.md), and the file that connects it to the player
CLEAN_ROOM_TABLE = "cleanroom/routines-us-v1.001.csv"
CLEAN_ROOM_HOST = "native/mrt_sight.c"
WIDE_LIMITS = "native/wide-us-v1.001.csv"            # what mrt_sight.c changes for a wider picture


def run(*command, **options):
    print("+", " ".join(str(part) for part in command), flush=True)
    subprocess.run([str(part) for part in command], check=True, **options)


def expected_boot_hash():
    builds = json.loads((ROOT / "data/known-files.json").read_text(encoding="utf-8"))["builds"]
    return next(build["boot_file"]["sha256"] for build in builds if build["id"] == BUILD)


def _git(root: Path, *args: str) -> bytes:
    return subprocess.check_output(["git", "-C", str(root), *args], timeout=60)


def bundled_toolkit():
    """Read-only release bundle. Reject mismatched patches, missing and extra toolkit sources."""
    manifest = ROOT / "omrt-source.json"
    if not manifest.is_file():
        return None
    if manifest.is_symlink() or (ROOT / ".git").exists():
        raise ValueError("expected an extracted release folder")
    data = json.loads(manifest.read_text(encoding="utf-8"))
    source = ROOT / "katana-recomp"
    if (not source.is_dir() or source.is_symlink() or source.resolve() != source
            or not isinstance(data, dict) or data.get("schema") != 1):
        raise ValueError("invalid source bundle")
    if data.get("patches_sha256") != patch_hashes():
        raise ValueError("release patches changed. Extract a fresh bundle")
    expected = data.get("toolkit_files")
    if not isinstance(expected, dict) or "tools/headless.py" not in expected or "tools/play.py" not in expected:
        raise ValueError("incomplete release manifest")
    actual = {}
    for p in source.rglob("*"):
        if p.is_symlink() or p.resolve() != p:
            raise ValueError("linked release toolkit path")
        if p.is_file() and not (p.suffix == ".pyc" and p.parent.name == "__pycache__"):
            actual[p.relative_to(source).as_posix()] = file_hash(p)
    if expected != actual:
        raise ValueError("release toolkit changed. Extract a fresh bundle")
    return {"katana_recomp_commit": data["katana_recomp_commit"], "patches_sha256": data["patches_sha256"]}


def patch_hashes():
    return {p.name: file_hash(p) for p in sorted((ROOT / "patches/katana-recomp").glob("*.patch"))}


def toolkit_inputs() -> dict:
    bundled = bundled_toolkit()
    if bundled is not None:
        return bundled
    source = ROOT / "katana-recomp"
    if not (source / "tools/headless.py").is_file():
        raise ValueError("katana-recomp is missing. Run git submodule update --init")
    return {
        "katana_recomp_commit": _git(source, "rev-parse", "--verify", "HEAD").decode().strip(),
        "patches_sha256": patch_hashes(),
    }


def _toolkit_state(target: Path) -> dict:
    if target.is_symlink() or not (target / ".git").is_dir() or target.resolve() != target.parent.resolve() / target.name:
        raise ValueError(f"expected an independent toolkit clone at {target}")
    extra = _git(target, "ls-files", "--others", "--exclude-standard", "-z")
    if extra:
        raise ValueError(f"{target} has untracked files. Use a fresh work directory")
    diff = _git(target, "diff", "--no-ext-diff", "--no-textconv", "--binary", "--full-index", "HEAD", "--")
    return {
        "head": _git(target, "rev-parse", "--verify", "HEAD").decode().strip(),
        "changes_sha256": hashlib.sha256(diff).hexdigest(),
    }


def patched_toolkit(work: Path) -> Path:
    """Reuse only the exact submodule revision, ordered patches and resulting source tree."""
    source, target = ROOT / "katana-recomp", work / "katana-recomp"
    stamp = work / "omrt-toolkit.json"
    inputs = toolkit_inputs()
    if (ROOT / "omrt-source.json").is_file():
        if os.path.lexists(target) or os.path.lexists(stamp):
            raise ValueError("use a fresh workspace for this release bundle")
        return source
    if target.exists() or target.is_symlink() or stamp.exists() or stamp.is_symlink():
        problem = f"{work} has a stale or incomplete toolkit. Use a fresh work directory"
        if not stamp.is_file() or stamp.is_symlink() or not target.is_dir():
            raise ValueError(problem)
        saved = json.loads(stamp.read_text(encoding="utf-8"))
        if saved != {"inputs": inputs, "tree": _toolkit_state(target)}:
            raise ValueError(problem)
        print(f"verified toolkit in {target}")
        return target
    run("git", "clone", "--config", "core.autocrlf=false", "--quiet", "--no-hardlinks", source, target, timeout=120)
    for name in inputs["patches_sha256"]:
        run("git", "-C", target, "apply", "--index", ROOT / "patches/katana-recomp" / name, timeout=60)
    tree = _toolkit_state(target)
    if tree["head"] != inputs["katana_recomp_commit"] or inputs != toolkit_inputs():
        raise ValueError("toolkit or patch set changed during preparation. Use a fresh work directory")
    with stamp.open("x", encoding="utf-8") as out:
        json.dump({"inputs": inputs, "tree": tree}, out, indent=2)
    return target


def runner_metadata(runner: Path, boot: Path, mode: str, inputs: dict) -> dict:
    return dict(inputs, mode=mode, runner_sha256=file_hash(runner), boot_sha256=file_hash(boot))


def baseline_metadata(runner: Path, boot: Path) -> dict:
    """Reject stale, unlabelled and native binaries before overwriting any reference."""
    sidecar = runner.with_name("omrt-build.json")
    if not sidecar.is_file():
        raise ValueError("--update needs a runner from build_dc.py --baseline with omrt-build.json")
    saved = json.loads(sidecar.read_text(encoding="utf-8"))
    inputs = toolkit_inputs()
    if saved != runner_metadata(runner, boot, "baseline", inputs):
        raise ValueError("runner, boot or toolkit does not match the current baseline build metadata")
    return {"katana_recomp_commit": inputs["katana_recomp_commit"],
            "toolkit_patch": ", ".join(inputs["patches_sha256"]),
            "patches_sha256": inputs["patches_sha256"], "runner_sha256": saved["runner_sha256"]}


def external_folder(folder: Path | str) -> Path:
    """Reject Git trees even when an output passes through a linked directory."""
    raw = Path(os.path.abspath(str(folder)))
    resolved = Path(folder).resolve()
    for candidate in (raw, resolved):
        for parent in (candidate, *candidate.parents):
            if parent.name.casefold() == ".git" or os.path.lexists(parent / ".git"):
                raise ValueError(f"{resolved} is inside a Git checkout. Choose a folder outside it.")
    resolved.mkdir(parents=True, exist_ok=True)
    return resolved


def work_subdir(parent: Path, name: str) -> Path:
    """Only use a direct child of the intended output for generated files."""
    path = parent / name
    if path.is_symlink() or path.resolve() != parent.resolve() / name:
        raise ValueError(f"refusing a linked build directory at {path}")
    return external_folder(path)


def verified_boot(image: Path, tools: Path, work: Path) -> Path:
    """Always check this input, including with --keep-build. Never extract on top of old files."""
    boot = work / "boot/1ST_READ.BIN"
    expected = expected_boot_hash()
    with tempfile.TemporaryDirectory(prefix=".boot-", dir=work) as tmp:
        run(sys.executable, "-B", tools / "dcdisc.py", "extract", image, tmp, "/1ST_READ.BIN", timeout=300)
        fresh = Path(tmp) / boot.name
        if file_hash(fresh) != expected:
            raise ValueError(f"1ST_READ.BIN SHA-256 mismatch. Expected {DISC_NAME}")
        if boot.parent.is_symlink() or boot.parent.resolve() != work.resolve() / "boot" or boot.is_symlink():
            raise ValueError(f"refusing a linked boot path at {boot}")
        if boot.exists():
            if file_hash(boot) != expected:
                raise ValueError(f"stale boot file at {boot}. Choose a fresh work directory")
        else:
            boot.parent.mkdir(exist_ok=True)
            with fresh.open("rb") as src, boot.open("xb") as out:
                out.write(src.read())
    return boot


def new_binary(builds: Path, previous: set[Path], stem: str) -> Path:
    """Ignore all runners present before this build, including ones with future times."""
    outputs = [path for folder in builds.glob("kr-headless-*") if folder not in previous
               for path in (folder / stem, folder / (stem + ".exe")) if path.is_file()]
    if len(outputs) != 1:
        raise ValueError(f"expected one new {stem} under {builds}, found {len(outputs)}")
    return outputs[0]


def native_build_flags(clean_room: bool = True) -> list[str]:
    """Return --overrides and --native CLI arguments for the native libraries and cleanroom/."""
    flags: list[str] = []
    for table_rel, src_rel in NATIVE_FAMILIES:
        table = ROOT / table_rel
        src = ROOT / src_rel
        if not table.is_file() or not src.is_file():
            raise ValueError(f"incomplete native library family: {table_rel}, {src_rel}")
        flags.extend(["--overrides", str(table), "--native", str(src)])
    if clean_room:
        table, host, limits = (ROOT / name for name in (CLEAN_ROOM_TABLE, CLEAN_ROOM_HOST, WIDE_LIMITS))
        sources = sorted((ROOT / "cleanroom").glob("*.c"))
        if not table.is_file() or not host.is_file() or not limits.is_file() or not sources:
            raise ValueError("incomplete cleanroom/ or its host file")
        flags.extend(["--overrides", str(table), "--overrides", str(limits)])
        for src in (*sources, host):
            flags.extend(["--native", str(src)])
    return flags


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("image", type=Path, help="your GDI or CHD")
    parser.add_argument("work", type=Path)
    parser.add_argument("--cc", default=os.environ.get("CC", "clang" if os.name == "nt" else "gcc"))
    parser.add_argument("-j", "--jobs", type=int, default=2)
    mode = parser.add_mutually_exclusive_group()
    mode.add_argument("--native", action="store_true", help="build with native/ and cleanroom/ (default)")
    mode.add_argument("--baseline", action="store_true", help="build everything as it is on the disc, without native/ or cleanroom/")
    parser.add_argument("--no-cleanroom", action="store_true", help="with native/, but keep the camera from the disc")
    parser.add_argument("--play", action="store_true", help="also extract CDDA audio and build the SDL3 window player (kr_play)")
    parser.add_argument("--play-only", action="store_true", help="extract CDDA audio and build only kr_play (skip kr_headless)")
    parser.add_argument("--sdl", type=Path, help="optional SDL3 archive or install prefix passed to katana-recomp/tools/play.py")
    args = parser.parse_args()
    if args.jobs < 1:
        parser.error("-j/--jobs must be at least 1")
    work = external_folder(args.work)
    toolkit = patched_toolkit(work)
    tools, python = toolkit / "tools", (sys.executable, "-B")
    boot = verified_boot(args.image, tools, work)
    prepare_tracks(args.image, tools, work / "tracks")
    builds = work_subdir(work, "builds")
    extra_flags = [] if args.baseline else native_build_flags(clean_room=not args.no_cleanroom)
    if not args.play_only:
        previous = set(builds.glob("kr-headless-*"))
        if toolkit == ROOT / "katana-recomp":
            # The bundled toolkit is verified in place and has no work-directory stamp.
            inputs = toolkit_inputs()
        else:
            inputs = json.loads((work / "omrt-toolkit.json").read_text(encoding="utf-8"))["inputs"]
        run(
            *python, tools / "headless.py", boot, "--disc", work / "tracks", "--scratch", work / "builds",
            "--cc", args.cc, "-j", str(min(args.jobs, 4)), *extra_flags, "--build-only",
        )
        runner = new_binary(builds, previous, "kr_headless")
        mode = "baseline" if args.baseline else "libraries" if args.no_cleanroom else "native"
        with runner.with_name("omrt-build.json").open("x", encoding="utf-8") as out:
            json.dump(runner_metadata(runner, boot, mode, inputs), out, indent=2)
        print(f"\nHeadless runner: {runner}\nTry: KR_DISC={work / 'tracks'} KR_TIMEOUT=60 {runner} {boot}")
    if args.play or args.play_only:
        play_cmd = [
            *python, tools / "play.py", boot, "--scratch", work / "builds",
            "--cc", args.cc, "-j", str(min(args.jobs, 8)),
            "--name", PLAY_NAME, "--disc-name", DISC_NAME,
            *extra_flags,
        ]
        if args.sdl:
            play_cmd.extend(["--sdl", args.sdl])
        previous = set(builds.glob("kr-headless-*"))
        run(*play_cmd)
        player = new_binary(builds, previous, "kr_play")
        print(f"\nLive player: {player}\nTry: {player} {work / 'tracks'}")
    return 0


if __name__ == "__main__":
    try:
        sys.exit(main())
    except (ValueError, OSError, subprocess.SubprocessError) as exc:
        sys.exit(f"build_dc: {exc}")
