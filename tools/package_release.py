#!/usr/bin/env python3
"""Make the files of a release from a clean checkout. The same input gives the same files, byte for byte.

    python3 -B tools/package_release.py OUT --date 2026-12-29 \\
        --setup-exe Setup.exe --windows-parts OpenMagicalRacingTour-vX.Y.Z-windows-x64-full.zip \\
        --replays FOLDER

OUT is a new folder outside Git. It gets the source bundle, and with the options the Windows Full setup and the
recordings, and a list of SHA-256 sums for all of them.

--setup-exe      the setup window: tools/build_launcher.py, which CI runs on Windows
--windows-parts  an earlier Windows Full ZIP. Only its Python runtime and its compiler archive are taken, and
                 only if they are the ones named below (docs/release.md#offline-tool-inputs)
--replays        a folder with README.md, recordings/ and reports/ (docs/replays.md)

SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
"""
from __future__ import annotations

import argparse
import hashlib
import json
from pathlib import Path
import re
import subprocess
import sys
import tempfile
import zipfile

import build_dc as bd
import setup_player

NAME = "OpenMagicalRacingTour"
GITHUB = "https://github.com/CodaLilitari/" + NAME
TOOLKIT = "https://github.com/CodaLilitari/katana-recomp"
WINDOWS_TOOLS = ("windows-x64.zip", 66702231, "ceb298f9f9b4a307624887e24e43e8eff9c119c6addd71fddd4308738b69c448")
PYTHON_FILES, PYTHON_TREE = 1539, "31a73d25f139ff53b3c1c5e7ae432ae00c48685f8293496ab46098d03c633b1b"
# Only Git needs these. The toolkit's guides and tests, and pictures of the game, stay on GitHub, where links lead to them.
GIT_ONLY = (".git", ".github/")
TOOLKIT_PARTS = ("LICENSE", "LICENSE-ADDENDUM.md", "NOTICE", "recomp/", "runtime/", "third_party/", "tools/")


def git(*args, root=bd.ROOT):
    return subprocess.run(["git", "-C", str(root), *args], check=True, capture_output=True, timeout=60).stdout


def sha256(data):
    return hashlib.sha256(data).hexdigest()


def project_files():
    """{path: bytes} of what is committed, without what only Git needs and without pictures of the game"""
    if git("status", "--porcelain").strip():
        raise ValueError("Commit or put away your changes first")
    files = {}
    for line in git("ls-files", "-s").decode("utf-8").splitlines():
        mode, path = line.split()[0], line.split("\t", 1)[1]
        picture = path.startswith("docs/screenshots/") and not path.startswith("docs/screenshots/setup")
        if mode != "160000" and not path.startswith(GIT_ONLY) and not picture:
            files[path] = git("cat-file", "blob", "HEAD:" + path)
    return files


def lead_to_github(files, tag, toolkit_commit):
    """Links in the guides to what the bundle does not have lead to GitHub instead."""
    for page in [path for path in files if path.endswith(".md")]:
        here = Path(page).parent

        def target(match):
            link = match[2]
            if "://" in link or link.startswith(("#", "mailto:")):
                return match[0]
            path, _, part = link.partition("#")
            full = Path(*(here / path).parts)
            parts = []
            for piece in full.parts:
                parts = parts[:-1] if piece == ".." else [*parts, piece]
            name = "/".join(parts)
            if name in files or any(file.startswith(name.rstrip("/") + "/") for file in files):
                return match[0]
            part = "#" + part if part else ""
            if name.startswith("katana-recomp/") and not name.split("/", 1)[1].startswith(TOOLKIT_PARTS):
                return f"{match[1]}{TOOLKIT}/blob/{toolkit_commit}/{name.split('/', 1)[1]}{part})"
            if name.startswith("katana-recomp") or not (bd.ROOT / name).exists():
                return match[0]
            return f"{match[1]}{GITHUB}/blob/{tag}/{name}{part})"

        text = files[page].decode("utf-8")
        files[page] = re.sub(r"(\]\()([^)\s]+)\)", target, text).encode("utf-8")


def toolkit_files(work):
    """{path: bytes} of the toolkit with this project's patches"""
    folder = bd.patched_toolkit(work)
    files = {}
    for path in sorted(folder.rglob("*")):
        name = path.relative_to(folder).as_posix()
        if path.is_file() and name.startswith(TOOLKIT_PARTS) and "__pycache__" not in name:
            files[name] = path.read_bytes()
    return files


def write_zip(path, top, files, date, stored=()):
    with zipfile.ZipFile(path, "x", zipfile.ZIP_DEFLATED, compresslevel=9) as out:
        for name in sorted(files):
            entry = zipfile.ZipInfo(f"{top}/{name}", (*date, 0, 0, 0))
            entry.create_system, entry.external_attr = 3, 0o100644 << 16
            entry.compress_type = zipfile.ZIP_STORED if name in stored else zipfile.ZIP_DEFLATED
            out.writestr(entry, files[name])
    print(f"{path.name}: {len(files)} files, {path.stat().st_size:,} bytes", flush=True)


def tree(files):
    """one number for many files"""
    return sha256(b"".join(name.encode("utf-8") + b"\0" + hashlib.sha256(files[name]).digest() for name in sorted(files)))


def windows_parts(archive):
    """the Python runtime and the compiler archive of an earlier Windows Full, if they are what they should be"""
    name, size, digest = WINDOWS_TOOLS
    with zipfile.ZipFile(archive) as z:
        inside = {entry.split("/", 1)[1]: entry for entry in z.namelist() if "/" in entry}
        python = {path: z.read(entry) for path, entry in inside.items() if path.startswith("python/")}
        tools = z.read(inside[name])
    if len(tools) != size or sha256(tools) != digest:
        raise ValueError(f"Another {name} than docs/release.md describes")
    if len(python) != PYTHON_FILES or tree(python) != PYTHON_TREE:
        raise ValueError(f"Another Python runtime than docs/release.md describes ({len(python)} files, {tree(python)})")
    return python, tools


def replay_files(folder):
    from replay import read_route

    files = {path.relative_to(folder).as_posix(): path.read_bytes() for path in sorted(folder.rglob("*")) if path.is_file()}
    routes = [name for name in files if name.startswith("recordings/")]
    others = set(files) - set(routes) - {"README.md"} - {n for n in files if re.fullmatch(r"reports/[a-z0-9-]+\.json", n)}
    if others or "README.md" not in files or not routes:
        raise ValueError(f"Expected README.md, recordings/ and reports/. Not these: {', '.join(sorted(others)) or 'something is missing'}")
    for name in routes:
        read_route(folder / name)
    for name in ("LICENSE", "LICENSE-ADDENDUM.md", "NOTICE"):
        files[name] = (bd.ROOT / name).read_bytes()
    return files


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("out", type=Path)
    parser.add_argument("--date", required=True, help="YYYY-MM-DD, for the times inside the ZIP files")
    parser.add_argument("--setup-exe", type=Path)
    parser.add_argument("--windows-parts", type=Path)
    parser.add_argument("--replays", type=Path)
    args = parser.parse_args()
    if not re.fullmatch(r"20\d\d-[01]\d-[0-3]\d", args.date):
        parser.error("--date YYYY-MM-DD")
    if bool(args.setup_exe) != bool(args.windows_parts):
        parser.error("Windows Full needs both --setup-exe and --windows-parts")
    out = bd.external_folder(args.out)
    if any(out.iterdir()):
        parser.error("choose a new, empty folder")
    tag, date = setup_player.VERSION, tuple(int(n) for n in args.date.split("-"))
    project = project_files()
    with tempfile.TemporaryDirectory(prefix=".omrt-release-", dir=out) as work:
        toolkit = toolkit_files(Path(work))
        inputs = json.loads((Path(work) / "omrt-toolkit.json").read_text(encoding="utf-8"))["inputs"]
    lead_to_github(project, tag, inputs["katana_recomp_commit"])
    receipt = {**inputs, "schema": 1, "toolkit_files": {name: sha256(data) for name, data in sorted(toolkit.items())},
               "project_files": {name: sha256(data) for name, data in sorted(project.items())}}
    bundle = {**project, **{"katana-recomp/" + name: data for name, data in toolkit.items()}}

    def with_receipt(files, **more):
        return {**files, "omrt-source.json": (json.dumps({**receipt, **more}, indent=2) + "\n").encode("utf-8")}

    made = [out / f"{NAME}-{tag}-source.zip"]
    write_zip(made[-1], f"{NAME}-{tag}-source", with_receipt(bundle), date)
    if args.setup_exe:
        python, tools = windows_parts(args.windows_parts)
        window = args.setup_exe.read_bytes()
        if window[:2] != b"MZ" or tag.encode("utf-16-le") not in window:
            raise ValueError(f"That Setup.exe is not the one of {tag}")
        start = project["launcher/start-here.txt"].decode("utf-8").replace("@VERSION@", tag).replace("\n", "\r\n")
        files = {**bundle, **python, WINDOWS_TOOLS[0]: tools, "Setup.exe": window, "START HERE.txt": start.encode("utf-8")}
        made.append(out / f"{NAME}-{tag}-windows-x64-full.zip")
        write_zip(made[-1], f"{NAME}-Setup-{tag}", with_receipt(files, windows_x64=dict(size=len(tools), sha256=sha256(tools))),
                  date, stored=(WINDOWS_TOOLS[0],))
    if args.replays:
        made.append(out / f"{NAME}-{tag}-replays.zip")
        write_zip(made[-1], f"{NAME}-{tag}-replays", replay_files(args.replays.resolve(strict=True)), date)
    sums = "".join(f"{bd.file_hash(path)}  {path.name}\n" for path in sorted(made))
    (out / f"{NAME}-{tag}-SHA256SUMS.txt").write_text(sums, encoding="ascii", newline="\n")
    print(sums, end="")


if __name__ == "__main__":
    try:
        main()
    except (ValueError, OSError, KeyError, subprocess.SubprocessError) as exc:
        sys.exit(f"package_release: {exc}")
