"""Optional local Windows x64 build tools. Nothing is installed system-wide."""
from __future__ import annotations

from dataclasses import dataclass
from pathlib import Path, PurePosixPath
import os
import shutil
import stat
import sys
import tempfile
import urllib.request
import zipfile

import build_dc as bd


@dataclass(frozen=True)
class Download:
    slug: str
    tag: str
    name: str
    size: int
    sha256: str
    directory: str

    @property
    def url(self):
        return f"https://github.com/{self.slug}/releases/download/{self.tag}/{self.name}"


LLVM = Download("mstorsjo/llvm-mingw", "20261215", "llvm-mingw-20261215-ucrt-x86_64.zip", 190743735,
                "3a8a99a53ba23f48e8f9c41214e3170a97aeb1b0b7d9dd2eb4e2c514669a2797",
                "llvm-mingw-20261215-ucrt-x86_64")
SDL = Download("libsdl-org/SDL", "release-3.4.2", "SDL3-devel-3.4.2-mingw.zip", 5427863,
               "fa8f8ac1f67d08127558d052af7d21544018f9b1615eb4ce2c636bf3ae554902", "SDL3-3.4.2")
FLAC = Download("xiph/flac", "1.5.0", "flac-1.5.0-win.zip", 1318000,
                "53f1500f0d6e7c61379d7fee50d4a9f7f504c650009506d9ba015530d76c0dde", "flac-1.5.0-win")


def verify(spec, path):
    if (not path.is_file() or path.is_symlink() or path.resolve() != path
            or path.stat().st_size != spec.size or bd.file_hash(path) != spec.sha256):
        raise ValueError(f"{spec.name} failed size or SHA-256 verification. Use a fresh cache.")


def obtain(spec, cache, *, download=False):
    cache = bd.external_folder(cache)
    path = cache / spec.name
    if os.path.lexists(path):
        verify(spec, path)
        return path
    if not download:
        raise ValueError(f"Missing {spec.name}. Enable downloads or place the verified ZIP in {cache}.")
    print("Fetching", spec.url, flush=True)
    with tempfile.TemporaryDirectory(dir=cache) as tmp:
        part = Path(tmp).resolve() / "download"
        with urllib.request.urlopen(spec.url, timeout=90) as stream, part.open("xb") as out:
            if not stream.geturl().startswith("https://"):
                raise ValueError("Expected an HTTPS download")
            left = spec.size
            while left >= 0:
                data = stream.read(min(1 << 20, left + 1))
                if not data:
                    break
                left -= len(data)
                if left < 0:
                    raise ValueError(f"{spec.name} exceeded its published size")
                out.write(data)
        verify(spec, part)
        with part.open("rb") as src, path.open("xb") as dst:
            shutil.copyfileobj(src, dst)
    verify(spec, path)
    return path


def unpack(spec, path, folder):
    """Always unpack a verified archive into an empty, private working directory."""
    verify(spec, path)
    folder = bd.external_folder(folder)
    if os.path.lexists(folder / spec.directory):
        raise ValueError(f"Use a fresh directory for {spec.name}")
    with zipfile.ZipFile(path) as archive:
        for item in archive.infolist():
            p = PurePosixPath(item.filename)
            if (not p.parts or p.parts[0] != spec.directory or "\\" in item.filename or
                    ":" in item.filename or ".." in p.parts or stat.S_ISLNK(item.external_attr >> 16)):
                raise ValueError(f"Unexpected archive path in {spec.name}")
        archive.extractall(folder)
    return folder / spec.directory


def prepare(cache, work, chd, *, download=False):
    if sys.platform != "win32" or sys.maxsize < 2**32:
        raise ValueError("Portable tools require Windows and x64 Python")
    paths = {}
    for spec in (LLVM, SDL, FLAC) if chd else (LLVM, SDL):
        path = obtain(spec, cache, download=download)
        print("Verified", spec.name, flush=True)
        paths[spec] = unpack(spec, path, work)
    compiler = paths[LLVM] / "bin/x86_64-w64-mingw32-clang.exe"
    dll = paths[FLAC] / "Win64/libFLAC.dll" if chd else None
    for path in [compiler, paths[SDL] / "x86_64-w64-mingw32/bin/SDL3.dll", *([dll] if chd else [])]:
        if not path.is_file():
            raise ValueError(f"Missing portable dependency {path.name}")
    return compiler, paths[SDL], dll


KIT_NAME = "windows-x64.zip"


def offline(work, chd):
    """Expand only the compiler, SDL3 and FLAC subset from the Windows Full release."""
    import json
    if sys.platform != "win32" or sys.maxsize < 2**32:
        raise ValueError("The offline package requires Windows x64")
    root = bd.ROOT
    receipt = json.loads((root / "omrt-source.json").read_text(encoding="utf8"))
    record = receipt.get("windows_x64", {})
    if not isinstance(record.get("size"), int) or not isinstance(record.get("sha256"), str):
        raise ValueError("Missing offline tool information. Extract the Windows Full ZIP again.")
    spec = Download("", "", KIT_NAME, record["size"], record["sha256"], "sdk")
    print("Checking the included Windows compiler, SDL3 and FLAC...", flush=True)
    kit = unpack(spec, root / KIT_NAME, work)
    cc = kit / "llvm/bin/x86_64-w64-mingw32-clang.exe"
    sdl = kit / "SDL3"
    flac = kit / "flac/libFLAC.dll"
    for path in [cc, sdl / "x86_64-w64-mingw32/bin/SDL3.dll", flac]:
        if not path.is_file():
            raise ValueError(f"Missing bundled {path.name}")
    return cc, sdl, flac if chd else None
