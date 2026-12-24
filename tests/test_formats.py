"""The file readers, on small files made up here. No game data."""

import struct
import sys
import unittest
import zlib
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))

import mrt_formats as formats  # noqa: E402


class Archives(unittest.TestCase):
    # "abc", then 7 bytes from 3 back (overlapping), then "X"
    PACKED = struct.pack("<H", 0b01000) + b"abc" + bytes([0x06, 0x03]) + b"X"
    PLAIN = b"abcabcabcaX"

    def test_lz_copies_from_its_own_output(self):
        self.assertEqual(formats.unpack_lz(self.PACKED, len(self.PLAIN)), self.PLAIN)

    def test_lz_rejects_damage(self):
        for data, size in ((self.PACKED[:4], 11), (struct.pack("<H", 1) + b"\x00\x05", 3), (self.PACKED, 5)):
            with self.subTest(size=size), self.assertRaises(formats.FormatError):
                formats.unpack_lz(data, size)

    def test_bigfile_stored_and_packed(self):
        at = 4 + 2 * 24
        table = struct.pack("<I", 2) + struct.pack("<6I", 0x1111, 5, 0, at, 0, 0)
        table += struct.pack("<6I", 0x2222, len(self.PLAIN), len(self.PACKED), at + 5, 0, 0)
        found = list(formats.read_bigfile(table + b"hello" + self.PACKED))
        self.assertEqual(found, [(0, 0x1111, b"hello"), (1, 0x2222, self.PLAIN)])

    def test_pkr_stored_and_deflated(self):
        packed = zlib.compress(b"level data " * 20)
        files, start = 16 + 40, 16 + 40 + 2 * 48
        data = b"PKR2" + struct.pack("<3I", 1, 1, 2) + struct.pack("<32s2I", b"levels", files, 2)
        data += struct.pack("<32s4I", b"A.TXT", 0xFFFFFFFE, start, 4, 4)
        data += struct.pack("<32s4I", b"B.DFX", 2, start + 4, 220, len(packed)) + b"text" + packed
        self.assertEqual(list(formats.read_pkr(data)),
                         [("levels", "A.TXT", b"text"), ("levels", "B.DFX", b"level data " * 20)])


class Levels(unittest.TestCase):
    @staticmethod
    def level():
        data = bytearray(0x200)
        pointers = {0x00: 0x40, 0x3C: 0x80, 0x80: 0xA0, 0x84: 0x80,
                    0xA0 + 0x10: 0xE0, 0xA0 + 0x24: 0xF0, 0xA0 + 0x28: 0xF8, 0xE0: 0x100, 0xE4: 0x110}
        for at, value in pointers.items():
            struct.pack_into("<I", data, at, value)
        struct.pack_into("<I4xI", data, 0x40 + 0x18, 123, 456)        # terrain vertices, faces
        struct.pack_into("<2H", data, 0xA0 + 0x0C, 2, 7)              # models, animations
        data[0xF0:0x100] = b"racer___kart____"
        struct.pack_into("<3H", data, 0x100, 20, 3, 30)
        struct.pack_into("<3H", data, 0x110, 8, 1, 10)
        head = struct.pack(f"<2I{len(pointers)}I", len(pointers), 0, *pointers)
        return head.ljust(0x800, b"\0") + bytes(data)

    def test_terrain_objects_and_models(self):
        found = formats.read_level(self.level())
        self.assertEqual((found.terrain_vertices, found.terrain_faces), (123, 456))
        [item] = found.objects
        self.assertEqual((item.name, item.script, item.animations), ("kart", "racer___", 7))
        self.assertEqual([(m.vertices, m.segments, m.faces) for m in item.models], [(20, 3, 30), (8, 1, 10)])

    def test_other_files_are_refused(self):
        for data in (b"", bytes(0x1000), b"PKR2" + bytes(0x1000)):
            with self.subTest(size=len(data)), self.assertRaises(formats.FormatError):
                formats.read_level(data)


class Textures(unittest.TestCase):
    def test_windows_mirrored_and_transparent(self):
        data = struct.pack("<I4h16s", 1, -2, 1, 2, 1, b"ROAD") + struct.pack("<2H", 0x001F, 0)
        [found] = formats.read_vd3(data)
        self.assertEqual((found.width, found.height, found.name), (2, 1, "ROAD"))
        self.assertEqual(found.rgba(), bytes((255, 0, 0, 255, 0, 0, 0, 0)))

    @staticmethod
    def pvrt(layout, size, body, stretched=False):
        head = b"sPVR" + struct.pack("<2H", size, size // 2) if stretched else b""
        return head + b"PVRT" + struct.pack("<IIHH", 8 + len(body), layout, size, size) + body

    def test_dreamcast_vector_quantised_with_mipmaps(self):
        # 8 x 8 from sixteen blocks. Block (x, y) uses code (x + y) % 2; the smaller pictures use code 5.
        red, green, blue, white = 0xF800, 0x07E0, 0x001F, 0xFFFF
        book = [0] * 64
        book[0:4] = red, green, blue, white
        book[4:8] = (white,) * 4
        order = [None] * 16
        for y in range(4):
            for x in range(4):
                order[(y & 1) | (x & 1) << 1 | (y >> 1) << 2 | (x >> 1) << 3] = (x + y) % 2
        body = struct.pack("<64H", *book) + bytes([5] * (1 + 1 + 4)) + bytes(order)
        data = struct.pack("<I", 2) + self.pvrt(0x1101, 8, body, stretched=True) + self.pvrt(0x1101, 8, body)
        first, second = formats.read_vdc(data)
        self.assertEqual((first.kind, first.mipmaps, first.width), ("small vq", True, 8))
        self.assertEqual(first.rgba(), second.rgba())
        texel = lambda x, y: first.rgba()[4 * (8 * y + x):][:4]
        self.assertEqual([texel(0, 0), texel(0, 1), texel(1, 0), texel(1, 1)],
                         [bytes((255, 0, 0, 255)), bytes((0, 255, 0, 255)), bytes((0, 0, 255, 255)), b"\xff" * 4])
        self.assertEqual([texel(2, 0), texel(3, 1), texel(4, 0)], [b"\xff" * 4, b"\xff" * 4, bytes((255, 0, 0, 255))])

    def test_dreamcast_rectangle(self):
        data = struct.pack("<I", 1) + self.pvrt(0x0902, 2, struct.pack("<4H", 0xFF00, 0xF0F0, 0xF00F, 0x0FFF))
        [found] = formats.read_vdc(data)
        self.assertEqual(found.rgba(), bytes((255, 0, 0, 255, 0, 255, 0, 255, 0, 0, 255, 255, 255, 255, 255, 0)))

    def test_playstation_four_bit_texels(self):
        words = [0] * (512 * 512)
        words[256 * 512 + 0] = 0x3210                     # page 8 (x 512), lower half: indices 0 1 2 3
        words[(500 * 512) + 16 + 1:(500 * 512) + 16 + 4] = [0x001F, 0x03E0, 0x7C00]
        memory = formats.VideoMemory(bytes(20) + struct.pack(f"<{len(words)}H", *words))
        width, height, rgba = memory.rectangle(8 | 16, 500 << 6 | (512 + 16) // 16, 0, 0, 3, 0)
        self.assertEqual((width, height), (4, 1))
        self.assertEqual(rgba, bytes((0, 0, 0, 0, 255, 0, 0, 255, 0, 255, 0, 255, 0, 0, 255, 255)))

    def test_png_holds_the_same_texels(self):
        rgba = bytes(range(24))
        file = formats.png(3, 2, rgba)
        at = file.index(b"IDAT")
        size = struct.unpack(">I", file[at - 4:at])[0]
        rows = zlib.decompress(file[at + 4:at + 4 + size])
        self.assertEqual(rows, b"\0" + rgba[:12] + b"\0" + rgba[12:])


if __name__ == "__main__":
    unittest.main()
