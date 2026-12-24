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

    def test_bigfile_hash_is_case_insensitive(self):
        h1 = formats.bigfile_hash(r"\gk\level\auto\auto01\auto01.drm")
        h2 = formats.bigfile_hash(r"\GK\LEVEL\AUTO\AUTO01\AUTO01.DRM")
        self.assertEqual(h1, h2)
        # "AB": len=2, sum=65+66=131, xor=(65*0)^(66*1)=66 -> (2<<24)|(131<<12)|66
        self.assertEqual(formats.bigfile_hash("ab"), (2 << 24) | (131 << 12) | 66)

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


class LevelExtensions(unittest.TestCase):
    """Synthetic level fixtures testing G2Anim, MultiSpline, MultiSignal and PSX script overlays."""

    @staticmethod
    def _wrap_level(data, pointers):
        head = struct.pack(f"<2I{len(pointers)}I", len(pointers), 0, *pointers)
        return head.ljust(0x800, b"\0") + bytes(data)

    def test_animations_all_four_codecs(self):
        # One object, 1 model with numSegments=2 (at model+0x06), 1 animation with keyCount=4.
        # track_mask = 0x05 (rot + trans):
        #   rot   bits (6 bits for 2 segs): seg0 X(bit0), seg0 Y(bit1), seg0 Z(bit2), seg1 X(bit3)
        #   trans bits (6 bits for 2 segs): seg0 X(bit0)
        # Runtime iterates seg=0 (rot X,Y,Z then trans X), seg=1 (rot X):
        #   ch0 (seg0 rot X): codec 0 (raw)    -> [10, 20, -30, 40]
        #   ch1 (seg0 rot Y): codec 2 (const)  -> -12 (0x2000 | (-12 & 0x1FFF) = 0x3FF4)
        #   ch2 (seg0 rot Z): codec 4 (adpcm)  -> header index=0 (0x4000), init=100, nibbles [0, 4, 8]
        #   ch3 (seg0 trans X): codec 6 (lin)  -> 3 words (0x6003), init=50, seg(span=3, delta=+30)
        #   ch4 (seg1 rot X): codec 2 (const)  -> +7 (0x2007)
        data = bytearray(0x300)
        ptrs = {
            0x00: 0x100,          # terrain
            0x3C: 0x140,          # object table
            0x140: 0x150,         # object[0]
            0x144: 0x140,         # sentinel
            0x150 + 0x10: 0x190,  # model list
            0x150 + 0x14: 0x198,  # anim list
            0x150 + 0x24: 0x1A0,  # script
            0x150 + 0x28: 0x1A8,  # name
            0x190: 0x1B0,         # model[0]
            0x198: 0x1C0,         # anim[0]
            0x1C0 + 0x04: 0x1E0,  # p_hdr
            0x1C0 + 0x08: 0x1E8,  # p_chan
            0x1C0 + 0x0C: 0x1D0,  # p_name
        }
        for at, val in ptrs.items():
            struct.pack_into("<I", data, at, val)
        struct.pack_into("<2H", data, 0x150 + 0x0C, 1, 1)         # 1 model, 1 anim
        data[0x1A0:0x1B0] = b"generic_prop____"
        struct.pack_into("<4H", data, 0x1B0, 10, 0, 12, 2)        # model[0]: 2 segments at +6
        struct.pack_into("<2H", data, 0x1C0, 5, 4)                # declared=5, keyCount=4
        data[0x1D0:0x1D5] = b"spin\0"
        # p_hdr: mask=0x05, rot byte=0b001111 (bits 0..3), trans byte=0b000001 (bit 0)
        data[0x1E0:0x1E3] = bytes((0x05, 0x0F, 0x01))
        # p_chan:
        ch0 = struct.pack("<4h", 10, 20, -30, 40)
        ch1 = struct.pack("<H", 0x2000 | (-12 & 0x1FFF))
        # ADPCM: index=0 -> step=7.
        #   nibble 0 (mag 0, +): diff = 7>>3 = 0 -> 100, index = max(0, 0-1) = 0
        #   nibble 4 (mag 4, +): diff = (7>>3)+7 = 7 -> 107, index = 0+1 = 1 (step=8)
        #   nibble 8 (mag 0, -): diff = 8>>3 = 1 -> 106, index = max(0, 1-1) = 0
        nibbles_word = 0 | (4 << 4) | (8 << 8)
        ch2 = struct.pack("<HhH", 0x4000, 100, nibbles_word)
        # Linear: 3 words (0x6003), init=50, seg = (delta=30 << 5) | span=3
        ch3 = struct.pack("<HhH", 0x6003, 50, ((30 & 0x7FF) << 5) | 3)
        ch4 = struct.pack("<H", 0x2007)
        stream = ch0 + ch1 + ch2 + ch3 + ch4
        data[0x1E8:0x1E8 + len(stream)] = stream

        lvl = formats.read_level(self._wrap_level(data, ptrs))
        [anim] = formats.read_level_animations(lvl, decode=True)
        self.assertEqual((anim.object_name, anim.name, anim.key_count, anim.num_segments), ("prop", "spin", 4, 2))
        self.assertEqual([(c.segment, c.track, c.axis, c.codec) for c in anim.channels], [
            (0, "rot", 0, 0), (0, "rot", 1, 2), (0, "rot", 2, 4), (0, "trans", 0, 6), (1, "rot", 0, 2)
        ])
        self.assertEqual(anim.channels[0].values, (10, 20, -30, 40))
        self.assertEqual(anim.channels[1].values, (-12, -12, -12, -12))
        self.assertEqual(anim.channels[2].values, (100, 100, 107, 106))
        self.assertEqual(anim.channels[3].values, (50, 60, 70, 80))
        self.assertEqual(anim.channels[4].values, (7, 7, 7, 7))

    def test_splines_pos_and_rot(self):
        data = bytearray(0x300)
        ptrs = {
            0x00: 0x100,          # terrain
            0x3C: 0x140,          # object table
            0x140: 0x150,         # object[0]
            0x144: 0x140,
            0x150 + 0x28: 0x188,  # object name
            0x80: 0x1A0,          # introList (1 intro)
            0x1A0: 0x150,         # intro[0].object
            0x1A0 + 0x24: 0x1E0,  # intro[0].multiSpline
            0x1E0: 0x220,         # pos Spline
            0x1E0 + 0x04: 0x230,  # rot RSpline
            0x220: 0x240,         # pos keys
            0x230: 0x280,         # rot keys
        }
        for at, val in ptrs.items():
            struct.pack_into("<I", data, at, val)
        data[0x188:0x190] = b"aimain__"
        struct.pack_into("<I", data, 0x7C, 1)                     # numIntros = 1
        struct.pack_into("<HBB", data, 0x220 + 4, 1, 0, 1)        # pos: 1 key, kind=0, open
        struct.pack_into("<4h6i2I", data, 0x240, 15, 100, -200, 300, 1, 2, 3, 4, 5, 6, 10000, 0)
        struct.pack_into("<HBB", data, 0x230 + 4, 2, 1, 4)        # rot: 2 keys, kind=1, loop
        struct.pack_into("<5h", data, 0x280, 10, 0, 0, 0, 4096)
        struct.pack_into("<5h", data, 0x28A, 20, 0, 4096, 0, 0)

        lvl = formats.read_level(self._wrap_level(data, ptrs))
        [ms] = formats.read_level_splines(lvl)
        self.assertEqual((ms.intro_index, ms.object_name), (0, "aimain"))
        self.assertEqual(ms.pos.keys[0], formats.SplineKey(15, 100, -200, 300, 1, 2, 3, 4, 5, 6, 10000))
        self.assertEqual(ms.rot.flags, 4)
        self.assertEqual(ms.rot.keys[1], formats.SplineRotKey(20, 0, 4096, 0, 0))

    def test_signals_fixed_flagged_and_variable_length(self):
        data = bytearray(0x300)
        ptrs = {
            0x00: 0x100,          # terrain
            0x3C: 0x160,          # empty object table (points to itself)
            0x160: 0x160,
            0x74: 0x180,          # startSignal
            0x100 + 0x3C: 0x170,  # terrain->signalList
            0x170: 0x1C0,         # terrain signal[0]
        }
        for at, val in ptrs.items():
            struct.pack_into("<I", data, at, val)
        struct.pack_into("<I", data, 0x100 + 0x28, 1)             # numSignals = 1
        # startSignal (id=42): soundStartSequence(0x19, 2 args) + flagged hideObject(0x80000000, 1 arg) + end(0x3C)
        struct.pack_into("<7I", data, 0x180, 42, 0x19, 1, 2, 0x80000000, 9, 0x3C)
        # terrain[0] (id=7): cameraCommand(0x7E, tag0, tag1, cmd_words=4, arg4) -> 5 words + end(0x3C)
        struct.pack_into("<7I", data, 0x1C0, 7, 0x7E, 0x656E6963, 0x6974616D, 4, 0xCAFE, 0x3C)

        lvl = formats.read_level(self._wrap_level(data, ptrs))
        s0, s1 = formats.read_level_signals(lvl)
        self.assertEqual((s0.source, s0.signal_id), ("startSignal", 42))
        self.assertEqual([(op.name, op.flagged, op.args) for op in s0.ops], [
            ("soundStartSequence", False, (1, 2)),
            ("hideObject", True, (9,)),
            ("end", False, ()),
        ])
        self.assertEqual((s1.source, s1.signal_id), ("terrain[0]", 7))
        self.assertEqual([(op.name, len(op.args)) for op in s1.ops], [("cameraCommand", 4), ("end", 0)])

    def test_psx_script_overlay_and_stub(self):
        body = (struct.pack("<8s4I", b"flyover_", 0, 0x30, 0, 0x20) +
                struct.pack("<8s4I", b"\0" * 8, 0, 0, 0, 0x50) +
                bytes(0x20))
        overlay = struct.pack("<2I", 2, 0).ljust(0x800, b"\0") + body
        relocs, start, scripts = formats.read_psx_script_overlay(overlay)
        self.assertEqual((relocs, start), (2, 0x800))
        self.assertEqual(scripts, [formats.PsxOverlayScript("flyover", 0x30, 0x20)])

        stub = struct.pack("<2I", 1, 0).ljust(0x800, b"\0") + struct.pack("<8s4I", b"\0" * 8, 0, 0, 0, 0x18)
        self.assertEqual(formats.read_psx_script_overlay(stub)[2], [])


class SoundFormats(unittest.TestCase):
    def test_dreamcast_kat(self):
        off0 = 4 + 2 * 44
        raw = (struct.pack("<I", 2) +
               struct.pack("<11I", 1, off0, 4, 22050, 1, 4, 0, 0, 0, 0, 0) +
               struct.pack("<11I", 5, off0 + 4, 3, 0, 0, 0, 0, 0, 0, 0, 0) +
               b"WAVE" + b"DSP")
        w, d = formats.read_kat(raw)
        self.assertEqual((w.kind_name, w.sample_rate, w.loop, w.bit_depth, w.body), ("wave", 22050, True, 4, b"WAVE"))
        self.assertEqual((d.kind_name, d.body), ("dsp_prog", b"DSP"))
        with self.assertRaises(formats.FormatError):
            formats.read_kat(raw[:-1])

    def test_dreamcast_snc(self):
        rec0 = struct.pack("<15s13s9i28x", b"horn_cue", b"USJMC01.AIF", 3, 120, 64, 0, 1, 100, -24, 1, 0)
        rec1 = bytes(92)
        [cue] = formats.read_snc(rec0 + rec1)
        self.assertEqual((cue.index, cue.name, cue.source, cue.kat_index, cue.volume, cue.pan),
                         (0, "horn_cue", "USJMC01.AIF", 3, 120, 64))
        self.assertEqual(cue.params, (0, 1, 100, -24, 1, 0))

    def test_dreamcast_str_audio(self):
        hdr = struct.pack("<5I3I", 1, 22050, 4, 16, 2, 30, 2, 2).ljust(0x800, b"\0")
        stream = formats.read_str_audio(hdr + bytes(2 * 2 * 16))
        self.assertEqual((stream.sample_rate, stream.bit_depth, stream.chunk_size), (22050, 4, 16))
        self.assertEqual(stream.tracks, [formats.StrAudioTrack(30, 2, 2)])
        with self.assertRaises(formats.FormatError):
            formats.read_str_audio(hdr + bytes(10))

    def test_windows_sd3(self):
        slot0 = struct.pack("<HHIIHHHI", 0, 0, 0, 0, 0, 0, 0, 0)
        slot1 = struct.pack("<HHIIHHHI", 1, 1, 22050, 44100, 2, 16, 0, 6) + b"PCMPCM"
        s0, s1 = formats.read_sd3(struct.pack("<I", 2) + slot0 + slot1)
        self.assertEqual((s0.format_tag, s0.body), (0, b""))
        self.assertEqual((s1.format_tag, s1.channels, s1.sample_rate, s1.bits_per_sample, s1.body),
                         (1, 1, 22050, 16, b"PCMPCM"))
        with self.assertRaises(formats.FormatError):
            formats.read_sd3(struct.pack("<I", 2) + slot0 + slot1 + b"X")

    def test_playstation_asnd_and_asmp(self):
        asnd_hdr = (b"DNSa" + struct.pack("<7I", 0x20, 0x107, 1, 1, 1, 1, 1) +
                    struct.pack("<2H2B2x", 1, 0, 127, 64) +
                    struct.pack("<10B3H", 1, 0, 100, 64, 60, 0, 0, 127, 0, 2, 0x80FF, 0x1FC0, 0) +
                    struct.pack("<3I", 0x1010, 0x48, 0x48))
        bank = formats.read_asnd(asnd_hdr)
        self.assertEqual((bank.version, len(bank.programs), len(bank.tones)), (0x107, 1, 1))
        self.assertEqual(bank.programs[0], formats.AsndProgram(1, 0, 127, 64))
        self.assertEqual((bank.tones[0].adsr1, bank.tones[0].adsr2, bank.wave_offsets), (0x80FF, 0x1FC0, (0x1010,)))

        asmp = b"PMSa" + struct.pack("<I", 16) + b"\x00\x07" + bytes(14)
        self.assertEqual(len(formats.read_asmp(asmp)), 16)
        with self.assertRaises(formats.FormatError):
            formats.read_asmp(b"BAD!" + bytes(8))


if __name__ == "__main__":
    unittest.main()
