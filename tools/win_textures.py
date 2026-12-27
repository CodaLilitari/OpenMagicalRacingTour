#!/usr/bin/env python3
"""Build an optional katana-recomp Windows texture pack from your own discs. Read-only.

    python3 tools/win_textures.py DC_SOURCE WIN_SOURCE OUT_DIR [options]

Pairs Dreamcast level textures (.DDC + .VDC, including /SMALL/ for 3-4 player mode)
with their matching uncompressed 15-bit Windows textures (.DFX + .VD3 inside LEVEL.PKR
or WDWQMRT_UK.ISO), computes the exact 64-bit FNV-1a digest that katana-recomp's
kr_texpack.c expects (WIDTHxHEIGHT-DIGEST.png), preserves alpha and orientation, and
writes a ready-to-use `--textures` PNG pack outside any Git checkout.

Supported sources (all read-only, never modified):
  DC_SOURCE   Dreamcast .gdi / .chd disc image, or a folder containing *.DDC / *.VDC
  WIN_SOURCE  Windows .iso image (e.g. WDWQMRT_UK.ISO), LEVEL.PKR, or extracted folder
  OUT_DIR     Output folder OUTSIDE any Git checkout (never commit game textures!)

Standard library only, Python 3.10+.
"""

from __future__ import annotations

import argparse
from collections.abc import Callable
from dataclasses import dataclass
from functools import lru_cache
import os
from pathlib import Path
import struct
import sys

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(Path(__file__).resolve().parent))
import mrt_formats as fmt  # noqa: E402

FNV_BASIS = 0xCBF29CE484222325
FNV_PRIME = 0x100000001B3
MASK64 = (1 << 64) - 1

# Bit-13 (0x2000) of sPVR width marks a 13-variant texture (1 main + 12 sub-chunks),
# verified in Dreamcast 1ST_READ.BIN f_8c0ae6a0 (0x8C0AE6A0).
SPVR_FLAG_ALPHA = 1
SPVR_FLAG_BIT14 = 2
SPVR_FLAG_MULTI12 = 4


class PackError(ValueError):
    """Actionable error while reading inputs or validating paths."""


def outside_checkouts(folder: Path | str) -> Path:
    """Resolve and create folder, refusing any path inside a Git checkout."""
    raw = Path(os.path.abspath(str(folder)))
    resolved = Path(folder).resolve()
    for candidate in (raw, resolved):
        for parent in (candidate, *candidate.parents):
            if parent.name.casefold() == ".git" or os.path.lexists(parent / ".git"):
                raise PackError(f"{resolved} is inside a Git checkout. Choose a folder outside it.")
    resolved.mkdir(parents=True, exist_ok=True)
    return resolved


# ---- Dreamcast exact kr_texture.c / kr_texpack.c decode & FNV-1a digest ---------------------


def kr_channel(value: int, bits: int, linear: bool) -> int:
    """Exact channel expansion from katana-recomp/runtime/src/kr_texture.c."""
    value &= (1 << bits) - 1
    return (value << (8 - bits)) | (0 if linear else (value >> (2 * bits - 8)))


@lru_cache(maxsize=6)
def _dc_argb_lut(pixel: int, linear: bool) -> tuple[tuple[int, int, int, int], ...]:
    """Map every 16-bit Dreamcast texel to (B, G, R, A) little-endian ARGB8888 bytes."""
    table = [None] * 65536
    if pixel == 2:  # ARGB4444
        for v in range(65536):
            a = kr_channel(v >> 12, 4, linear)
            r = kr_channel(v >> 8, 4, linear)
            g = kr_channel(v >> 4, 4, linear)
            b = kr_channel(v, 4, linear)
            table[v] = (b, g, r, a)
    elif pixel == 1:  # RGB565
        for v in range(65536):
            r = kr_channel(v >> 11, 5, linear)
            g = kr_channel(v >> 5, 6, linear)
            b = kr_channel(v, 5, linear)
            table[v] = (b, g, r, 255)
    elif pixel == 0:  # ARGB1555
        for v in range(65536):
            a = 255 if (v & 0x8000) else 0
            r = kr_channel(v >> 10, 5, linear)
            g = kr_channel(v >> 5, 5, linear)
            b = kr_channel(v, 5, linear)
            table[v] = (b, g, r, a)
    else:
        raise PackError(f"unsupported Dreamcast pixel format {pixel}")
    return tuple(table)


def _fnv_u32(h: int, v: int) -> int:
    h = ((h ^ (v & 0xFF)) * FNV_PRIME) & MASK64
    h = ((h ^ ((v >> 8) & 0xFF)) * FNV_PRIME) & MASK64
    h = ((h ^ ((v >> 16) & 0xFF)) * FNV_PRIME) & MASK64
    h = ((h ^ ((v >> 24) & 0xFF)) * FNV_PRIME) & MASK64
    return h


def kr_texpack_digest_argb(width: int, height: int, argb_words) -> int:
    """Exact 64-bit FNV-1a digest matching katana-recomp/runtime/play/kr_texpack.c.

    Hashes width (u32 LE), height (u32 LE), then each ARGB8888 pixel word (u32 LE: B, G, R, A).
    """
    h = _fnv_u32(_fnv_u32(FNV_BASIS, width), height)
    for word in argb_words:
        h = ((h ^ (word & 0xFF)) * FNV_PRIME) & MASK64
        h = ((h ^ ((word >> 8) & 0xFF)) * FNV_PRIME) & MASK64
        h = ((h ^ ((word >> 16) & 0xFF)) * FNV_PRIME) & MASK64
        h = ((h ^ ((word >> 24) & 0xFF)) * FNV_PRIME) & MASK64
    return h


def dreamcast_digest_and_rgba(tex: fmt.Texture) -> tuple[int, bytes]:
    """Decode a Dreamcast Texture using kr_texture.c rules, returning (fnv64, RGBA bytes)."""
    linear = tex.kind == "rectangle"
    words = fmt._dreamcast_words(tex)
    lut = _dc_argb_lut(tex.pixel, linear)
    h = _fnv_u32(_fnv_u32(FNV_BASIS, tex.width), tex.height)
    rgba = bytearray(len(words) * 4)
    pos = 0
    for val in words:
        b, g, r, a = lut[val]
        h = ((h ^ b) * FNV_PRIME) & MASK64
        h = ((h ^ g) * FNV_PRIME) & MASK64
        h = ((h ^ r) * FNV_PRIME) & MASK64
        h = ((h ^ a) * FNV_PRIME) & MASK64
        rgba[pos] = r
        rgba[pos + 1] = g
        rgba[pos + 2] = b
        rgba[pos + 3] = a
        pos += 4
    return h, bytes(rgba)


def texpack_filename(width: int, height: int, digest: int) -> str:
    return f"{width}x{height}-{digest:016x}.png"


# ---- Dreamcast logical .VDC and Windows .VD3 readers ----------------------------------------


@dataclass
class DcSlot:
    index: int
    texture: fmt.Texture
    orig_width: int
    orig_height: int
    has_spvr: bool
    flags: int
    sub_textures: list[fmt.Texture]


@dataclass
class WinEntry:
    index: int
    texture: fmt.Texture
    signed_width: int
    signed_height: int
    used_width: int
    used_height: int


def read_vdc_logical(data: bytes) -> list[DcSlot]:
    """Parse a Dreamcast .VDC file into its logical texture slots (matching 0x8C0AE6A0).

    When a texture's sPVR prefix has bit 13 (0x2000) set, the next 12 PVRT chunks belong
    to that same logical slot as alternate racer/variant textures rather than advancing
    the logical slot index.
    """
    if len(data) < 4:
        raise fmt.FormatError("VDC file too short")
    count = struct.unpack_from("<I", data, 0)[0]
    at = 4

    def read_chunk() -> tuple[fmt.Texture, int, int, bool, int, list[fmt.Texture]]:
        nonlocal at
        has_spvr = False
        orig_w = orig_h = 0
        flags = 0
        if data[at:at + 4] == b"sPVR":
            if at + 8 > len(data):
                raise fmt.FormatError(f"truncated sPVR header at {at:#x}")
            ow, oh = struct.unpack_from("<2H", data, at + 4)
            has_spvr = True
            orig_w = ow & 0x1FFF
            orig_h = oh
            if ow & 0x8000:
                flags |= SPVR_FLAG_ALPHA
            if ow & 0x4000:
                flags |= SPVR_FLAG_BIT14
            if ow & 0x2000:
                flags |= SPVR_FLAG_MULTI12
            at += 8
        if data[at:at + 4] != b"PVRT" or at + 16 > len(data):
            raise fmt.FormatError(f"missing PVRT header at {at:#x}")
        length, layout, width, height = struct.unpack_from("<IIHH", data, at + 4)
        kind_code = (layout >> 8) & 0xFF
        if kind_code not in fmt._DREAMCAST_KINDS:
            raise fmt.FormatError(f"unknown PVRT layout {layout:#x} at {at:#x}")
        end = at + 8 + length
        if end > len(data):
            raise fmt.FormatError(f"PVRT chunk at {at:#x} runs past EOF")
        kind, mipmaps = fmt._DREAMCAST_KINDS[kind_code]
        tex = fmt.Texture(width, height, "", kind, mipmaps, bytes(data[at + 16:end]), layout & 0xFF)
        at = end
        if not has_spvr:
            orig_w, orig_h = width, height
        subs: list[fmt.Texture] = []
        if flags & SPVR_FLAG_MULTI12:
            for _ in range(12):
                subs.append(read_chunk()[0])
        return tex, orig_w, orig_h, has_spvr, flags, subs

    slots: list[DcSlot] = []
    for idx in range(count):
        tex, ow, oh, has_spvr, flags, subs = read_chunk()
        slots.append(DcSlot(idx, tex, ow, oh, has_spvr, flags, subs))
    return slots


def read_vd3_detailed(data: bytes) -> list[WinEntry]:
    """Parse a Windows .VD3 file preserving signed dimensions and used-rectangle metadata."""
    if len(data) < 4:
        raise fmt.FormatError("VD3 file too short")
    count = struct.unpack_from("<I", data, 0)[0]
    at = 4
    out: list[WinEntry] = []
    for idx in range(count):
        if at + 24 > len(data):
            raise fmt.FormatError(f"VD3 entry {idx} header runs past EOF")
        sw, sh, uw, uh = struct.unpack_from("<4h", data, at)
        w, h = abs(sw), abs(sh)
        name = data[at + 8:at + 24].split(b"\0", 1)[0].decode("latin-1")
        size = 2 * w * h
        if at + 24 + size > len(data):
            raise fmt.FormatError(f"VD3 entry {idx} ({name!r}) texels run past EOF")
        tex = fmt.Texture(w, h, name, "bgr555", False, bytes(data[at + 24:at + 24 + size]))
        out.append(WinEntry(idx, tex, sw, sh, uw, uh))
        at += 24 + size
    return out


# ---- Pure-stdlib ISO9660 + PKR + GD-ROM source loaders --------------------------------------


def read_iso9660_files(iso_path: Path, *, audio: bool = False) -> dict[str, bytes]:
    """Read only the requested artwork or audio banks from a 2048-byte ISO9660 image."""
    files: dict[str, bytes] = {}
    with iso_path.open("rb") as fp:
        fp.seek(16 * 2048)
        pvd = fp.read(2048)
        if len(pvd) < 2048 or pvd[0:6] != b"\x01CD001":
            raise PackError(f"{iso_path}: not a standard 2048-byte ISO9660 image")
        block_size = struct.unpack_from("<H", pvd, 128)[0] or 2048
        if block_size != 2048:
            raise PackError(f"{iso_path}: unsupported ISO9660 block size {block_size}")
        root_lba = struct.unpack_from("<I", pvd, 156 + 2)[0]
        root_len = struct.unpack_from("<I", pvd, 156 + 10)[0]

        visited = set()
        size = iso_path.stat().st_size
        remaining = 256 * 1024 * 1024

        def walk(lba: int, length: int, prefix: str) -> None:
            nonlocal remaining
            if (lba in visited or len(visited) >= 4096 or prefix.count("/") > 32
                    or length > 8 * 1024 * 1024 or lba * 2048 + length > size):
                raise PackError("Invalid ISO9660 directory")
            visited.add(lba)
            fp.seek(lba * 2048)
            raw = fp.read(length)
            pos = 0
            while pos < len(raw):
                rec_len = raw[pos]
                if rec_len == 0:
                    pos = ((pos // 2048) + 1) * 2048
                    continue
                if pos + 33 > len(raw):
                    break
                elba = struct.unpack_from("<I", raw, pos + 2)[0]
                esize = struct.unpack_from("<I", raw, pos + 10)[0]
                flags = raw[pos + 25]
                nlen = raw[pos + 32]
                name = raw[pos + 33:pos + 33 + nlen].decode("latin-1")
                pos += rec_len
                if name in ("\x00", "\x01"):
                    continue
                clean = name.split(";", 1)[0]
                full = f"{prefix}/{clean}" if prefix else clean
                if flags & 2:
                    walk(elba, esize, full)
                else:
                    upper = clean.upper()
                    wanted = ((upper == "VOICE.PKR" or upper.endswith(".SD3")) if audio else
                              (upper == "LEVEL.PKR" or upper.endswith((".DFX", ".VD3"))))
                    if wanted:
                        if esize > remaining or elba * 2048 + esize > size:
                            raise PackError(f"Bad ISO9660 size for {clean}")
                        remaining -= esize
                        fp.seek(elba * 2048)
                        files[full] = fp.read(esize)

        walk(root_lba, root_len, "")
    return files


def load_windows_levels(win_source: Path) -> dict[str, tuple[bytes, bytes]]:
    """Return {LEVEL_UPPER: (dfx_bytes, vd3_bytes)} from an ISO, LEVEL.PKR, or directory."""
    win_source = win_source.resolve()
    dfx_map: dict[str, bytes] = {}
    vd3_map: dict[str, bytes] = {}

    def ingest_pkr(raw: bytes) -> None:
        for _folder, name, body in fmt.read_pkr(raw):
            upper = name.upper()
            if upper.endswith(".DFX"):
                dfx_map[Path(upper).stem] = body
            elif upper.endswith(".VD3"):
                vd3_map[Path(upper).stem] = body

    if win_source.is_dir():
        pkr_candidates = [p for p in sorted(win_source.rglob("*"))
                          if p.is_file() and p.name.upper() == "LEVEL.PKR"]
        for p in sorted(win_source.rglob("*")):
            if not p.is_file():
                continue
            upper = p.name.upper()
            if upper.endswith(".DFX"):
                dfx_map[p.stem.upper()] = p.read_bytes()
            elif upper.endswith(".VD3"):
                vd3_map[p.stem.upper()] = p.read_bytes()
        if not vd3_map and pkr_candidates:
            ingest_pkr(pkr_candidates[0].read_bytes())
    elif win_source.is_file():
        head = win_source.read_bytes()[:4] if win_source.stat().st_size < 64 else None
        if head is None:
            with win_source.open("rb") as fp:
                head = fp.read(4)
        if head == b"PKR2":
            ingest_pkr(win_source.read_bytes())
        else:
            iso_files = read_iso9660_files(win_source)
            for name, body in iso_files.items():
                upper = Path(name).name.upper()
                if upper == "LEVEL.PKR":
                    ingest_pkr(body)
                elif upper.endswith(".DFX"):
                    dfx_map[Path(upper).stem] = body
                elif upper.endswith(".VD3"):
                    vd3_map[Path(upper).stem] = body
    else:
        raise PackError(f"Windows source not found: {win_source}")

    levels = {k: (dfx_map[k], vd3_map[k]) for k in sorted(dfx_map.keys() & vd3_map.keys())}
    if not levels:
        raise PackError(f"no paired .DFX/.VD3 level files found in {win_source}")
    return levels


def load_dreamcast_levels(
    dc_source: Path,
    *,
    include_small: bool = True,
    toolkit: Path | None = None,
) -> list[tuple[str, str, bytes, bytes]]:
    """Return list of (variant, LEVEL_UPPER, ddc_bytes, vdc_bytes).

    variant is 'root' or 'small'. Accepts a .gdi/.chd image or an extracted directory.
    """
    dc_source = dc_source.resolve()
    results: list[tuple[str, str, bytes, bytes]] = []

    if dc_source.is_dir():
        def scan_folder(folder: Path, variant: str) -> None:
            if not folder.is_dir():
                return
            ddcs = {p.stem.upper(): p for p in folder.iterdir() if p.is_file() and p.suffix.upper() == ".DDC"}
            vdcs = {p.stem.upper(): p for p in folder.iterdir() if p.is_file() and p.suffix.upper() == ".VDC"}
            for stem in sorted(ddcs.keys() & vdcs.keys()):
                results.append((variant, stem, ddcs[stem].read_bytes(), vdcs[stem].read_bytes()))

        scan_folder(dc_source, "root")
        if include_small:
            for child in dc_source.iterdir():
                if child.is_dir() and child.name.upper() == "SMALL":
                    scan_folder(child, "small")
                    break
    elif dc_source.is_file():
        tools_dir = (toolkit.resolve() if toolkit else (ROOT / "katana-recomp")) / "tools"
        if not (tools_dir / "gdrom.py").is_file():
            raise PackError(
                f"katana-recomp/tools/gdrom.py is required to read {dc_source.name}; "
                "initialize the submodule or pass an extracted Dreamcast folder"
            )
        if str(tools_dir) not in sys.path:
            sys.path.insert(0, str(tools_dir))
        import gdrom  # noqa: E402

        with gdrom.open_image(str(dc_source)) as disc:
            entries = {e.path.upper(): e for e in disc.walk() if not e.is_dir}
            for variant, prefix in (("root", "/"), ("small", "/SMALL/")):
                if variant == "small" and not include_small:
                    continue
                ddcs = {}
                vdcs = {}
                for path_u, entry in entries.items():
                    if not path_u.startswith(prefix):
                        continue
                    rel = path_u[len(prefix):]
                    if "/" in rel:
                        continue
                    if rel.endswith(".DDC"):
                        ddcs[rel[:-4]] = entry
                    elif rel.endswith(".VDC"):
                        vdcs[rel[:-4]] = entry
                for stem in sorted(ddcs.keys() & vdcs.keys()):
                    results.append((variant, stem, disc.read_file(ddcs[stem]), disc.read_file(vdcs[stem])))
    else:
        raise PackError(f"Dreamcast source not found: {dc_source}")

    if not results:
        raise PackError(f"no paired .DDC/.VDC level files found in {dc_source}")
    return results


# ---- Structural & pixel-verified texture pairing --------------------------------------------


def _extract_level_refs(level: fmt.Level, max_tex: int):
    data, ptrs = level.data, level.pointers
    terrain = struct.unpack_from("<I", data, 0)[0]
    num_faces = struct.unpack_from("<I", data, terrain + 0x20)[0]
    faces_at = struct.unpack_from("<I", data, terrain + 0x38)[0]
    mats_at = struct.unpack_from("<I", data, terrain + 0x44)[0]

    terrain_faces: list[int | None] = []
    for i in range(num_faces):
        _v0, _v1, _v2, attr, _norm, mo = struct.unpack_from("<6H", data, faces_at + 12 * i)
        if mo == 0xFFFF or (attr & 4) or (mo % 12 != 0):
            terrain_faces.append(None)
        else:
            tp = struct.unpack_from("<H", data, mats_at + mo + 6)[0]
            terrain_faces.append(tp if tp < max_tex else None)

    ani_groups: list[list[int]] = []
    if (terrain + 0x48) in ptrs:
        ani_ptr = struct.unpack_from("<I", data, terrain + 0x48)[0]
        if ani_ptr + 4 <= len(data):
            ani_count = struct.unpack_from("<I", data, ani_ptr)[0]
            if ani_count <= 256 and ani_ptr + 4 + 4 * ani_count <= len(data):
                for ai in range(ani_count):
                    if (ani_ptr + 4 + 4 * ai) not in ptrs:
                        continue
                    ap = struct.unpack_from("<I", data, ani_ptr + 4 + 4 * ai)[0]
                    if ap + 0x20 > len(data):
                        continue
                    base_tp = struct.unpack_from("<I", data, ap)[0]
                    num_frames = struct.unpack_from("<I", data, ap + 0x18)[0]
                    if num_frames > 128 or ap + 0x20 + 8 * num_frames > len(data):
                        continue
                    seq = [base_tp] if base_tp < max_tex else []
                    for fi in range(num_frames):
                        ftp = struct.unpack_from("<I", data, ap + 0x20 + 8 * fi)[0]
                        if ftp < max_tex:
                            seq.append(ftp)
                    ani_groups.append(seq)

    obj_faces: dict[tuple[str, int], list[int | None]] = {}
    for obj in level.objects:
        for mi, m in enumerate(obj.models):
            if (m.at + 0x14) not in ptrs:
                continue
            mfa = struct.unpack_from("<I", data, m.at + 0x14)[0]
            flist: list[int | None] = []
            for fi in range(m.faces):
                fo = mfa + 12 * fi
                if (fo + 8) in ptrs:
                    mt3 = struct.unpack_from("<I", data, fo + 8)[0]
                    tp = struct.unpack_from("<H", data, mt3 + 6)[0]
                    flist.append(tp if tp < max_tex else None)
                else:
                    flist.append(None)
            obj_faces[(obj.name, mi)] = flist

    return terrain_faces, ani_groups, obj_faces


def pair_structural(
    dc_level: fmt.Level,
    win_level: fmt.Level,
    dc_count: int,
    win_count: int,
) -> dict[int, tuple[int, str]]:
    """Pair Dreamcast logical texture indices to Windows .VD3 indices via shared geometry."""
    dc_tf, dc_ani, dc_of = _extract_level_refs(dc_level, dc_count)
    win_tf, win_ani, win_of = _extract_level_refs(win_level, win_count)

    pairs: dict[int, tuple[int, str]] = {}
    conflicts: set[int] = set()

    def record(a: int | None, b: int | None, source: str) -> None:
        if a is None or b is None:
            return
        prev = pairs.get(a)
        if prev is None:
            pairs[a] = (b, source)
        elif prev[0] != b:
            conflicts.add(a)

    if len(dc_tf) == len(win_tf):
        for a, b in zip(dc_tf, win_tf):
            record(a, b, "terrain")

    if len(dc_ani) == len(win_ani):
        for seq_a, seq_b in zip(dc_ani, win_ani):
            if len(seq_a) == len(seq_b):
                for a, b in zip(seq_a, seq_b):
                    record(a, b, "terrain_ani")

    for key, flist in dc_of.items():
        wlist = win_of.get(key)
        if wlist is not None and len(flist) == len(wlist):
            src = f"obj:{key[0]}"
            for a, b in zip(flist, wlist):
                record(a, b, src)

    for bad in conflicts:
        pairs.pop(bad, None)
    return pairs


# ---- Pure-stdlib image sampling, flipping, alpha compositing, and quality guards ------------


def expand_bgr555_rgba(body: bytes, width: int, height: int, *, opaque: bool) -> bytes:
    """Expand Windows BGR555 texels to RGBA8888 using exact 5->8 bit replication."""
    words = struct.unpack_from(f"<{width * height}H", body, 0)
    out = bytearray(width * height * 4)
    pos = 0
    if opaque:
        for v in words:
            r = v & 31
            g = (v >> 5) & 31
            b = (v >> 10) & 31
            out[pos] = (r << 3) | (r >> 2)
            out[pos + 1] = (g << 3) | (g >> 2)
            out[pos + 2] = (b << 3) | (b >> 2)
            out[pos + 3] = 255
            pos += 4
    else:
        for v in words:
            if v == 0:
                pos += 4
                continue
            r = v & 31
            g = (v >> 5) & 31
            b = (v >> 10) & 31
            out[pos] = (r << 3) | (r >> 2)
            out[pos + 1] = (g << 3) | (g >> 2)
            out[pos + 2] = (b << 3) | (b >> 2)
            out[pos + 3] = 255
            pos += 4
    return bytes(out)


def flip_rgba(rgba: bytes, width: int, height: int, *, flip_x: bool = False, flip_y: bool = False) -> bytes:
    if not flip_x and not flip_y:
        return rgba
    row_bytes = width * 4
    out = bytearray(len(rgba))
    for y in range(height):
        src_y = (height - 1 - y) if flip_y else y
        row = rgba[src_y * row_bytes:(src_y + 1) * row_bytes]
        if flip_x:
            dst_base = y * row_bytes
            for x in range(width):
                sx = (width - 1 - x) * 4
                dx = dst_base + x * 4
                out[dx:dx + 4] = row[sx:sx + 4]
        else:
            out[y * row_bytes:(y + 1) * row_bytes] = row
    return bytes(out)


def _sample_grid(rgba: bytes, width: int, height: int, size: int = 16) -> bytes:
    """Fast box/bilinear-approximated RGB+A thumbnail on a size x size grid (pure stdlib)."""
    out = bytearray(size * size * 4)
    pos = 0
    for gy in range(size):
        sy = min(height - 1, ((gy * 2 + 1) * height) // (2 * size))
        row_off = sy * width * 4
        for gx in range(size):
            sx = min(width - 1, ((gx * 2 + 1) * width) // (2 * size))
            idx = row_off + sx * 4
            out[pos:pos + 4] = rgba[idx:idx + 4]
            pos += 4
    return bytes(out)


def compare_rgba_grids(grid_a: bytes, grid_b: bytes) -> tuple[float, float, int]:
    """Return (visible_rgb_mae, alpha_mae, visible_count) between two equal-size RGBA grids."""
    rgb_err = 0
    alpha_err = 0
    vis = 0
    n = len(grid_a) // 4
    for i in range(0, len(grid_a), 4):
        aa = grid_a[i + 3]
        ab = grid_b[i + 3]
        alpha_err += abs(aa - ab)
        if aa > 128 and ab > 128:
            rgb_err += abs(grid_a[i] - grid_b[i]) + abs(grid_a[i + 1] - grid_b[i + 1]) + abs(grid_a[i + 2] - grid_b[i + 2])
            vis += 1
    if vis == 0:
        # Compare all pixels if both images are nearly transparent or all-keyed.
        all_err = sum(
            abs(grid_a[i] - grid_b[i]) + abs(grid_a[i + 1] - grid_b[i + 1]) + abs(grid_a[i + 2] - grid_b[i + 2])
            for i in range(0, len(grid_a), 4)
        )
        return all_err / (n * 3), alpha_err / n, 0
    return rgb_err / (vis * 3), alpha_err / n, vis


def resample_channel_bilinear(src_rgba: bytes, sw: int, sh: int, dw: int, dh: int, channel: int) -> bytes:
    """Bilinearly resample one channel (0=R,1=G,2=B,3=A) from (sw,sh) to (dw,dh)."""
    if sw == dw and sh == dh:
        return src_rgba[channel::4]
    out = bytearray(dw * dh)
    for dy in range(dh):
        fy = (dy + 0.5) * sh / dh - 0.5
        y0 = max(0, min(sh - 1, int(fy) if fy >= 0 else 0))
        y1 = min(sh - 1, y0 + 1)
        wy = max(0.0, min(1.0, fy - y0))
        r0 = y0 * sw * 4 + channel
        r1 = y1 * sw * 4 + channel
        row_out = dy * dw
        for dx in range(dw):
            fx = (dx + 0.5) * sw / dw - 0.5
            x0 = max(0, min(sw - 1, int(fx) if fx >= 0 else 0))
            x1 = min(sw - 1, x0 + 1)
            wx = max(0.0, min(1.0, fx - x0))
            v00 = src_rgba[r0 + x0 * 4]
            v10 = src_rgba[r0 + x1 * 4]
            v01 = src_rgba[r1 + x0 * 4]
            v11 = src_rgba[r1 + x1 * 4]
            top = v00 + (v10 - v00) * wx
            bot = v01 + (v11 - v01) * wx
            out[row_out + dx] = int(top + (bot - top) * wy + 0.5)
    return bytes(out)


def _heal_interior_cutout_black(
    win_rgba: bytes, ww: int, wh: int, dc_rgba: bytes, dw: int, dh: int
) -> tuple[bytes, int]:
    """Restore alpha=255 for Windows 0x0000 black pixels strictly inside DC opaque areas.

    Windows BGR555 uses 0x0000 for transparent cutouts, which can punch pinholes into
    pure-black interior details (such as black text or symbols inside an opaque sign).
    Checking the 4-connected Dreamcast neighborhood preserves sharp outer cutout edges
    while healing interior black pixels.
    """
    dc_a = dc_rgba[3::4]
    strict = bytearray(dw * dh)
    for y in range(dh):
        y_up = max(0, y - 1) * dw
        y_mid = y * dw
        y_dn = min(dh - 1, y + 1) * dw
        for x in range(dw):
            x_l = max(0, x - 1)
            x_r = min(dw - 1, x + 1)
            if (
                dc_a[y_mid + x] >= 128
                and dc_a[y_mid + x_l] >= 128
                and dc_a[y_mid + x_r] >= 128
                and dc_a[y_up + x] >= 128
                and dc_a[y_dn + x] >= 128
            ):
                strict[y_mid + x] = 1

    healed = 0
    out = bytearray(win_rgba)
    for wy in range(wh):
        dy = min(dh - 1, (wy * dh) // wh)
        dy_row = dy * dw
        w_row = wy * ww * 4
        for wx in range(ww):
            a_off = w_row + wx * 4 + 3
            if out[a_off] == 0:
                dx = min(dw - 1, (wx * dw) // ww)
                if strict[dy_row + dx]:
                    out[a_off] = 255
                    healed += 1
    return (bytes(out), healed) if healed else (win_rgba, 0)


def _cutout_mip2_survival(rgba: bytes, width: int, height: int, *, threshold: float = 0.85) -> float:
    """Measure opaque coverage survival after two 2x2 box-filter mipmap steps.

    katana-recomp's kr_gl.c calls glGenerateMipmap on every pack texture; on thin
    punch-through cutouts (scaffolds, sawhorse legs, wireframes), box-averaged alpha
    drops below PT_ALPHA_REF at mip level 2 and erodes distant struts.
    """
    if width < 16 or height < 16:
        return 1.0
    a0 = [1.0 if a >= 128 else 0.0 for a in rgba[3::4]]
    cov0 = sum(a0) / len(a0)
    if cov0 <= 0.0 or cov0 >= 1.0:
        return 1.0

    def box_down(buf: list[float], bw: int, bh: int) -> tuple[list[float], int, int]:
        nw, nh = max(1, bw // 2), max(1, bh // 2)
        out = [0.0] * (nw * nh)
        for y in range(nh):
            y0 = (2 * y) * bw
            y1 = min(bh - 1, 2 * y + 1) * bw
            row = y * nw
            for x in range(nw):
                x0 = 2 * x
                x1 = min(bw - 1, x0 + 1)
                out[row + x] = 0.25 * (buf[y0 + x0] + buf[y0 + x1] + buf[y1 + x0] + buf[y1 + x1])
        return out, nw, nh

    f1, w1, h1 = box_down(a0, width, height)
    f2, _w2, _h2 = box_down(f1, w1, h1)
    cov2 = sum(1 for v in f2 if v >= threshold) / len(f2)
    return cov2 / cov0


def convert_windows_for_dreamcast(
    dc_slot: DcSlot,
    dc_rgba: bytes,
    win_entry: WinEntry,
    *,
    max_mae: float = 20.0,
    include_smooth_alpha: bool = True,
    keep_thin_cutouts: bool = False,
) -> tuple[bytes, float, str] | None:
    """Convert a paired Windows .VD3 texture into RGBA bytes aligned to the Dreamcast slot.

    Returns (rgba_bytes, vis_rgb_mae, note) or None if the texture should be skipped.
    """
    dtex = dc_slot.texture
    wtex = win_entry.texture
    ww, wh = wtex.width, wtex.height

    # Never downgrade true native detail when Dreamcast carries higher resolution.
    if ww * wh < dc_slot.orig_width * dc_slot.orig_height:
        return None
    if not dc_slot.has_spvr and ww * wh < dtex.width * dtex.height:
        return None

    dc_alphas = dc_rgba[3::4]
    has_dc_zero = 0 in dc_alphas
    has_dc_mid = dtex.pixel == 2 and any(0 < a < 255 for a in dc_alphas)

    if has_dc_mid and not include_smooth_alpha:
        return None

    # RGB565 (pixel=1) and fully opaque ARGB1555/4444 textures must never punch holes in black.
    force_opaque = (dtex.pixel == 1) or (not has_dc_zero and not has_dc_mid)
    win_rgba = expand_bgr555_rgba(wtex.body, ww, wh, opaque=force_opaque)

    # Check negative width/height mirroring hint empirically against the Dreamcast texture.
    dc_grid = _sample_grid(dc_rgba, dtex.width, dtex.height, 16)
    best_rgba = win_rgba
    best_mae, best_amae, _ = compare_rgba_grids(dc_grid, _sample_grid(win_rgba, ww, wh, 16))
    flip_note = ""
    if win_entry.signed_width < 0 or win_entry.signed_height < 0:
        cand = flip_rgba(win_rgba, ww, wh, flip_x=win_entry.signed_width < 0, flip_y=win_entry.signed_height < 0)
        c_mae, c_amae, _ = compare_rgba_grids(dc_grid, _sample_grid(cand, ww, wh, 16))
        if c_mae + 1.0 < best_mae:
            best_rgba, best_mae, best_amae = cand, c_mae, c_amae
            flip_note = "mirrored"

    # Guard against color-swapped racer variants (0x2000), DC-only UI icons, or mismatched art.
    limit = min(max_mae, 14.0) if (dc_slot.flags & SPVR_FLAG_MULTI12) else max_mae
    if best_mae > limit:
        return None

    note = flip_note or ("opaque" if force_opaque else "cutout")

    if has_dc_mid:
        # Preserve Dreamcast's smooth 4-bit alpha gradients over Windows' uncompressed RGB.
        dc_a = resample_channel_bilinear(dc_rgba, dtex.width, dtex.height, ww, wh, 3)
        merged = bytearray(best_rgba)
        for i, alpha_val in enumerate(dc_a):
            merged[4 * i + 3] = alpha_val
        best_rgba = bytes(merged)
        note = "smooth-alpha"
    elif not force_opaque:
        if best_amae > 20.0:
            # Large opaque-black region in Dreamcast ARGB1555: restore DC alpha mask.
            dc_a = resample_channel_bilinear(dc_rgba, dtex.width, dtex.height, ww, wh, 3)
            merged = bytearray(best_rgba)
            for i in range(ww * wh):
                if merged[4 * i + 3] == 0 and dc_a[i] >= 128:
                    merged[4 * i + 3] = 255
            best_rgba = bytes(merged)
            note = "cutout+dc-black"
        else:
            # Heal interior black-ink pinholes (e.g. black symbols on signs) without softening edges.
            best_rgba, healed = _heal_interior_cutout_black(best_rgba, ww, wh, dc_rgba, dtex.width, dtex.height)
            if healed:
                note = f"{note}+healed-black"

        # Skip thin punch-through cutouts whose bars/legs erode under GL box-filtered mipmaps.
        if not keep_thin_cutouts and _cutout_mip2_survival(best_rgba, ww, wh) < 0.85:
            return None

    # Skip zero-gain textures that are already byte-identical to Dreamcast at the same size.
    if ww == dtex.width and wh == dtex.height and best_rgba == dc_rgba:
        return None

    return best_rgba, best_mae, note


def pair_visual_fallback(
    dc_slots: list[DcSlot],
    dc_decoded: dict[int, tuple[int, bytes]],
    win_entries: list[WinEntry],
    existing_pairs: dict[int, tuple[int, str]],
    *,
    max_visual_mae: float = 10.0,
) -> dict[int, tuple[int, str]]:
    """Pair remaining unreferenced slots (e.g. 2D UI / Park Map sprites) via strict RGB match."""
    used_win = {b for b, _ in existing_pairs.values()}
    win_grids: dict[int, bytes] = {}
    for w in win_entries:
        if w.index in used_win:
            continue
        wrgba = expand_bgr555_rgba(w.texture.body, w.texture.width, w.texture.height, opaque=False)
        win_grids[w.index] = _sample_grid(wrgba, w.texture.width, w.texture.height, 16)

    added: dict[int, tuple[int, str]] = {}
    for slot in dc_slots:
        if slot.index in existing_pairs or (slot.flags & SPVR_FLAG_MULTI12):
            continue
        if slot.index not in dc_decoded:
            continue
        _digest, drgba = dc_decoded[slot.index]
        dgrid = _sample_grid(drgba, slot.texture.width, slot.texture.height, 16)
        # Skip flat / solid-color textures where visual matching is inherently ambiguous.
        sample_colors = {(dgrid[i] >> 4, dgrid[i + 1] >> 4, dgrid[i + 2] >> 4) for i in range(0, len(dgrid), 4) if dgrid[i + 3] > 128}
        if len(sample_colors) < 4:
            continue

        best_idx = -1
        best_err = 999.0
        second_err = 999.0
        for wi, wgrid in win_grids.items():
            if wi in used_win:
                continue
            we = win_entries[wi]
            if we.texture.width * we.texture.height < slot.orig_width * slot.orig_height:
                continue
            err, amae, vis = compare_rgba_grids(dgrid, wgrid)
            if vis < 16 or amae > 35.0:
                continue
            if err < best_err:
                second_err = best_err
                best_err = err
                best_idx = wi
            elif err < second_err:
                second_err = err

        if best_idx >= 0 and best_err <= max_visual_mae and (second_err - best_err >= 3.0 or best_err <= 2.5):
            added[slot.index] = (best_idx, "visual")
            used_win.add(best_idx)
    return added


# ---- Pack builder entry point ---------------------------------------------------------------


@dataclass
class BuildStats:
    levels_processed: int = 0
    dc_slots_seen: int = 0
    paired_structural: int = 0
    paired_visual: int = 0
    written_images: int = 0
    higher_res_images: int = 0
    dedup_skipped: int = 0
    quality_skipped: int = 0
    detail_images: int = 0


def detail_class(dc: tuple[int, int], used: tuple[int, int], stored: tuple[int, int],
                 source: str, mae: float) -> str:
    """Explain a conservative upgrade using dimensions of artwork, ignoring padding.

    The stricter profile needs a geometry match, at least one larger dimension,
    neither dimension smaller, and average sampled RGB error at most 12/255.
    Keep the existing full pack available for an uncompressed same-size option.
    """
    if any(d <= 0 or u <= 0 or u > w for d, u, w in zip(dc, used, stored)):
        return "unknown"
    if any(u < d for u, d in zip(used, dc)):
        return "reduced-axis"
    if used == dc:
        return "same"
    if source not in ("terrain", "terrain_ani") and not source.startswith("obj:"):
        return "visual"
    if not 0 <= mae <= 12.0:
        return "colour"
    return "detail"


def build_pack(
    dc_source: Path,
    win_source: Path,
    out_dir: Path,
    *,
    levels_filter: set[str] | None = None,
    include_small: bool = True,
    include_smooth_alpha: bool = True,
    visual_fallback: bool = True,
    only_higher_res: bool = False,
    detail_only: bool = False,
    keep_thin_cutouts: bool = False,
    max_mae: float = 20.0,
    toolkit: Path | None = None,
    quiet: bool = False,
    on_image: Callable[[str, int, int, bytes], None] | None = None,
) -> BuildStats:
    out = outside_checkouts(out_dir)
    if detail_only and any(out.iterdir()):
        raise PackError("Choose an empty output folder for the detail profile to avoid mixing packs.")
    win_levels = load_windows_levels(win_source)
    dc_levels = load_dreamcast_levels(dc_source, include_small=include_small, toolkit=toolkit)

    stats = BuildStats()
    seen_digests: set[int] = set()
    manifest_rows: list[str] = [
        "file\tvariant\tlevel\tdc_idx\twin_idx\twin_name\tdc_vram\tdc_orig\twin_size\tdc_pixel\tpair_src\tvis_rgb_mae\tnote\twin_used\tselection"
    ]

    for variant, stem, ddc_bytes, vdc_bytes in dc_levels:
        if levels_filter and stem not in levels_filter:
            continue
        if stem not in win_levels:
            continue
        dfx_bytes, vd3_bytes = win_levels[stem]
        dc_level = fmt.read_level(ddc_bytes)
        win_level = fmt.read_level(dfx_bytes)
        dc_slots = read_vdc_logical(vdc_bytes)
        win_entries = read_vd3_detailed(vd3_bytes)

        stats.levels_processed += 1
        stats.dc_slots_seen += len(dc_slots)

        pairs = pair_structural(dc_level, win_level, len(dc_slots), len(win_entries))
        stats.paired_structural += len(pairs)

        # Decode needed Dreamcast textures (all slots if visual_fallback is enabled).
        dc_decoded: dict[int, tuple[int, bytes]] = {}
        indices_to_decode = range(len(dc_slots)) if visual_fallback else sorted(pairs)
        for idx in indices_to_decode:
            slot = dc_slots[idx]
            if slot.texture.pixel not in (0, 1, 2):
                continue
            dc_decoded[idx] = dreamcast_digest_and_rgba(slot.texture)

        if visual_fallback:
            extra = pair_visual_fallback(dc_slots, dc_decoded, win_entries, pairs)
            pairs.update(extra)
            stats.paired_visual += len(extra)

        level_written = 0
        level_hi = 0
        for dc_idx, (win_idx, pair_src) in sorted(pairs.items()):
            if dc_idx not in dc_decoded:
                continue
            slot = dc_slots[dc_idx]
            win_entry = win_entries[win_idx]
            digest, dc_rgba = dc_decoded[dc_idx]

            is_higher_res = (
                win_entry.texture.width * win_entry.texture.height > slot.texture.width * slot.texture.height
                or win_entry.used_width * win_entry.used_height > slot.orig_width * slot.orig_height
            )
            if only_higher_res and not is_higher_res:
                continue

            if digest in seen_digests:
                stats.dedup_skipped += 1
                continue

            converted = convert_windows_for_dreamcast(
                slot,
                dc_rgba,
                win_entry,
                max_mae=max_mae,
                include_smooth_alpha=include_smooth_alpha,
                keep_thin_cutouts=keep_thin_cutouts,
            )
            if converted is None:
                stats.quality_skipped += 1
                continue

            out_rgba, vis_mae, note = converted
            used = (win_entry.used_width, win_entry.used_height)
            selection = detail_class((slot.orig_width, slot.orig_height), used,
                                     (win_entry.texture.width, win_entry.texture.height), pair_src, vis_mae)
            # Same first accepted pair for a digest in both profiles.
            seen_digests.add(digest)
            if selection == "detail":
                stats.detail_images += 1
            elif detail_only:
                continue
            fname = texpack_filename(slot.texture.width, slot.texture.height, digest)
            (out / fname).write_bytes(fmt.png(win_entry.texture.width, win_entry.texture.height, out_rgba))
            if on_image is not None:
                on_image(fname, win_entry.texture.width, win_entry.texture.height, out_rgba)
            stats.written_images += 1
            level_written += 1
            if is_higher_res:
                stats.higher_res_images += 1
                level_hi += 1

            manifest_rows.append(
                f"{fname}\t{variant}\t{stem}\t{dc_idx}\t{win_idx}\t{win_entry.texture.name}\t"
                f"{slot.texture.width}x{slot.texture.height}\t{slot.orig_width}x{slot.orig_height}\t"
                f"{win_entry.texture.width}x{win_entry.texture.height}\t{slot.texture.pixel}\t"
                f"{pair_src}\t{vis_mae:.2f}\t{note}\t{used[0]}x{used[1]}\t{selection}"
            )

        if not quiet:
            print(
                f"  {variant:5s} {stem:10s}: paired {len(pairs):3d}/{len(dc_slots):3d} -> "
                f"wrote {level_written:3d} unique PNGs ({level_hi:2d} higher-res)",
                flush=True,
            )

    (out / "manifest.tsv").write_text("\n".join(manifest_rows) + "\n", encoding="utf-8")
    if not quiet:
        print(
            f"\nWindows texture pack written to {out}:\n"
            f"  {stats.written_images} unique PNG textures ({stats.higher_res_images} higher-res) "
            f"across {stats.levels_processed} level sets, {stats.detail_images} detail upgrades\n"
            f"  ({stats.paired_structural} structural + {stats.paired_visual} visual pairs, "
            f"{stats.dedup_skipped} shared duplicates, {stats.quality_skipped} skipped by quality/size guards)\n"
            f"Use with: kr_play <disc> --textures {out}",
            flush=True,
        )
    return stats


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("dc_source", type=Path, help="Dreamcast .gdi/.chd disc image or extracted folder")
    parser.add_argument("win_source", type=Path, help="Windows .iso (WDWQMRT_UK.ISO), LEVEL.PKR, or extracted folder")
    parser.add_argument("out_dir", type=Path, help="Output folder OUTSIDE any Git checkout")
    parser.add_argument("--levels", nargs="+", help="Only process these level stems (e.g. roknrol1 blizz01)")
    parser.add_argument("--no-small", action="store_true", help="Skip /SMALL/ 3-4 player level sets")
    parser.add_argument("--skip-4444", action="store_true", help="Skip Dreamcast ARGB4444 smooth-alpha textures")
    parser.add_argument("--no-visual-fallback", action="store_true", help="Use structural geometry pairing only")
    parser.add_argument("--detail-only", action="store_true", help="Only measured detail gains with a structural match")
    parser.add_argument("--only-higher-res", action="store_true", help="Only emit textures with higher resolution on Windows")
    parser.add_argument("--keep-thin-cutouts", action="store_true",
                        help="Include thin ARGB1555 cutouts even if box mipmaps erode narrow struts at distance")
    parser.add_argument("--max-mae", type=float, default=20.0, help="Maximum allowed visible RGB MAE (default: 20.0)")
    parser.add_argument("--toolkit", type=Path, help="Optional path to katana-recomp directory for .gdi/.chd reading")
    parser.add_argument("--quiet", action="store_true", help="Suppress per-level progress output")
    args = parser.parse_args(argv)
    try:
        filt = {name.upper() for name in args.levels} if args.levels else None
        build_pack(
            args.dc_source,
            args.win_source,
            args.out_dir,
            levels_filter=filt,
            include_small=not args.no_small,
            include_smooth_alpha=not args.skip_4444,
            visual_fallback=not args.no_visual_fallback,
            only_higher_res=args.only_higher_res,
            detail_only=args.detail_only,
            keep_thin_cutouts=args.keep_thin_cutouts,
            max_mae=args.max_mae,
            toolkit=args.toolkit,
            quiet=args.quiet,
        )
        return 0
    except (PackError, fmt.FormatError, OSError) as exc:
        print(f"win_textures: {exc}", file=sys.stderr)
        return 2


if __name__ == "__main__":
    sys.exit(main())
