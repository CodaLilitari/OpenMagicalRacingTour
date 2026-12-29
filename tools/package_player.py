#!/usr/bin/env python3
"""One-command player build and packaging tool for OpenMagicalRacingTour.

    python3 tools/package_player.py game.gdi OUT_DIR [options]

Builds the SDL3/OpenGL player (`OpenMagicalRacingTour`) from your own verified Dreamcast
US V1.001 disc image (.gdi or .chd) with `patches/katana-recomp/` applied, and assembles
a self-contained player folder OUTSIDE any Git checkout containing:

    OUT_DIR/OpenMagicalRacingTour   the compiled player executable (+ SDL3.dll on Windows)
    OUT_DIR/options.txt             display, bindings, saves, states, and optional textures
    OUT_DIR/disc.txt                path to your disc image (or OUT_DIR/tracks)
    OUT_DIR/bindings/               1P, 2P, 3P, and 4P keyboard + gamepad profiles
    OUT_DIR/saves/                  Dreamcast VMU memory unit folder (--memory saves)
    OUT_DIR/states/                 quick save-state folder (--states states)
    OUT_DIR/textures/               optional Windows texture pack (with --win-iso)
    OUT_DIR/play.sh / play.bat      convenience launcher
    OUT_DIR/README.txt              quick-start player card

Keep OUT_DIR private: it contains code translated from your disc (and optional textures).
Standard library only, Python 3.10+.
"""

from __future__ import annotations

import argparse
import os
from pathlib import Path
import shutil
import stat
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(Path(__file__).resolve().parent))
import build_dc  # noqa: E402
import win_textures  # noqa: E402

WINDOWS = os.name == "nt"
PLAY_NAME = build_dc.PLAY_NAME
DISC_NAME = build_dc.DISC_NAME

PLAYER_BINDINGS = {
    1: "bindings/keyboard.txt",
    2: "bindings/2p-keyboard-pad.txt",
    3: "bindings/3p.txt",
    4: "bindings/4p.txt",
}

VALID_MSAA = (0, 2, 4, 8)


class PackageError(RuntimeError):
    """Actionable error during player build or packaging."""


def outside_checkouts(folder: Path | str) -> Path:
    """Resolve and create folder, refusing any path inside a Git checkout."""
    try:
        return build_dc.external_folder(folder)
    except ValueError as exc:
        raise PackageError(str(exc)) from exc


def player_binary_name(*, windows: bool = WINDOWS) -> str:
    return f"{PLAY_NAME}.exe" if windows else PLAY_NAME


def format_options_txt(
    *,
    bindings_rel: str,
    scale: int = 2,
    wide: bool = False,
    msaa: int = 0,
    fullscreen: bool = False,
    textures_rel: str | None = None,
    memory_rel: str = "saves",
    states_rel: str = "states",
) -> str:
    """Render an options.txt file compatible with katana-recomp player mode (kr_play.c)."""
    if not 1 <= scale <= 8:
        raise PackageError(f"scale must be 1..8, got {scale}")
    if msaa not in VALID_MSAA:
        raise PackageError(f"msaa must be one of {VALID_MSAA}, got {msaa}")

    def quote_if_needed(value: str) -> str:
        return f'"{value}"' if any(ch in value for ch in (" ", "\t")) else value

    lines = [
        f"# {PLAY_NAME} player options (read automatically on startup; CLI flags override).",
        "# Relative paths are resolved from the folder containing the player executable.",
        "# Edit --bindings below to switch between 1P, 2P, 3P, and 4P split-screen:",
        "#   bindings/keyboard.txt         (1 player)",
        "#   bindings/2p-keyboard-pad.txt  (2 players VS)",
        "#   bindings/3p.txt               (3 players VS)",
        "#   bindings/4p.txt               (4 players VS)",
        f"--bindings {quote_if_needed(bindings_rel)}",
        f"--memory {quote_if_needed(memory_rel)}",
        f"--states {quote_if_needed(states_rel)}",
        f"--scale {scale}",
    ]
    if wide:
        lines.append("--wide")
    else:
        lines.append("# --wide")
    if msaa:
        lines.append(f"--msaa {msaa}")
    else:
        lines.append("# --msaa 4")
    if fullscreen:
        lines.append("--fullscreen")
    else:
        lines.append("# --fullscreen")
    if textures_rel:
        lines.append(f"--textures {quote_if_needed(textures_rel)}")
    else:
        lines.append("# --textures textures")
    return "\n".join(lines) + "\n"


def format_player_readme(
    *,
    binary_name: str,
    players: int,
    scale: int,
    wide: bool,
    msaa: int,
    has_textures: bool,
    extracted_tracks: bool,
) -> str:
    res = f"{(854 if wide else 640) * scale} x {480 * scale}" + (" (16:9 widescreen)" if wide else " (4:3)")
    msaa_note = f", MSAA {msaa}x" if msaa else ""
    tex_note = "enabled (textures/)" if has_textures else "not installed (use tools/win_textures.py to build)"
    disc_note = "extracted tracks/ folder beside this README" if extracted_tracks else "your disc image path in disc.txt"
    return (
        f"{PLAY_NAME} — Local Player Folder\n"
        f"{'=' * (len(PLAY_NAME) + 22)}\n\n"
        f"IMPORTANT: This folder contains code translated from your own Dreamcast disc\n"
        f"(and optional Windows textures). Keep it private and never upload it.\n\n"
        f"How to play:\n"
        f"  Run ./{binary_name} (or ./play.sh on Linux/macOS, play.bat on Windows).\n"
        f"  Disc source: {disc_note}\n"
        f"  Configured:  {res}{msaa_note}, {players} player(s), Windows textures: {tex_note}\n\n"
        f"Default controls (edit bindings/*.txt to customize):\n"
        f"  Steer / Menus: Arrow keys or W A S D  (Gamepad: D-pad or left stick)\n"
        f"  Accelerate:    Space, J, or Z         (Gamepad: South / A)\n"
        f"  Brake:         Left Shift, K, or X    (Gamepad: East / B)\n"
        f"  Reverse:       Down or S              (Gamepad: D-pad Down / Stick Down)\n"
        f"  Use Item:      Left Ctrl, U, or C     (Gamepad: West / X)\n"
        f"  Hop / Slide:   E or Right Shift       (Gamepad: Right Trigger / R1)\n"
        f"  Left Trigger:  Q                      (Gamepad: Left Trigger / L1)\n"
        f"  Camera:        Left Alt, I, or V      (Gamepad: North / Y)\n"
        f"  Start / Pause: Enter                  (Gamepad: Start)\n"
        f"  Fast Forward:  Hold Tab\n"
        f"  Window keys:   F5 quick-save, F9 quick-load, F11 fullscreen, F12 screenshot, Esc quit\n\n"
        f"Changing settings:\n"
        f"  Edit options.txt beside the executable (command-line flags override options.txt).\n"
        f"  VMU saves are stored in saves/A1.bin (choose Yes at the in-game save prompt).\n"
        f"  Diagnostics from each run are written to last-run.log.\n"
    )


def _run(cmd: list[str | Path], *, cwd: Path | None = None) -> None:
    print("+", " ".join(str(part) for part in cmd), flush=True)
    subprocess.run([str(part) for part in cmd], cwd=str(cwd) if cwd else None, check=True)


def package_player(
    image: Path,
    out_dir: Path,
    *,
    win_source: Path | None = None,
    detail_only: bool = False,
    wide: bool = False,
    scale: int = 2,
    msaa: int = 0,
    fullscreen: bool = False,
    players: int = 1,
    bindings_file: Path | None = None,
    cc: str = "gcc",
    jobs: int = 4,
    sdl: Path | None = None,
    extract_tracks: bool = False,
    prebuilt_player: Path | None = None,
    keep_build: bool = False,
    prepare_sound: bool = False,
    sound_source: Path | None = None,
    baseline: bool = False,
    no_cleanroom: bool = False,
) -> Path:
    if detail_only and win_source is None:
        raise PackageError("--detail-only needs --win-iso")
    if players not in PLAYER_BINDINGS:
        raise PackageError(f"players must be 1..4, got {players}")
    if not 1 <= scale <= 8:
        raise PackageError(f"scale must be 1..8, got {scale}")
    if msaa not in VALID_MSAA:
        raise PackageError(f"msaa must be one of {VALID_MSAA}, got {msaa}")
    if jobs < 1:
        raise PackageError(f"jobs must be >= 1, got {jobs}")

    image = image.resolve()
    if not image.is_file():
        raise PackageError(f"Dreamcast disc image not found: {image}")
    if image.suffix.lower() not in (".gdi", ".chd"):
        raise PackageError(f"expected a .gdi or .chd Dreamcast image, got {image.name}")

    if prebuilt_player is not None:
        prebuilt_player = prebuilt_player.resolve()
        if not prebuilt_player.is_file():
            raise PackageError(f"prebuilt player not found: {prebuilt_player}")

    out = outside_checkouts(out_dir)

    # Stage build & extraction in a temporary folder under OUT_DIR (or .build-work if --keep-build).
    if keep_build:
        work = build_dc.work_subdir(out, ".build-work")
        temp_ctx = None
    else:
        temp_ctx = tempfile.TemporaryDirectory(prefix=".omrt-stage-", dir=out)
        work = Path(temp_ctx.name)

    try:
        toolkit = build_dc.patched_toolkit(work)
        boot = build_dc.verified_boot(image, toolkit / "tools", work)

        # Disc path: direct .gdi/.chd by default, or extracted tracks/ + 16 CDDA tracks.
        if extract_tracks:
            disc_target = build_dc.prepare_tracks(image, toolkit / "tools", out / "tracks")
        else:
            disc_target = image

        # Build or copy player binary only after validating the selected disc export.
        is_win_bin = WINDOWS or (prebuilt_player is not None and prebuilt_player.suffix.lower() == ".exe") or ("mingw" in cc.lower())
        target_bin = out / player_binary_name(windows=is_win_bin)
        if prebuilt_player is not None:
            shutil.copy2(prebuilt_player, target_bin)
            if is_win_bin:
                src_dll = prebuilt_player.with_name("SDL3.dll")
                if src_dll.is_file():
                    shutil.copy2(src_dll, out / "SDL3.dll")
        else:
            builds_dir = build_dc.work_subdir(work, "builds")
            extra_flags = [] if baseline else build_dc.native_build_flags(clean_room=not no_cleanroom)
            play_cmd: list[str | Path] = [
                sys.executable, "-B", toolkit / "tools/play.py", boot,
                "--scratch", builds_dir,
                "--cc", cc,
                "-j", str(min(jobs, 8)),
                "--name", PLAY_NAME,
                "--disc-name", DISC_NAME,
                "--allow-warnings",
                *extra_flags,
            ]
            if not keep_build:
                play_cmd.append("--discard-intermediates")
            if sdl:
                play_cmd.extend(["--sdl", sdl.resolve()])
            if is_win_bin:
                play_cmd.append("--gui")
            previous = set(builds_dir.glob("kr-headless-*"))
            _run(play_cmd)
            player_src = build_dc.new_binary(builds_dir, previous, "kr_play")
            shutil.copy2(player_src, target_bin)
            if is_win_bin:
                src_dll = player_src.with_name("SDL3.dll")
                if src_dll.is_file():
                    shutil.copy2(src_dll, out / "SDL3.dll")

        if not is_win_bin:
            target_bin.chmod(target_bin.stat().st_mode | stat.S_IXUSR | stat.S_IXGRP | stat.S_IXOTH)

        (out / "disc.txt").write_text(f"{disc_target}\n", encoding="utf-8")

        # Copy all bindings profiles from repo into OUT_DIR/bindings/.
        bindings_dst = build_dc.work_subdir(out, "bindings")
        repo_bindings = ROOT / "bindings"
        if repo_bindings.is_dir():
            for src in sorted(repo_bindings.glob("*.txt")):
                shutil.copy2(src, bindings_dst / src.name)

        if bindings_file is not None:
            bf = bindings_file.resolve()
            if not bf.is_file():
                raise PackageError(f"bindings file not found: {bf}")
            dst_bf = bindings_dst / bf.name
            if dst_bf.resolve() != bf:
                shutil.copy2(bf, dst_bf)
            selected_bindings = f"bindings/{bf.name}"
        else:
            selected_bindings = PLAYER_BINDINGS[players]

        # Create saves/ and states/ directories.
        (out / "saves").mkdir(exist_ok=True)
        (out / "states").mkdir(exist_ok=True)

        # Optional Windows texture pack.
        textures_rel: str | None = None
        if win_source is not None:
            tex_dir = out / "textures"
            print(f"\nBuilding optional Windows texture pack from {win_source}...", flush=True)
            win_textures.build_pack(
                image,
                win_source.resolve(),
                tex_dir,
                toolkit=toolkit,
                detail_only=detail_only,
            )
            textures_rel = "textures"

        if prepare_sound:
            import sound_pack
            print("Preparing the local sound bank...", flush=True)
            sound_pack.build(image, out / sound_pack.NAME, toolkit=toolkit)
            sound_pack.verify(out / sound_pack.NAME)
            if sound_pack.is_disc(sound_source):
                report = sound_pack.build(image, out / sound_pack.PC_NAME, toolkit=toolkit, windows=sound_source)
                sound_pack.verify(out / sound_pack.PC_NAME)
                print(f"Sound ready. {report['pc_effects']} PC effects and {report['pc_lines']} PC lines.", flush=True)

        # Write options.txt, launcher script, and README.txt.
        options_text = format_options_txt(
            bindings_rel=selected_bindings,
            scale=scale,
            wide=wide,
            msaa=msaa,
            fullscreen=fullscreen,
            textures_rel=textures_rel,
        )
        (out / "options.txt").write_text(options_text, encoding="utf-8")

        if is_win_bin:
            bat = out / "play.bat"
            bat.write_text(f'@echo off\n"%~dp0{target_bin.name}" %*\n', encoding="utf-8", newline="\r\n")
        else:
            sh = out / "play.sh"
            sh.write_text(
                f'#!/usr/bin/env sh\nset -eu\nDIR="$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)"\n'
                f'exec "$DIR/{target_bin.name}" "$@"\n',
                encoding="utf-8",
            )
            sh.chmod(sh.stat().st_mode | stat.S_IXUSR | stat.S_IXGRP | stat.S_IXOTH)

        (out / "README.txt").write_text(
            format_player_readme(
                binary_name=target_bin.name,
                players=players,
                scale=scale,
                wide=wide,
                msaa=msaa,
                has_textures=textures_rel is not None,
                extracted_tracks=extract_tracks,
            ),
            encoding="utf-8",
        )

        print(
            f"\nPackaged player ready in {out}:\n"
            f"  Executable: {target_bin}\n"
            f"  Options:    {out / 'options.txt'}\n"
            f"  Disc:       {disc_target}\n"
            f"Run: {target_bin}",
            flush=True,
        )
        return target_bin
    finally:
        if temp_ctx is not None:
            temp_ctx.cleanup()


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("image", type=Path, help="Dreamcast US V1.001 .gdi or .chd image")
    parser.add_argument("out_dir", type=Path, help="Output player folder OUTSIDE any Git checkout")
    parser.add_argument("--win-iso", "--win-textures", dest="win_source", type=Path,
                        help="Optional Windows WDWQMRT_UK.ISO, LEVEL.PKR, or extracted folder for a texture pack")
    parser.add_argument("--detail-only", action="store_true", help="Select only measured Windows detail gains")
    parser.add_argument("--wide", action="store_true", help="Enable 16:9 widescreen in options.txt")
    parser.add_argument("--scale", type=int, default=2, choices=range(1, 9), metavar="1..8",
                        help="Internal resolution multiplier (default: 2 -> 1280x960 or 1708x960)")
    parser.add_argument("--msaa", type=int, default=0, choices=VALID_MSAA,
                        help="MSAA sample count (0, 2, 4, or 8; default: 0)")
    parser.add_argument("--fullscreen", action="store_true", help="Start in fullscreen mode")
    parser.add_argument("--players", type=int, default=1, choices=(1, 2, 3, 4),
                        help="Default controller count / bindings profile (1..4; default: 1)")
    parser.add_argument("--bindings", type=Path, help="Custom bindings file (overrides --players profile)")
    parser.add_argument("--cc", default=os.environ.get("CC", "clang" if WINDOWS else "gcc"),
                        help="C compiler (default: gcc on Linux/macOS, clang on Windows)")
    parser.add_argument("-j", "--jobs", type=int, default=min(4, os.cpu_count() or 1),
                        help="Parallel compile jobs (1..8)")
    parser.add_argument("--sdl", type=Path, help="Optional SDL3 development archive or install prefix")
    parser.add_argument("--extract-tracks", action="store_true",
                        help="Extract data + 16 CDDA tracks into OUT_DIR/tracks instead of reading the image directly")
    parser.add_argument("--prebuilt-player", type=Path,
                        help="Package an already-built kr_play executable instead of recompiling")
    parser.add_argument("--keep-build", action="store_true",
                        help="Keep intermediate patched katana-recomp and build files in OUT_DIR/.build-work")
    parser.add_argument("--baseline", action="store_true",
                        help="Build everything as it is on the disc, without native/ or cleanroom/")
    parser.add_argument("--no-cleanroom", action="store_true",
                        help="With native/, but keep the camera from the disc")
    args = parser.parse_args(argv)
    try:
        package_player(
            args.image,
            args.out_dir,
            win_source=args.win_source,
            detail_only=args.detail_only,
            wide=args.wide,
            scale=args.scale,
            msaa=args.msaa,
            fullscreen=args.fullscreen,
            players=args.players,
            bindings_file=args.bindings,
            cc=args.cc,
            jobs=args.jobs,
            sdl=args.sdl,
            extract_tracks=args.extract_tracks,
            prebuilt_player=args.prebuilt_player,
            keep_build=args.keep_build,
            baseline=args.baseline,
            no_cleanroom=args.no_cleanroom,
        )
        return 0
    except (PackageError, win_textures.PackError, subprocess.SubprocessError, OSError, ValueError) as exc:
        print(f"package_player: {exc}", file=sys.stderr)
        return 2


if __name__ == "__main__":
    sys.exit(main())
