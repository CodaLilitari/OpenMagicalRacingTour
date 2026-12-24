"""Readers for the files of Walt Disney World Quest: Magical Racing Tour. Read-only.

Covers all three versions: the archives (PlayStation BIGFILE.DAT, Windows *.PKR), the level
files (the same layout as .DRM, .DDC and .DFX, including animations, splines, signals and
tagged script blocks), PlayStation script overlays (.BIN), the texture files (.VRM, .VDC,
.VD3), and the sound formats (Dreamcast .KAT/.SNC/.STR, Windows .SD3, PlayStation aSND/aSMP).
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


def _s32(data, at):
    _need(0 <= at <= len(data) - 4, f"a value at {at:#x} lies outside the file")
    return struct.unpack_from("<i", data, at)[0]


def _u16(data, at):
    _need(0 <= at <= len(data) - 2, f"a value at {at:#x} lies outside the file")
    return struct.unpack_from("<H", data, at)[0]


def _s16(value):
    value &= 0xFFFF
    return value - 0x10000 if value >= 0x8000 else value


def _name(raw):
    return raw.split(b"\0")[0].decode("latin-1")


# ---- archives -------------------------------------------------------------------------------


def bigfile_hash(path):
    """PlayStation BIGFILE.DAT path hash (PSX 0x8004B970), e.g. '\\gk\\level\\auto\\auto01\\auto01.drm'."""
    raw = path.upper().encode("ascii")
    total = sum(raw)
    weighted_xor = 0
    for index, byte in enumerate(raw):
        weighted_xor ^= byte * index
    return ((len(raw) << 24) | (total << 12) | weighted_xor) & 0xFFFFFFFF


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


# ---- animations, splines, signals and scripts (in level files and PSX overlays) -------------

# G2Anim codec 4 (4-bit IMA-style ADPCM delta) tables from 1ST_READ.BIN (0x8C13CB40, 0x8C13CB50).
G2ANIM_ADPCM_INDEX_DELTA = (
    -1, -2, -1, -1, 1, 2, 4, 7,
    -1, -2, -1, -1, 1, 2, 4, 7,
)
G2ANIM_ADPCM_STEP_TABLE = (
    7, 8, 9, 10, 11, 12, 13, 14, 16, 18, 20, 22, 24, 26, 29, 32,
    35, 38, 41, 45, 49, 53, 57, 62, 67, 72, 79, 85, 91, 97, 104, 111,
    118, 126, 107, 115, 124, 133, 142, 152, 162, 173, 184, 196, 208, 221, 234, 248,
    262, 277, 293, 309, 326, 343, 361, 380, 400, 421, 443, 466, 491, 518, 547, 579,
)

G2ANIM_CODEC_NAMES = {0: "raw", 2: "const", 4: "adpcm", 6: "linear"}
G2ANIM_TRACK_NAMES = ("rot", "scale", "trans")


@dataclass
class AnimationChannel:
    segment: int
    track: str                   # "rot", "scale", or "trans"
    axis: int                    # 0=X, 1=Y, 2=Z
    codec: int                   # 0=raw, 2=const, 4=adpcm, 6=linear
    offset: int
    size: int
    values: tuple[int, ...] | None = None


@dataclass
class LevelAnimation:
    object_name: str
    index: int
    at: int
    name: str
    declared_channels: int       # u16 at G2AnimKeylist + 0x00
    key_count: int               # u16 at G2AnimKeylist + 0x02
    num_segments: int            # model[0] + 0x06 (actual segment count read by 0x8C06E060)
    track_mask: int              # byte 0 of header bitstream (bit 0=rot, 1=scale, 2=trans)
    channels: list[AnimationChannel] = field(default_factory=list)


def _decode_g2_channel(data, pos, codec, key_count):
    if codec == 0:
        size = 2 * key_count
        _need(pos + size <= len(data), f"raw animation channel at {pos:#x} runs past level data")
        return size, struct.unpack_from(f"<{key_count}h", data, pos)
    if codec == 2:
        word = _u16(data, pos)
        value = _s16((word << 3) & 0xFFFF) >> 3
        return 2, (value,) * key_count
    if codec == 4:
        size = 4 + 2 * ((key_count + 2) >> 2)
        _need(pos + size <= len(data), f"ADPCM animation channel at {pos:#x} runs past level data")
        header, initial = struct.unpack_from("<Hh", data, pos)
        index = header & 0xFF
        _need(index < len(G2ANIM_ADPCM_STEP_TABLE), f"ADPCM index {index} out of range at {pos:#x}")
        value = initial
        out = [value] if key_count > 0 else []
        for k in range(max(0, key_count - 1)):
            packed = _u16(data, pos + 4 + 2 * (k >> 2))
            nibble = (packed >> (4 * (k & 3))) & 0xF
            step = G2ANIM_ADPCM_STEP_TABLE[index]
            index = max(0, min(63, index + G2ANIM_ADPCM_INDEX_DELTA[nibble]))
            mag = nibble & 7
            diff = step >> 3
            if mag & 4:
                diff += step
            if mag & 2:
                diff += step >> 1
            if mag & 1:
                diff += (step >> 2) + (step & 1)
            value = _s16(value - diff if (nibble & 8) else value + diff)
            out.append(value)
        return size, tuple(out)
    if codec == 6:
        word0 = _u16(data, pos)
        num_words = word0 & 0x0FFF
        _need(num_words >= 2, f"linear animation channel at {pos:#x} has invalid word count {num_words}")
        size = 2 * num_words
        _need(pos + size <= len(data), f"linear animation channel at {pos:#x} runs past level data")
        value = struct.unpack_from("<h", data, pos + 2)[0]
        out = [value] if key_count > 0 else []
        for wi in range(2, num_words):
            seg_word = _u16(data, pos + 2 * wi)
            span = seg_word & 31
            delta = _s16(seg_word) >> 5
            if span == 0:
                continue
            start_val = value
            for t in range(1, span + 1):
                if len(out) >= key_count:
                    break
                step_val = int(delta * t / span) if t < span else delta
                out.append(_s16(start_val + step_val))
            value = _s16(start_val + delta)
        while len(out) < key_count:
            out.append(value)
        return size, tuple(out[:key_count])
    raise FormatError(f"unknown G2Anim channel codec {codec} at {pos:#x}")


def _channel_size(data, pos, codec, key_count):
    if codec == 0:
        return 2 * key_count
    if codec == 2:
        return 2
    if codec == 4:
        return 4 + 2 * ((key_count + 2) >> 2)
    if codec == 6:
        num_words = _u16(data, pos) & 0x0FFF
        _need(num_words >= 2, f"linear animation channel at {pos:#x} has invalid word count {num_words}")
        return 2 * num_words
    raise FormatError(f"unknown G2Anim channel codec {codec} at {pos:#x}")


def read_level_animations(level, decode=False):
    """Read all G2AnimKeylist animations from a parsed Level (.DRM/.DDC/.DFX).

    Follows the exact runtime walk in 1ST_READ.BIN (0x8C06E060..0x8C06E850): per-segment
    bitfields use model[0]+0x06 (numSegments) with a byte-aligned stride of (3*nseg+7)&~7 bits.
    Set decode=True to expand every channel into its key_count signed 16-bit frame values.
    """
    data, ptrs = level.data, level.pointers
    animations = []
    for obj in level.objects:
        if obj.animations == 0 or (obj.at + 0x14) not in ptrs or not obj.models:
            continue
        num_segments = _u16(data, obj.models[0].at + 6)
        anim_list = _u32(data, obj.at + 0x14)
        stride_bits = (3 * num_segments + 7) & ~7
        for i in range(obj.animations):
            if (anim_list + 4 * i) not in ptrs:
                continue
            at = _u32(data, anim_list + 4 * i)
            declared_channels, key_count = struct.unpack_from("<2H", data, at)
            p_hdr = _u32(data, at + 4) if (at + 4) in ptrs else 0
            p_chan = _u32(data, at + 8) if (at + 8) in ptrs else 0
            p_name = _u32(data, at + 12) if (at + 12) in ptrs else 0
            name = _name(data[p_name:p_name + 64]) if p_name else ""
            if not p_hdr or not p_chan:
                animations.append(LevelAnimation(obj.name, i, at, name, declared_channels, key_count, num_segments, 0))
                continue
            track_mask = data[p_hdr]
            # Build per-track starting bit offsets in order track 0, 1, 2 (matching 0x8C06E0B0..0x8C06E140)
            track_bits = {}
            bit_cursor = 8
            for track_idx in range(3):
                if track_mask & (1 << track_idx):
                    track_bits[track_idx] = bit_cursor
                    bit_cursor += stride_bits
            # Engine iterates segment 0..num_segments-1, checking track order 0, 2, 1 (0x8C06E168..0x8C06E19E)
            # and axes X(0), Y(1), Z(2) in LSB order for each active bit!
            channels = []
            pos = p_chan
            for seg in range(num_segments):
                for track_idx in (0, 2, 1):
                    base_bit = track_bits.get(track_idx)
                    if base_bit is None:
                        continue
                    for axis in range(3):
                        bit = base_bit + 3 * seg + axis
                        if (data[p_hdr + (bit >> 3)] >> (bit & 7)) & 1:
                            h = _u16(data, pos)
                            codec = (h >> 12) & 0xE
                            if codec == 0xE:
                                codec = 0
                            _need(codec in G2ANIM_CODEC_NAMES,
                                  f"unknown G2Anim channel header {h:#06x} at {pos:#x}")
                            if decode:
                                size, values = _decode_g2_channel(data, pos, codec, key_count)
                            else:
                                size = _channel_size(data, pos, codec, key_count)
                                _need(pos + size <= len(data), f"animation channel at {pos:#x} runs past level data")
                                values = None
                            channels.append(AnimationChannel(
                                seg, G2ANIM_TRACK_NAMES[track_idx], axis, codec, pos, size, values))
                            pos += size
            animations.append(LevelAnimation(
                obj.name, i, at, name, declared_channels, key_count, num_segments, track_mask, channels))
    return animations


# ---- splines (MultiSpline / Spline / RSpline) -----------------------------------------------


@dataclass
class SplineKey:
    count: int
    x: int
    y: int
    z: int
    ddx: int
    ddy: int
    ddz: int
    dsx: int
    dsy: int
    dsz: int
    extra: int                   # +0x20 (waypoint/speed parameter on AI splines; 0 elsewhere)


@dataclass
class SplineRotKey:
    count: int
    qx: int
    qy: int
    qz: int
    qw: int


@dataclass
class SplineTrack:
    at: int
    kind: int                    # 0=pos, 1=rot, 2=scale, 3=color
    flags: int                   # bit 0=open, bit 2=loop
    keys: list[SplineKey | SplineRotKey] = field(default_factory=list)


@dataclass
class MultiSpline:
    intro_index: int
    object_name: str
    at: int
    pos: SplineTrack | None = None
    rot: SplineTrack | None = None
    scale: SplineTrack | None = None
    color: SplineTrack | None = None


def _read_spline_track(data, ptrs, at):
    _need(at + 8 <= len(data), f"spline header at {at:#x} lies outside level data")
    num_keys, kind, flags = struct.unpack_from("<HBB", data, at + 4)
    keys = []
    if at in ptrs and num_keys:
        keys_at = _u32(data, at)
        if kind == 1:
            _need(keys_at + 10 * num_keys <= len(data), f"rotation spline keys at {keys_at:#x} lie outside level data")
            for i in range(num_keys):
                keys.append(SplineRotKey(*struct.unpack_from("<5h", data, keys_at + 10 * i)))
        else:
            _need(keys_at + 40 * num_keys <= len(data), f"spline keys at {keys_at:#x} lie outside level data")
            for i in range(num_keys):
                cnt, x, y, z, ddx, ddy, ddz, dsx, dsy, dsz, extra, _zero = struct.unpack_from(
                    "<4h6i2I", data, keys_at + 40 * i)
                keys.append(SplineKey(cnt, x, y, z, ddx, ddy, ddz, dsx, dsy, dsz, extra))
    return SplineTrack(at, kind, flags, keys)


def read_level_splines(level):
    """Read all MultiSpline tracks attached to Intros (data+0x7C count, data+0x80 list, +0x24)."""
    data, ptrs = level.data, level.pointers
    if 0x80 not in ptrs:
        return []
    num_intros = _u32(data, 0x7C)
    intros_at = _u32(data, 0x80)
    _need(intros_at + 0x30 * num_intros <= len(data), "intro list lies outside level data")
    out = []
    for i in range(num_intros):
        intro = intros_at + 0x30 * i
        if (intro + 0x24) not in ptrs:
            continue
        ms_at = _u32(data, intro + 0x24)
        obj_name = ""
        if intro in ptrs:
            obj_at = _u32(data, intro)
            if (obj_at + 0x28) in ptrs:
                obj_name = _name(data[_u32(data, obj_at + 0x28):][:8]).rstrip("_")
        tracks = []
        for slot in (0x00, 0x04, 0x08, 0x0C):
            if (ms_at + slot) in ptrs:
                tracks.append(_read_spline_track(data, ptrs, _u32(data, ms_at + slot)))
            else:
                tracks.append(None)
        out.append(MultiSpline(i, obj_name, ms_at, *tracks))
    return out


# ---- signals (MultiSignal bytecode) & tagged script data ------------------------------------

# 161 signal opcodes from 1ST_READ.BIN signal_opcode_table (0x8C13D3B0).
# Each entry is opcode -> (name, static_stream_words); -1 means variable length (1 + word[3]).
SIGNAL_OPCODES: dict[int, tuple[str, int]] = {
    0x00: ("hideObject", 2), 0x01: ("unhideObject", 2), 0x02: ("timer", 2), 0x03: ("gotoFrame", 2),
    0x04: ("changeModel", 3), 0x05: ("startAniTex", 2), 0x06: ("stopAniTex", 2), 0x07: ("startSpline", 2),
    0x08: ("stopSpline", 2), 0x09: ("deathZ", 2), 0x0A: ("dsignal", 3), 0x0B: ("call2PSignal", 2),
    0x0C: ("lightGroup", 2), 0x0D: ("end2p", 1), 0x0E: ("mapSize", 3), 0x0F: ("obTableChange", 4),
    0x10: ("endIfNotPlayer", 1), 0x11: ("lightGroupCars", 2), 0x12: ("", 3), 0x13: ("", 2),
    0x14: ("", 2), 0x15: ("", 2), 0x16: ("", 2), 0x17: ("teleport", 5),
    0x18: ("farPlane", 2), 0x19: ("soundStartSequence", 3), 0x1A: ("soundStopSlot", 2), 0x1B: ("soundPauseSlot", 2),
    0x1C: ("soundResumeSlot", 2), 0x1D: ("soundMuteChannel", 3), 0x1E: ("soundUnmuteChannel", 3), 0x1F: ("times", 2),
    0x20: ("freeze", 2), 0x21: ("unfreeze", 2), 0x22: ("freezeAll", 1), 0x23: ("unfreezeAll", 1),
    0x24: ("hideBG", 1), 0x25: ("unhideBG", 1), 0x26: ("hideBGObject", 2), 0x27: ("unhideBGObject", 2),
    0x28: ("mirror", 1), 0x29: ("unmirror", 1), 0x2A: ("setMirror", 2), 0x2B: ("fogNear", 2),
    0x2C: ("fogFar", 2), 0x2D: ("startVertexMorph", 2), 0x2E: ("stopVertexMorph", 2), 0x2F: ("logicValue", 3),
    0x30: ("cameraShake", 3), 0x31: ("logicAnd", 2), 0x32: ("logicOr", 2), 0x33: ("logicXor", 2),
    0x34: ("logicTrue", 3), 0x35: ("logicFalse", 3), 0x36: ("callSignal", 2), 0x37: ("offset", 3),
    0x38: ("logicAdd", 2), 0x39: ("logicSub", 2), 0x3A: ("goto", 2), 0x3B: ("label", 1),
    0x3C: ("end", 1), 0x3D: ("gosub", 2), 0x3E: ("", 1), 0x3F: ("", 1),
    0x40: ("", 3), 0x41: ("", 3), 0x42: ("", 3), 0x43: ("gameValue", 3),
    0x44: ("setZSignal", 4), 0x45: ("resetZSignal", 2), 0x46: ("SoundEffect", 2), 0x47: ("MusicControl", 2),
    0x48: ("LevelChange", 6), 0x49: ("", 2), 0x4A: ("", 2), 0x4B: ("", 2),
    0x4C: ("HideObjectGroup", 2), 0x4D: ("UnhideObjectGroup", 2), 0x4E: ("Shards", 4), 0x4F: ("", 3),
    0x50: ("screenWipe", 2), 0x51: ("VoiceQueue", 2), 0x52: ("VoiceUnQueue", 2), 0x53: ("VoiceRequest", 3),
    0x54: ("VoiceClearQueue", 1), 0x55: ("VoiceForce", 3), 0x56: ("setMusicVariable", 3), 0x57: ("introActive", 2),
    0x58: ("", 3), 0x59: ("gotoPos", 3), 0x5A: ("frame", 2), 0x5B: ("birthObject", 2),
    0x5C: ("blendStart", 2), 0x5D: ("miscValue", 3), 0x5E: ("VoiceDisable", 1), 0x5F: ("VoiceReEnable", 1),
    0x60: ("setTimes", 3), 0x61: ("screenWipeColor", 2), 0x62: ("relocate", 5), 0x63: ("logicTrueElse", 3),
    0x64: ("logicFalseElse", 3), 0x65: ("print", 4), 0x66: ("", 0), 0x67: ("setNoRemove", 2),
    0x68: ("resetNoRemove", 2), 0x69: ("birthAt", 2), 0x6A: ("birthOrphan", 3), 0x6B: ("", 5),
    0x6C: ("farColor", 2), 0x6D: ("backColor", 2), 0x6E: ("obFarColor", 2), 0x6F: ("shadowScale", 2),
    0x70: ("hideZone", 2), 0x71: ("unhideZone", 2), 0x72: ("lightGroupWho", 3), 0x73: ("emapTexture", 2),
    0x74: ("", 2), 0x75: ("watercolor", 2), 0x76: ("drawObject", 2), 0x77: ("", 2),
    0x78: ("logicMult", 2), 0x79: ("logicDiv", 2), 0x7A: ("if", 3), 0x7B: ("ifValue", 3),
    0x7C: ("", 3), 0x7D: ("", 2), 0x7E: ("cameraCommand", -1), 0x7F: ("", 2),
    0x80: ("otSize", 2), 0x81: ("otShift", 2), 0x82: ("", 4), 0x83: ("forceEmap", 2),
    0x84: ("finalComplete", 1), 0x85: ("", 4), 0x86: ("animFrame", 2), 0x87: ("", 1),
    0x88: ("", 1), 0x89: ("rumblePlay", 4), 0x8A: ("rumbleStop", 2), 0x8B: ("rumbleSetVol", 3),
    0x8C: ("resurrect", 2), 0x8D: ("print3d", 5), 0x8E: ("giveReward", 1), 0x8F: ("", 1),
    0x90: ("fadeInObject", 3), 0x91: ("fadeOutObject", 3), 0x92: ("blowChunks", 2), 0x93: ("oneup", 1),
    0x94: ("", 3), 0x95: ("VoiceReplaceEnv", 3), 0x96: ("VoiceRestoreEnv", 1), 0x97: ("glueMenu", 3),
    0x98: ("skyColor", 2), 0x99: ("horizonColor", 2), 0x9A: ("groundColor", 2), 0x9B: ("horizonZ", 2),
    0x9C: ("horizonBColor", 2), 0x9D: ("skyAngle", 2), 0x9E: ("groundAngle", 2), 0x9F: ("shortcut", 4),
    0xA0: ("carcheck", 2),
}


@dataclass
class SignalOp:
    offset: int
    opcode: int
    name: str
    flagged: bool                # bit 31 of raw opcode word (masked by SIGNAL_HandleSignal)
    args: tuple[int, ...]


@dataclass
class MultiSignal:
    source: str                  # "startSignal" or "terrain[i]"
    at: int
    signal_id: int
    ops: list[SignalOp] = field(default_factory=list)


def _walk_multisignal(data, source, at, max_ops=1024):
    signal_id = _s32(data, at)
    pos = at + 4
    ops = []
    for _ in range(max_ops):
        raw_op = _u32(data, pos)
        flagged = bool(raw_op & 0x80000000)
        opcode = raw_op & 0x7FFFFFFF
        _need(opcode in SIGNAL_OPCODES, f"unknown signal opcode {opcode:#x} at {pos:#x}")
        name, words = SIGNAL_OPCODES[opcode]
        if words == -1:          # cameraCommand (0x7E): 1 + word[3]
            words = 1 + _u32(data, pos + 12)
        _need(words >= 1 and pos + 4 * words <= len(data),
              f"signal opcode {opcode:#x} ({name}) at {pos:#x} has invalid length {words}")
        args = struct.unpack_from(f"<{words - 1}I", data, pos + 4) if words > 1 else ()
        ops.append(SignalOp(pos, opcode, name, flagged, args))
        pos += 4 * words
        if opcode == 0x3C:       # end
            return MultiSignal(source, at, signal_id, ops)
    raise FormatError(f"signal at {at:#x} did not reach opcode 0x3C (end)")


def read_level_signals(level):
    """Read MultiSignal bytecode streams from startSignal (data+0x74) and terrain->signalList."""
    data, ptrs = level.data, level.pointers
    targets = []
    if 0x74 in ptrs:
        targets.append(("startSignal", _u32(data, 0x74)))
    terrain = _u32(data, 0)
    num_signals = _u32(data, terrain + 0x28)
    if (terrain + 0x3C) in ptrs and num_signals:
        sig_list = _u32(data, terrain + 0x3C)
        for i in range(num_signals):
            if (sig_list + 4 * i) in ptrs:
                targets.append((f"terrain[{i}]", _u32(data, sig_list + 4 * i)))
    seen = set()
    out = []
    for source, at in targets:
        if at in seen:
            continue
        seen.add(at)
        out.append(_walk_multisignal(data, source, at))
    return out


@dataclass
class PsxOverlayScript:
    name: str
    entry_offset: int
    code_size: int


def read_psx_script_overlay(raw):
    """Read a PlayStation <level>.bin relocatable MIPS object-script overlay.

    Returns (reloc_count, body_offset, list[PsxOverlayScript]). Empty track stubs return [].
    Each 24-byte table entry is { name[8], u32 0, u32 entry_offset, u32 0, u32 code_size },
    terminated by an all-zero name sentinel whose +0x14 holds the end of the code block.
    """
    count = _u32(raw, 0)
    body_start = ((count >> 9) + 1) * 0x800
    _need(count < 0x10000 and body_start <= len(raw), "not a PlayStation relocatable script overlay")
    body = raw[body_start:]
    scripts = []
    pos = 0
    while pos + 24 <= len(body):
        raw_name = body[pos:pos + 8]
        if raw_name == b"\0" * 8:
            break
        _need(all(32 <= b < 127 for b in raw_name), f"corrupt overlay script name at {pos:#x}")
        z1, fn_off, z2, code_size = struct.unpack_from("<4I", body, pos + 8)
        _need(z1 == 0 and z2 == 0 and fn_off + code_size <= len(body),
              f"overlay script entry at {pos:#x} lies outside body")
        scripts.append(PsxOverlayScript(raw_name.decode("latin-1").rstrip("_"), fn_off, code_size))
        pos += 24
    return count, body_start, scripts


# ---- sound formats (Dreamcast .KAT/.SNC/.STR, Windows .SD3, PlayStation aSND/aSMP) ----------

_KAT_KINDS = {1: "wave", 4: "dsp_out", 5: "dsp_prog"}


@dataclass
class KatEntry:
    index: int
    kind: int                    # 1=wave, 4=dsp_out, 5=dsp_prog
    kind_name: str
    offset: int
    size: int
    sample_rate: int
    loop: bool
    bit_depth: int               # 4=AICA ADPCM, 16=PCM16, 0=DSP
    params: tuple[int, ...]
    body: bytes


def read_kat(data):
    """Dreamcast Audio64 .KAT sound bank: u32 count, then count x 44-byte asset descriptors."""
    count = _u32(data, 0)
    _need(count <= 4096 and 4 + 44 * count <= len(data), "not a KAT bank: header table runs past EOF")
    entries = []
    for i in range(count):
        vals = struct.unpack_from("<11I", data, 4 + 44 * i)
        kind, offset, size, rate, loop, bits = vals[:6]
        _need(kind in _KAT_KINDS, f"KAT entry {i}: unknown asset type {kind}")
        _need(offset + size <= len(data), f"KAT entry {i} ({offset:#x}+{size:#x}) lies outside the file")
        entries.append(KatEntry(
            i, kind, _KAT_KINDS[kind], offset, size, rate, bool(loop), bits, vals[6:],
            bytes(data[offset:offset + size])))
    return entries


@dataclass
class SncCue:
    index: int
    name: str
    source: str                  # original .aif filename; "USJMC*" routed to voice volume
    kat_index: int
    volume: int
    pan: int
    params: tuple[int, ...]      # 6 signed 32-bit fields at +0x28..+0x3C


def read_snc(data):
    """Dreamcast .SNC sound cue table: sequential 92-byte (0x5C) records."""
    _need(len(data) >= 92, "not an SNC cue table: file is shorter than one 92-byte record")
    cues = []
    for i in range(len(data) // 92):
        rec = data[92 * i:92 * (i + 1)]
        if rec[0] == 0:
            continue
        kat_idx, volume, pan, *params = struct.unpack_from("<9i", rec, 0x1C)
        cues.append(SncCue(i, _name(rec[:15]), _name(rec[15:28]), kat_idx, volume, pan, tuple(params)))
    return cues


@dataclass
class StrAudioTrack:
    byte_size: int
    channels: int                # 1=mono, 2=stereo
    chunks: int


@dataclass
class StrAudio:
    sample_rate: int
    bit_depth: int
    chunk_size: int
    total_chunks: int
    tracks: list[StrAudioTrack]


def read_str_audio(data):
    """Dreamcast Audio64 .STR multi-track stream header (2048-byte header + interleaved chunks)."""
    _need(len(data) >= 0x800, "not a Dreamcast STR audio stream: shorter than 2048-byte header")
    num_tracks, sample_rate, bit_depth, chunk_size, total_chunks = struct.unpack_from("<5I", data, 0)
    _need(1 <= num_tracks <= 168 and chunk_size > 0 and bit_depth in (4, 8, 16),
          "not a Dreamcast STR audio stream: implausible header values")
    tracks = []
    expected_bytes = 0x800
    for i in range(num_tracks):
        byte_size, channels, chunks = struct.unpack_from("<3I", data, 20 + 12 * i)
        _need(channels in (1, 2), f"STR track {i}: unexpected channel count {channels}")
        tracks.append(StrAudioTrack(byte_size, channels, chunks))
        expected_bytes += channels * chunks * chunk_size
    _need(expected_bytes <= len(data), f"STR stream truncated: header needs {expected_bytes} bytes, got {len(data)}")
    return StrAudio(sample_rate, bit_depth, chunk_size, total_chunks, tracks)


@dataclass
class Sd3Entry:
    index: int
    format_tag: int              # 1=PCM, 0=empty slot
    channels: int
    sample_rate: int
    avg_bytes_per_sec: int
    block_align: int
    bits_per_sample: int
    body: bytes


def read_sd3(data):
    """Windows .SD3 sound bank (D3DSOUND_Load, Win32 0x004142C0): u32 count, then WAVEFORMATEX + PCM."""
    count = _u32(data, 0)
    _need(count <= 4096, f"not an SD3 bank: implausible entry count {count}")
    at = 4
    entries = []
    for i in range(count):
        _need(at + 22 <= len(data), f"SD3 entry {i} header lies outside the file")
        fmt_tag, channels, rate, avg_bps, align, bps, _cb, size = struct.unpack_from("<HHIIHHHI", data, at)
        at += 22
        _need(at + size <= len(data), f"SD3 entry {i} payload ({size} bytes) lies outside the file")
        entries.append(Sd3Entry(i, fmt_tag, channels, rate, avg_bps, align, bps, bytes(data[at:at + size])))
        at += size
    _need(at == len(data), f"SD3 bank has {len(data) - at} unexpected trailing bytes")
    return entries


@dataclass
class AsndProgram:
    num_tones: int
    first_tone: int
    volume: int
    pan: int


@dataclass
class AsndTone:
    priority: int
    program: int
    volume: int
    pan: int
    center_note: int
    fine_tune: int
    min_note: int
    max_note: int
    mode: int
    bend_max: int
    adsr1: int
    adsr2: int
    wave_index: int


@dataclass
class AsndBank:
    version: int
    header_size: int
    programs: list[AsndProgram]
    tones: list[AsndTone]
    wave_offsets: tuple[int, ...]
    sequence_offsets: tuple[int, ...]
    label_offsets: tuple[int, ...]


def read_asnd(data):
    """PlayStation libaad v1.07 aSND (.snd) bank header and tables (PSX 0x80034C1C)."""
    _need(len(data) >= 0x20 and data[:4] == b"DNSa", "not a PlayStation aSND bank (missing 'DNSa' magic)")
    header_size, version, n_prog, n_tone, n_wave, n_seq, n_label = struct.unpack_from("<7I", data, 4)
    _need(header_size >= 0x20 and header_size <= len(data), f"aSND header_size {header_size:#x} invalid")
    at = header_size
    need_bytes = 8 * n_prog + 16 * n_tone + 4 * (n_wave + n_seq + n_label)
    _need(at + need_bytes <= len(data), "aSND tables run past EOF")
    programs = []
    for _ in range(n_prog):
        programs.append(AsndProgram(*struct.unpack_from("<2H2B2x", data, at)))
        at += 8
    tones = []
    for _ in range(n_tone):
        tones.append(AsndTone(*struct.unpack_from("<10B3H", data, at)))
        at += 16
    waves = struct.unpack_from(f"<{n_wave}I", data, at)
    at += 4 * n_wave
    seqs = struct.unpack_from(f"<{n_seq}I", data, at)
    at += 4 * n_seq
    labels = struct.unpack_from(f"<{n_label}I", data, at)
    return AsndBank(version, header_size, programs, tones, waves, seqs, labels)


def read_asmp(data):
    """PlayStation libaad aSMP (.smp) SPU ADPCM bank (PSX 0x80034D4C). Returns raw SPU ADPCM bytes."""
    _need(len(data) >= 8 and data[:4] == b"PMSa", "not a PlayStation aSMP bank (missing 'PMSa' magic)")
    size = _u32(data, 4)
    _need(8 + size <= len(data), f"aSMP payload ({size} bytes) runs past EOF")
    return bytes(data[8:8 + size])
