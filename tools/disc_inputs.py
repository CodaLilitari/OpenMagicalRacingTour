"""Validate the US V1.001 layout in fresh, private exports and on subsequent use."""
from __future__ import annotations

import hashlib
import json
from pathlib import Path
import re
import subprocess
import sys
import tempfile


def file_hash(path: Path) -> str:
    digest = hashlib.sha256()
    with path.open("rb") as stream:
        for chunk in iter(lambda: stream.read(1 << 20), b""):
            digest.update(chunk)
    return digest.hexdigest()


# Verified US V1.001 (T36804N) data-track SHA-256 digests and 19-track disc.toc layout.
DATA_TRACK_SHA256 = {
    "track01.iso": "f05c62ad4125c0b8b0ab82e9a044329987aa0e58ea25c557509ce5dba71cf620",
    "track03.iso": "77253d9f84def89aac4b20f7a94e59b19ad87e7bcb0366d846f6e161d7650344",
    "track19.iso": "12745522caf9f50a15655621da65deec6bdc6230aff07e90d0603444df3d181c",
}

EXPECTED_TOC = """1 data 0 608 track01.iso
2 audio 758 5950 -
3 data 45000 82896 track03.iso
4 audio 128046 12504 -
5 audio 140700 18782 -
6 audio 159632 14940 -
7 audio 174722 13608 -
8 audio 188480 385 -
9 audio 189015 8032 -
10 audio 197197 8058 -
11 audio 205405 11846 -
12 audio 217401 12029 -
13 audio 229580 8963 -
14 audio 238693 6723 -
15 audio 245566 12370 -
16 audio 258086 11279 -
17 audio 269515 8919 -
18 audio 278584 7435 -
19 data 286244 262906 track19.iso""".splitlines()

AUDIO_TRACK_SECTORS = {
    row.split()[0]: row.split()[3]
    for row in EXPECTED_TOC
    if row.split()[1] == "audio"
}


def gdi_rows(gdi: Path) -> list[tuple[str, str, str, str, Path, int]]:
    lines = gdi.read_text(encoding="utf-8-sig").splitlines()
    if not lines or not lines[0].strip().isdecimal():
        raise ValueError(f"invalid track count in {gdi.name}")
    count = int(lines[0])
    rows = [line.strip() for line in lines[1:] if line.strip()]
    if count < 1 or len(rows) != count:
        raise ValueError(f"expected {count} tracks in {gdi.name}, found {len(rows)}")
    result = []
    for index, line in enumerate(rows, 1):
        match = re.fullmatch(r'(\d+)\s+(\d+)\s+(\d+)\s+(\d+)\s+(?:"([^"]+)"|([^\s"]+))\s+(\d+)', line)
        if not match or int(match[1]) != index:
            raise ValueError(f"unexpected .gdi track row {index}: {line!r}")
        num, lba, ctrl, sec, quoted, plain, offset = match.groups()
        src = (gdi.parent / (quoted or plain)).resolve()
        if not src.is_file():
            raise ValueError(f"track file missing for {gdi.name}: {src}")
        if int(offset) >= src.stat().st_size:
            raise ValueError(f"track {index} offset {offset} leaves no data")
        result.append((num, lba, ctrl, sec, src, int(offset)))
    return result


def source_hashes(image: Path) -> list[str]:
    """GDI identity includes its files even when the descriptor is unchanged."""
    files = [image]
    if image.suffix.lower() == ".gdi":
        files.extend(dict.fromkeys(row[4] for row in gdi_rows(image)))
    return [file_hash(p) for p in files]


def _tracks(folder: Path, *, fresh: bool) -> dict[str, str]:
    """Only trim the known postgaps in this build's freshly exported files."""
    toc = folder / "disc.toc"
    if toc.is_symlink() or not toc.is_file():
        raise ValueError(f"missing or linked TOC in {folder}")
    lines = [line.split() for line in toc.read_text(encoding="ascii").splitlines()
             if line.strip() and not line.startswith("#")]
    rows = [line.split() for line in EXPECTED_TOC]
    if len(lines) != len(rows):
        raise ValueError(f"expected {len(rows)} tracks in {toc}")
    hashes = {}
    for index, (line, row) in enumerate(zip(lines, rows)):
        num, kind, lba, count, name = row
        if len(line) != 5 or line[:3] != row[:3] or line[4] != name:
            raise ValueError(f"unexpected track layout at {num} in {toc}")
        padded = int(rows[index + 1][2]) - int(lba) if index + 1 < len(rows) else int(count)
        sectors = int(line[3])
        if sectors != int(count) and not (fresh and sectors == padded):
            raise ValueError(f"unexpected length on track {num} in {toc}")
        audio = kind == "audio"
        sector_size = 2352 if audio else 2048
        path = folder / (f"track{int(num):02d}.raw" if audio else name)
        if path.is_symlink() or not path.is_file() or path.stat().st_size != sectors * sector_size:
            raise ValueError(f"missing, linked, or incomplete track {path}")
        if fresh and sectors > int(count):
            if path.stat().st_nlink != 1:
                raise ValueError(f"refusing to truncate a hard-linked track {path}")
            with path.open("r+b") as out:
                out.truncate(int(count) * sector_size)
        hashes[path.name] = file_hash(path)
        if not audio and hashes[path.name] != DATA_TRACK_SHA256[name]:
            raise ValueError(f"unexpected SHA-256 for {path}")
    if fresh:
        if toc.stat().st_nlink != 1:
            raise ValueError(f"refusing to edit a hard-linked TOC {toc}")
        toc.write_text("# number type lba frames file\n" + "\n".join(EXPECTED_TOC) + "\n",
                       encoding="ascii", newline="\n")
    return hashes


def prepare_tracks(image: Path, tools: Path, target: Path) -> Path:
    """Export all 19 tracks or verify the complete cache. Preserve any older export."""
    image = image.resolve(strict=True)
    inputs = source_hashes(image)
    receipt = "omrt-tracks.json"
    if target.exists() or target.is_symlink():
        problem = f"unverified or stale disc export at {target}. Choose a fresh output directory"
        marker = target / receipt
        if (target.resolve() != target.parent.resolve() / target.name or target.is_symlink()
                or not marker.is_file() or marker.is_symlink()):
            raise ValueError(problem)
        saved = json.loads(marker.read_text(encoding="utf-8"))
        if saved != {"source_sha256": inputs, "tracks_sha256": _tracks(target, fresh=False)}:
            raise ValueError(problem)
        return target
    with tempfile.TemporaryDirectory(prefix=".disc-stage-", dir=target.parent) as folder:
        stage = Path(folder) / "tracks"
        for cmd, switches in (("tracks", ["--require-cdfl"]), ("audio", [])):
            subprocess.run([sys.executable, "-B", tools / "dcdisc.py", cmd, image, stage, *switches],
                           check=True, timeout=1800)
        hashes = _tracks(stage, fresh=True)
        if inputs != source_hashes(image):
            raise ValueError("disc image changed during extraction")
        with (stage / receipt).open("x", encoding="utf-8") as out:
            json.dump({"source_sha256": inputs, "tracks_sha256": hashes}, out, indent=2)
        stage.rename(target)
    return target
