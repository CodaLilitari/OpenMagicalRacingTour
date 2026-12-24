"""Readers for the files of Walt Disney World Quest: Magical Racing Tour. Read-only.

Covers all three versions: the archives (PlayStation BIGFILE.DAT, Windows *.PKR), the level
files (the same layout as .DRM, .DDC and .DFX), and the texture files (.VRM, .VDC, .VD3).
docs/formats.md describes each one and says how it was worked out.

Standard library only, Python 3.10 or newer. Pictures are (width, height, RGBA bytes).
"""

from __future__ import annotations

import struct
import zlib
from dataclasses import dataclass, field
from functools import lru_cache


class FormatError(ValueError):
    """The file is not what the reader expects."""


def _need(condition, message):
    if not condition:
        raise FormatError(message)


def _u32(data, at):
    _need(0 <= at <= len(data) - 4, f"a value at {at:#x} lies outside the file")
    return struct.unpack_from("<I", data, at)[0]


def _name(raw):
    return raw.split(b"\0")[0].decode("latin-1")


# ---- archives -------------------------------------------------------------------------------


def unpack_lz(data, size):
    """PlayStation BIGFILE.DAT compression. Returns the unpacked bytes.

    A 16-bit control word, lowest bit first: 0 is one literal byte, 1 is two bytes that copy
    (first & 15) + 1 bytes from (first >> 4) * 256 + second bytes back.
    """
    out = bytearray()
    at = 0
    try:
        while len(out) < size:
            control = data[at] | data[at + 1] << 8
            at += 2
            for bit in range(16):
                if len(out) >= size:
                    break
                if control >> bit & 1:
                    first, second = data[at], data[at + 1]
                    at += 2
                    start = len(out) - (first >> 4 << 8 | second)
                    _need(0 <= start < len(out), "a copy starts before the output")
                    for i in range((first & 15) + 1):
                        out.append(out[start + i])
                else:
                    out.append(data[at])
                    at += 1
    except IndexError:
        raise FormatError("the packed data ends early") from None
    _need(len(out) == size, "the last copy runs past the stated size")
    return bytes(out)


def read_bigfile(data):
    """PlayStation BIGFILE.DAT: yields (number, name hash, unpacked bytes)."""
    count = _u32(data, 0)
    _need(4 + 24 * count <= len(data), "not a BIGFILE: the table is longer than the file")
    for i in range(count):
        name_hash, size, packed, at = struct.unpack_from("<4I", data, 4 + 24 * i)
        _need(at + (packed or size) <= len(data), f"entry {i} lies outside the file")
        body = data[at:at + (packed or size)]
        yield i, name_hash, unpack_lz(body, size) if packed else bytes(body)


def read_pkr(data):
    """Windows PKR2 archive: yields (directory, file name, unpacked bytes)."""
    _need(data[:4] == b"PKR2", "not a PKR2 archive")
    _version, directories, _files = struct.unpack_from("<3I", data, 4)
    for i in range(directories):
        entry = 16 + 40 * i
        at, count = _u32(data, entry + 32), _u32(data, entry + 36)
        for k in range(count):
            row = at + 48 * k
            _need(row + 48 <= len(data), "a file entry lies outside the archive")
            how, start, size, packed = struct.unpack_from("<4I", data, row + 32)
            body = bytes(data[start:start + packed])
            if how != 0xFFFFFFFE:
                body = zlib.decompress(body)
            _need(len(body) == size, f"{_name(data[row:row + 32])}: wrong size")
            yield _name(data[entry:entry + 32]), _name(data[row:row + 32]), body


# ---- levels ---------------------------------------------------------------------------------


@dataclass
class Model:
    at: int
    vertices: int
    segments: int
    faces: int


@dataclass
class LevelObject:
    at: int
    name: str
    script: str
    animations: int
    models: list[Model] = field(default_factory=list)


@dataclass
class Level:
    data: bytes                  # without the relocation table
    pointers: frozenset[int]     # where in `data` the pointers are
    terrain_vertices: int
    terrain_faces: int
    objects: list[LevelObject]


def read_level(raw):
    """A level (.DRM on PlayStation, .DDC on Dreamcast, .DFX on Windows)."""
    count = _u32(raw, 0)
    start = ((count >> 9) + 1) * 0x800
    _need(count and start < len(raw), "not a level file")
    pointers = frozenset(struct.unpack_from(f"<{count}I", raw, 8))
    data = bytes(raw[start:])
    _need(0 in pointers and 0x3C in pointers, "not a level file: no terrain or object pointer")
    terrain, table = _u32(data, 0), _u32(data, 0x3C)

    def text(at):
        return _name(data[_u32(data, at):][:8]) if at in pointers else ""

    objects = []
    slot = table
    while slot in pointers and _u32(data, slot) != table:      # the list ends pointing at itself
        at = _u32(data, slot)
        slot += 4
        models, animations = struct.unpack_from("<2H", data, at + 0x0C)
        item = LevelObject(at, text(at + 0x28).rstrip("_"), text(at + 0x24), animations)
        if at + 0x10 in pointers:
            listed = _u32(data, at + 0x10)
            for i in range(models):
                if listed + 4 * i in pointers:
                    model = _u32(data, listed + 4 * i)
                    item.models.append(Model(model, *struct.unpack_from("<3H", data, model)))
        objects.append(item)
    return Level(data, pointers, _u32(data, terrain + 0x18), _u32(data, terrain + 0x20), objects)


# ---- textures -------------------------------------------------------------------------------


@dataclass
class Texture:
    width: int
    height: int
    name: str                    # Windows only
    kind: str
    mipmaps: bool
    body: bytes
    pixel: int = 1               # Dreamcast pixel format: 0 is 1555, 1 is 565, 2 is 4444

    def rgba(self):
        """The picture as RGBA bytes, top row first."""
        if self.kind == "bgr555":
            return _expand(struct.unpack(f"<{self.width * self.height}H", self.body), "bgr555")
        return _expand(_dreamcast_words(self), ("1555", "565", "4444")[self.pixel])


def _expand(words, layout):
    out = bytearray(len(words) * 4)
    for i, v in enumerate(words):
        if layout == "565":
            r, g, b, a = (v >> 11) * 255 // 31, (v >> 5 & 63) * 255 // 63, (v & 31) * 255 // 31, 255
        elif layout == "1555":
            r, g, b, a = (v >> 10 & 31) * 255 // 31, (v >> 5 & 31) * 255 // 31, (v & 31) * 255 // 31, (v >> 15) * 255
        elif layout == "4444":
            r, g, b, a = (v >> 8 & 15) * 17, (v >> 4 & 15) * 17, (v & 15) * 17, (v >> 12) * 17
        else:                    # red in the low bits; an all-zero texel is transparent
            r, g, b, a = (v & 31) * 255 // 31, (v >> 5 & 31) * 255 // 31, (v >> 10 & 31) * 255 // 31, 255 if v else 0
        out[4 * i:4 * i + 4] = bytes((r, g, b, a))
    return bytes(out)


@lru_cache(None)
def _spread(value):
    """The bits of `value` moved to every other bit."""
    return sum((value >> bit & 1) << 2 * bit for bit in range(11))


def _dreamcast_words(texture):
    width, height, body = texture.width, texture.height, texture.body
    if texture.kind == "rectangle":
        return struct.unpack_from(f"<{width * height}H", body, 0)
    _need(width == height, "a twiddled texture that is not square")
    if texture.kind == "twiddled":
        skip = (4 ** (width.bit_length() - 1) - 1) // 3 + 1 if texture.mipmaps else 0
        words = struct.unpack_from(f"<{width * width}H", body, 2 * skip)
        return [words[_spread(y) | _spread(x) << 1] for y in range(height) for x in range(width)]
    # Vector quantised: a book of 2x2 blocks, then one index per block in twiddled order.
    codes = 256
    if texture.kind == "small vq":
        codes = {8: 16, 16: 16, 32: 64 if texture.mipmaps else 32}.get(width, 128 if width == 64 else 256)
    blocks = width // 2
    skip = 8 * codes + (1 + (4 ** (blocks.bit_length() - 1) - 1) // 3 if texture.mipmaps else 0)
    out = [0] * (width * width)
    for by in range(blocks):
        for bx in range(blocks):
            code = min(body[skip + (_spread(by) | _spread(bx) << 1)], codes - 1)
            texels = struct.unpack_from("<4H", body, 8 * code)       # top left, bottom left, then right
            at = 2 * by * width + 2 * bx
            out[at], out[at + width], out[at + 1], out[at + width + 1] = texels
    return out


_DREAMCAST_KINDS = {1: ("twiddled", False), 2: ("twiddled", True), 3: ("vq", False), 4: ("vq", True),
                    9: ("rectangle", False), 16: ("small vq", False), 17: ("small vq", True)}


def read_vdc(data):
    """Dreamcast .VDC: the textures of a level, in the order its materials name them."""
    count, at, out = _u32(data, 0), 4, []
    while len(out) < count:
        if data[at:at + 4] == b"sPVR":           # the size before it was stretched, not needed here
            at += 8
        _need(data[at:at + 4] == b"PVRT", f"texture {len(out)}: no PVRT header at {at:#x}")
        length, layout, width, height = struct.unpack_from("<IIHH", data, at + 4)
        _need((layout >> 8 & 255) in _DREAMCAST_KINDS, f"texture {len(out)}: unknown layout {layout:#x}")
        kind, mipmaps = _DREAMCAST_KINDS[layout >> 8 & 255]
        out.append(Texture(width, height, "", kind, mipmaps, bytes(data[at + 16:at + 8 + length]), layout & 255))
        at += 8 + length
    return out


def read_vd3(data):
    """Windows .VD3: the textures of a level. A negative size means mirrored in that direction."""
    count, at, out = _u32(data, 0), 4, []
    while len(out) < count:
        _need(at + 24 <= len(data), f"texture {len(out)} lies outside the file")
        width, height = (abs(v) for v in struct.unpack_from("<2h", data, at))
        size = 2 * width * height
        out.append(Texture(width, height, _name(data[at + 8:at + 24]), "bgr555", False,
                           bytes(data[at + 24:at + 24 + size])))
        _need(len(out[-1].body) == size, f"texture {len(out) - 1} is cut short")
        at += 24 + size
    return out


class VideoMemory:
    """PlayStation .VRM: the right-hand 512 x 512 words of video memory while a level runs."""

    def __init__(self, data):
        _need(len(data) >= 20 + 2 * 512 * 512, "not a VRM file")
        self.words = struct.unpack_from(f"<{512 * 512}H", data, 20)

    def _word(self, x, y):
        return self.words[(y & 511) * 512 + (x - 512) % 512]

    def rectangle(self, page, palette, left, top, right, bottom):
        """The texels a material uses, corners included: (width, height, RGBA bytes)."""
        base_x, base_y, depth = (page & 15) * 64, (page >> 4 & 1) * 256, page >> 7 & 3
        clut_x, clut_y = (palette & 63) * 16, palette >> 6 & 511
        words = []
        for v in range(top, bottom + 1):
            for u in range(left, right + 1):
                if depth == 0:
                    index = self._word(base_x + u // 4, base_y + v) >> 4 * (u % 4) & 15
                elif depth == 1:
                    index = self._word(base_x + u // 2, base_y + v) >> 8 * (u % 2) & 255
                else:
                    words.append(self._word(base_x + u, base_y + v))
                    continue
                words.append(self._word(clut_x + index, clut_y))
        return right - left + 1, bottom - top + 1, _expand(words, "bgr555")


def png(width, height, rgba):
    """A PNG file, for looking at a texture. Never commit one: it is still the game's texture."""
    def chunk(kind, body):
        return struct.pack(">I", len(body)) + kind + body + struct.pack(">I", zlib.crc32(kind + body))
    rows = b"".join(b"\0" + rgba[4 * width * y:4 * width * (y + 1)] for y in range(height))
    return (b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">2I5B", width, height, 8, 6, 0, 0, 0)) +
            chunk(b"IDAT", zlib.compress(rows)) + chunk(b"IEND", b""))
