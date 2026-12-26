"""Synthetic (zero game data) unit tests for Lane G player tools and bindings."""

from __future__ import annotations

import os
from pathlib import Path
import shutil
import struct
import subprocess
import sys
import tempfile
import unittest
import zlib

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tools"))

import mrt_formats as fmt  # noqa: E402
import package_player as pkg  # noqa: E402
import win_textures as wt  # noqa: E402


# ---- Synthetic builders (no game data) ------------------------------------------------------


def _bgr555(r5: int, g5: int, b5: int) -> int:
    return (b5 << 10) | (g5 << 5) | r5


def _rgb565(r5: int, g6: int, b5: int) -> int:
    return (r5 << 11) | (g6 << 5) | b5


def _argb1555(a1: int, r5: int, g5: int, b5: int) -> int:
    return (a1 << 15) | (r5 << 10) | (g5 << 5) | b5


def _argb4444(a4: int, r4: int, g4: int, b4: int) -> int:
    return (a4 << 12) | (r4 << 8) | (g4 << 4) | b4


def _make_pvrt_rect(width: int, height: int, pixel: int, words: list[int], *, spvr: tuple[int, int] | None = None) -> bytes:
    body = struct.pack(f"<{len(words)}H", *words)
    layout = (9 << 8) | pixel  # kind 9 = rectangle
    chunk = b"PVRT" + struct.pack("<IIHH", 8 + len(body), layout, width, height) + body
    if spvr is not None:
        return b"sPVR" + struct.pack("<2H", spvr[0], spvr[1]) + chunk
    return chunk


def _make_vdc(chunks: list[bytes], logical_count: int) -> bytes:
    return struct.pack("<I", logical_count) + b"".join(chunks)


def _make_vd3(entries: list[tuple[int, int, int, int, str, list[int]]]) -> bytes:
    parts = [struct.pack("<I", len(entries))]
    for sw, sh, uw, uh, name, words in entries:
        raw_name = name.encode("latin-1")[:16].ljust(16, b"\0")
        parts.append(struct.pack("<4h", sw, sh, uw, uh) + raw_name + struct.pack(f"<{len(words)}H", *words))
    return b"".join(parts)


def _make_minimal_level(tpages: list[int]) -> bytes:
    """Build a minimal valid .DDC/.DFX level referencing `tpages` on terrain faces."""
    # Body layout:
    #   0x000: level header (terrain ptr at +0x00, object table ptr at +0x3C)
    #   0x080: self-terminated empty object table (pointer to 0x080)
    #   0x100: terrain header (numVerts +0x18, numFaces +0x20, faces ptr +0x38, mats ptr +0x44)
    #   0x180: faces (12 bytes each)
    #   mats_at: materials (12 bytes each)
    obj_table = 0x080
    terrain_at = 0x100
    faces_at = 0x180
    mats_at = faces_at + 12 * len(tpages)
    body = bytearray(mats_at + 12 * len(tpages))

    struct.pack_into("<I", body, 0x00, terrain_at)
    struct.pack_into("<I", body, 0x3C, obj_table)
    struct.pack_into("<I", body, obj_table, obj_table)

    struct.pack_into("<I", body, terrain_at + 0x18, 3)
    struct.pack_into("<I", body, terrain_at + 0x20, len(tpages))
    struct.pack_into("<I", body, terrain_at + 0x38, faces_at)
    struct.pack_into("<I", body, terrain_at + 0x44, mats_at)

    for i, tp in enumerate(tpages):
        mo = 12 * i
        # Face: v0, v1, v2, attr=0 (textured), norm=0, mat_off=mo
        struct.pack_into("<6H", body, faces_at + 12 * i, 0, 1, 2, 0, 0, mo)
        # Material: u0,v0,clut, u1,v1,tpage, u2,v2,flags
        struct.pack_into("<BBHBBHBBH", body, mats_at + mo, 0, 0, 0, 255, 0, tp, 0, 255, 0)

    relocs = [0x00, 0x3C, obj_table, terrain_at + 0x38, terrain_at + 0x44]
    header = struct.pack("<2I", len(relocs), 0) + struct.pack(f"<{len(relocs)}I", *relocs)
    body_start = ((len(relocs) >> 9) + 1) * 0x800
    return header.ljust(body_start, b"\0") + bytes(body)


def _make_pkr(entries: list[tuple[str, str, bytes, bool]]) -> bytes:
    """Build a synthetic PKR2 archive: list of (dir_name, file_name, body, compress)."""
    by_dir: dict[str, list[tuple[str, bytes, bool]]] = {}
    for d, n, b, comp in entries:
        by_dir.setdefault(d, []).append((n, b, comp))
    dirs = list(by_dir.items())
    num_dirs = len(dirs)
    num_files = sum(len(v) for _, v in dirs)
    file_table_start = 16 + 40 * num_dirs
    data_start = file_table_start + 48 * num_files

    dir_rows = bytearray()
    file_rows = bytearray()
    payload = bytearray()
    cur_file_off = file_table_start
    for dname, files in dirs:
        dir_rows += dname.encode("latin-1")[:32].ljust(32, b"\0")
        dir_rows += struct.pack("<2I", cur_file_off, len(files))
        for fname, body, comp in files:
            packed = zlib.compress(body) if comp else body
            how = 1 if comp else 0xFFFFFFFE
            start = data_start + len(payload)
            file_rows += fname.encode("latin-1")[:32].ljust(32, b"\0")
            file_rows += struct.pack("<4I", how, start, len(body), len(packed))
            payload += packed
            cur_file_off += 48
    return b"PKR2" + struct.pack("<3I", 1, num_dirs, num_files) + bytes(dir_rows) + bytes(file_rows) + bytes(payload)


def _make_iso9660(filename: str, content: bytes) -> bytes:
    """Build a minimal valid 2048-byte-sector ISO9660 image with one root file."""
    root_lba = 18
    file_lba = 19
    name_bytes = f"{filename};1".encode("ascii")
    # Build root directory sector ('.', '..', and file entry)
    def dir_rec(lba: int, size: int, flags: int, ident: bytes) -> bytes:
        rec_len = 33 + len(ident) + (1 if len(ident) % 2 == 0 else 0)
        rec = bytearray(rec_len)
        rec[0] = rec_len
        struct.pack_into("<I", rec, 2, lba)
        struct.pack_into(">I", rec, 6, lba)
        struct.pack_into("<I", rec, 10, size)
        struct.pack_into(">I", rec, 14, size)
        rec[25] = flags
        rec[32] = len(ident)
        rec[33:33 + len(ident)] = ident
        return bytes(rec)

    root_sec = bytearray()
    root_sec += dir_rec(root_lba, 2048, 2, b"\x00")
    root_sec += dir_rec(root_lba, 2048, 2, b"\x01")
    root_sec += dir_rec(file_lba, len(content), 0, name_bytes)
    root_sec = bytes(root_sec).ljust(2048, b"\0")

    pvd = bytearray(2048)
    pvd[0:6] = b"\x01CD001"
    pvd[6] = 1
    pvd[40:72] = b"SYNTH_WIN".ljust(32, b" ")
    struct.pack_into("<H", pvd, 128, 2048)
    struct.pack_into(">H", pvd, 130, 2048)
    pvd[156:190] = dir_rec(root_lba, 2048, 2, b"\x00")[:34]

    term = bytearray(2048)
    term[0:6] = b"\xffCD001"
    term[6] = 1

    padded_content = content + b"\0" * ((-len(content)) % 2048)
    return (b"\0" * (16 * 2048)) + bytes(pvd) + bytes(term) + root_sec + padded_content


# ---- Tests ----------------------------------------------------------------------------------


class TestWinTextures(unittest.TestCase):
    def test_kr_channel_exact_parity(self):
        # Non-linear replicates top bits (kr_texture.c); linear shifts left only.
        self.assertEqual(wt.kr_channel(0, 5, False), 0)
        self.assertEqual(wt.kr_channel(31, 5, False), 255)
        self.assertEqual(wt.kr_channel(4, 5, False), 33)  # (4<<3)|(4>>2) = 33, not 32
        self.assertEqual(wt.kr_channel(4, 5, True), 32)
        self.assertEqual(wt.kr_channel(16, 6, False), 65)  # (16<<2)|(16>>4) = 65
        self.assertEqual(wt.kr_channel(16, 6, True), 64)
        self.assertEqual(wt.kr_channel(15, 4, False), 255)
        self.assertEqual(wt.kr_channel(15, 4, True), 240)

    def test_fnv1a_digest_known_vector(self):
        # 2x1 texture with ARGB8888 words 0xFF112233 and 0x80445566.
        words = [0xFF112233, 0x80445566]
        raw = struct.pack("<2I2I", 2, 1, *words)
        h = wt.FNV_BASIS
        for b in raw:
            h = ((h ^ b) * wt.FNV_PRIME) & wt.MASK64
        self.assertEqual(wt.kr_texpack_digest_argb(2, 1, words), h)
        self.assertEqual(wt.texpack_filename(2, 1, h), f"2x1-{h:016x}.png")

    def test_dreamcast_digest_rectangle_and_twiddled(self):
        # 8x8 RGB565 rectangle (linear=True) and twiddled (linear=False).
        words = [_rgb565((x * 4) & 31, (y * 8) & 63, ((x + y) * 2) & 31) for y in range(8) for x in range(8)]
        rect = fmt.Texture(8, 8, "", "rectangle", False, struct.pack("<64H", *words), pixel=1)
        d_rect, rgba_rect = wt.dreamcast_digest_and_rgba(rect)
        argb_rect = [
            (255 << 24)
            | (wt.kr_channel(v >> 11, 5, True) << 16)
            | (wt.kr_channel(v >> 5, 6, True) << 8)
            | wt.kr_channel(v, 5, True)
            for v in words
        ]
        self.assertEqual(d_rect, wt.kr_texpack_digest_argb(8, 8, argb_rect))
        self.assertEqual(len(rgba_rect), 8 * 8 * 4)

        twiddled_words = [0] * 64
        for y in range(8):
            for x in range(8):
                twiddled_words[fmt._spread(y) | (fmt._spread(x) << 1)] = words[y * 8 + x]
        tw = fmt.Texture(8, 8, "", "twiddled", False, struct.pack("<64H", *twiddled_words), pixel=1)
        d_tw, _ = wt.dreamcast_digest_and_rgba(tw)
        argb_tw = [
            (255 << 24)
            | (wt.kr_channel(v >> 11, 5, False) << 16)
            | (wt.kr_channel(v >> 5, 6, False) << 8)
            | wt.kr_channel(v, 5, False)
            for v in words
        ]
        self.assertEqual(d_tw, wt.kr_texpack_digest_argb(8, 8, argb_tw))
        self.assertNotEqual(d_rect, d_tw)

    def test_read_vdc_logical_handles_spvr_multi12(self):
        # Slot 0: normal 4x4, Slot 1: sPVR with bit-13 (0x2000) + 12 sub-chunks, Slot 2: 4x4.
        w0 = [_rgb565(31, 0, 0)] * 16
        w1 = [_rgb565(0, 63, 0)] * 16
        w2 = [_rgb565(0, 0, 31)] * 16
        chunks = [
            _make_pvrt_rect(4, 4, 1, w0),
            _make_pvrt_rect(4, 4, 1, w1, spvr=(0x2000 | 4, 4)),
            *[_make_pvrt_rect(4, 4, 1, [_rgb565(k, k, k)] * 16) for k in range(12)],
            _make_pvrt_rect(4, 4, 1, w2, spvr=(0x8000 | 3, 2)),
        ]
        slots = wt.read_vdc_logical(_make_vdc(chunks, logical_count=3))
        self.assertEqual(len(slots), 3)
        self.assertEqual(len(slots[0].sub_textures), 0)
        self.assertTrue(slots[1].flags & wt.SPVR_FLAG_MULTI12)
        self.assertEqual(len(slots[1].sub_textures), 12)
        self.assertEqual((slots[2].orig_width, slots[2].orig_height), (3, 2))
        self.assertTrue(slots[2].flags & wt.SPVR_FLAG_ALPHA)

    def test_transparency_opaque_cutout_smooth_alpha_and_mirroring(self):
        # 1. RGB565 (pixel=1): pure-black 0x0000 in Windows BGR555 MUST stay opaque (a=255).
        dc_words = [_rgb565(0, 0, 0) if (i % 2 == 0) else _rgb565(31, 63, 31) for i in range(16)]
        win_words = [_bgr555(0, 0, 0) if (i % 2 == 0) else _bgr555(31, 31, 31) for i in range(16)]
        dc_tex = fmt.Texture(4, 4, "", "rectangle", False, struct.pack("<16H", *dc_words), pixel=1)
        _, dc_rgba = wt.dreamcast_digest_and_rgba(dc_tex)
        slot = wt.DcSlot(0, dc_tex, 4, 4, False, 0, [])
        we = wt.WinEntry(0, fmt.Texture(4, 4, "BLK", "bgr555", False, struct.pack("<16H", *win_words)), 4, 4, 4, 4)
        res = wt.convert_windows_for_dreamcast(slot, dc_rgba, we)
        self.assertIsNotNone(res)
        out_rgba, mae, note = res
        self.assertLess(mae, 10.0)
        self.assertEqual(note, "opaque")
        self.assertTrue(all(a == 255 for a in out_rgba[3::4]))

        # 2. ARGB1555 (pixel=0): transparent cutout preserved where word==0.
        dc_words_c = [_argb1555(0, 0, 0, 0) if i < 8 else _argb1555(1, 31, 0, 0) for i in range(16)]
        win_words_c = [0 if i < 8 else _bgr555(31, 0, 0) for i in range(16)]
        dc_tex_c = fmt.Texture(4, 4, "", "rectangle", False, struct.pack("<16H", *dc_words_c), pixel=0)
        _, dc_rgba_c = wt.dreamcast_digest_and_rgba(dc_tex_c)
        slot_c = wt.DcSlot(0, dc_tex_c, 4, 4, False, 0, [])
        we_c = wt.WinEntry(0, fmt.Texture(4, 4, "CUT", "bgr555", False, struct.pack("<16H", *win_words_c)), 4, 4, 4, 4)
        res_c = wt.convert_windows_for_dreamcast(slot_c, dc_rgba_c, we_c)
        self.assertIsNotNone(res_c)
        out_c, _, _ = res_c
        self.assertEqual(list(out_c[3::4]), [0] * 8 + [255] * 8)

        # 3. ARGB4444 (pixel=2) smooth alpha preserved when upscaled to larger Windows 8x8.
        dc_words_4 = [_argb4444(8 if y < 2 else 15, 15, 0, 0) for y in range(4) for _x in range(4)]
        win_words_4 = [_bgr555(31, 0, 0) for _ in range(64)]
        dc_tex_4 = fmt.Texture(4, 4, "", "rectangle", False, struct.pack("<16H", *dc_words_4), pixel=2)
        _, dc_rgba_4 = wt.dreamcast_digest_and_rgba(dc_tex_4)
        slot_4 = wt.DcSlot(0, dc_tex_4, 4, 4, False, 0, [])
        we_4 = wt.WinEntry(0, fmt.Texture(8, 8, "GLOW", "bgr555", False, struct.pack("<64H", *win_words_4)), 8, 8, 8, 8)
        res_4 = wt.convert_windows_for_dreamcast(slot_4, dc_rgba_4, we_4)
        self.assertIsNotNone(res_4)
        out_4, _, note_4 = res_4
        self.assertEqual(note_4, "smooth-alpha")
        self.assertTrue(any(100 <= a <= 160 for a in out_4[3::4]))

        # 4. Negative signed_width flips ONLY when mirrored pixels match DC better.
        # Left half red, right half blue on DC; mirrored (left blue, right red) on Windows with sw=-4.
        dc_lr = [_rgb565(31, 0, 0) if x < 2 else _rgb565(0, 0, 31) for _y in range(4) for x in range(4)]
        win_rl = [_bgr555(0, 0, 31) if x < 2 else _bgr555(31, 0, 0) for _y in range(4) for x in range(4)]
        dc_tex_m = fmt.Texture(4, 4, "", "rectangle", False, struct.pack("<16H", *dc_lr), pixel=1)
        _, dc_rgba_m = wt.dreamcast_digest_and_rgba(dc_tex_m)
        slot_m = wt.DcSlot(0, dc_tex_m, 4, 4, False, 0, [])
        we_m = wt.WinEntry(0, fmt.Texture(4, 4, "MIRR", "bgr555", False, struct.pack("<16H", *win_rl)), -4, 4, 4, 4)
        res_m = wt.convert_windows_for_dreamcast(slot_m, dc_rgba_m, we_m)
        self.assertIsNotNone(res_m)
        out_m, mae_m, note_m = res_m
        self.assertEqual(note_m, "mirrored")
        self.assertLess(mae_m, 10.0)
        # After horizontal flip, top-left pixel (x=0) must be red (R>200, B<20).
        self.assertGreater(out_m[0], 200)
        self.assertLess(out_m[2], 20)

        # 5. Resolution downgrade guard: 8x8 DC vs 4x4 Windows is skipped.
        dc_big = fmt.Texture(8, 8, "", "rectangle", False, struct.pack("<64H", *([_rgb565(31, 0, 0)] * 64)), pixel=1)
        _, dc_big_rgba = wt.dreamcast_digest_and_rgba(dc_big)
        slot_big = wt.DcSlot(0, dc_big, 8, 8, False, 0, [])
        we_small = wt.WinEntry(0, fmt.Texture(4, 4, "SM", "bgr555", False, struct.pack("<16H", *([_bgr555(31, 0, 0)] * 16))), 4, 4, 4, 4)
        self.assertIsNone(wt.convert_windows_for_dreamcast(slot_big, dc_big_rgba, we_small))

    def test_cutout_pinhole_healing_thin_guard_and_identical_skip(self):
        # 1. Interior black-ink pinhole healing on ARGB1555 cutout (like 64x64/128x128 S4NPARK):
        # 64x64 sign: outer 4px border transparent, interior white with a 4x4 opaque-black symbol in center.
        dc_words = []
        win_words = []
        for y in range(64):
            for x in range(64):
                outer = x < 4 or x >= 60 or y < 4 or y >= 60
                dot = 30 <= x <= 33 and 30 <= y <= 33
                if outer:
                    dc_words.append(_argb1555(0, 0, 0, 0))
                    win_words.append(0)
                elif dot:
                    dc_words.append(_argb1555(1, 0, 0, 0))  # opaque pure black in DC!
                    win_words.append(0)                     # 0x0000 in Windows BGR555!
                else:
                    dc_words.append(_argb1555(1, 31, 31, 31))
                    win_words.append(_bgr555(31, 31, 31))
        dc_sign = fmt.Texture(64, 64, "", "rectangle", False, struct.pack("<4096H", *dc_words), pixel=0)
        _, dc_sign_rgba = wt.dreamcast_digest_and_rgba(dc_sign)
        slot_sign = wt.DcSlot(0, dc_sign, 64, 64, False, 0, [])
        we_sign = wt.WinEntry(0, fmt.Texture(64, 64, "SIGN", "bgr555", False, struct.pack("<4096H", *win_words)), 64, 64, 64, 64)
        res_sign = wt.convert_windows_for_dreamcast(slot_sign, dc_sign_rgba, we_sign)
        self.assertIsNotNone(res_sign)
        out_sign, _, note_sign = res_sign
        self.assertIn("healed-black", note_sign)
        # Outer border stays transparent (a=0), center black symbol is healed to opaque (a=255)!
        self.assertEqual(out_sign[0 * 4 + 3], 0)
        self.assertEqual(out_sign[(31 * 64 + 31) * 4 + 3], 255)
        self.assertEqual(out_sign[(32 * 64 + 32) * 4 + 3], 255)

        # 2. Thin 2px lattice cutout (like N4EW scaffold) is skipped by mipmap-survival guard,
        # unless keep_thin_cutouts=True is explicitly requested.
        thin_dc = [_argb1555(1, 20, 20, 10) if (x % 16 < 2 or y % 16 < 2) else _argb1555(0, 0, 0, 0)
                   for y in range(64) for x in range(64)]
        thin_win = [_bgr555(20, 20, 10) if (x % 16 < 2 or y % 16 < 2) else 0
                    for y in range(64) for x in range(64)]
        dc_thin = fmt.Texture(64, 64, "", "rectangle", False, struct.pack("<4096H", *thin_dc), pixel=0)
        _, dc_thin_rgba = wt.dreamcast_digest_and_rgba(dc_thin)
        slot_thin = wt.DcSlot(0, dc_thin, 64, 64, False, 0, [])
        we_thin = wt.WinEntry(0, fmt.Texture(64, 64, "SCAF", "bgr555", False, struct.pack("<4096H", *thin_win)), 64, 64, 64, 64)
        self.assertIsNone(wt.convert_windows_for_dreamcast(slot_thin, dc_thin_rgba, we_thin))
        self.assertIsNotNone(wt.convert_windows_for_dreamcast(slot_thin, dc_thin_rgba, we_thin, keep_thin_cutouts=True))

        # 3. Byte-identical same-size twiddled texture is skipped (zero gain).
        tw_words = [_argb1555(1, 15, 10, 5)] * 64
        win_same = [_bgr555(15, 10, 5)] * 64
        dc_tw = fmt.Texture(8, 8, "", "twiddled", False, struct.pack("<64H", *tw_words), pixel=0)
        _, dc_tw_rgba = wt.dreamcast_digest_and_rgba(dc_tw)
        slot_tw = wt.DcSlot(0, dc_tw, 8, 8, False, 0, [])
        we_same = wt.WinEntry(0, fmt.Texture(8, 8, "SAME", "bgr555", False, struct.pack("<64H", *win_same)), 8, 8, 8, 8)
        self.assertIsNone(wt.convert_windows_for_dreamcast(slot_tw, dc_tw_rgba, we_same))

    def test_synthetic_iso9660_pkr_end_to_end_and_git_refusal(self):
        with tempfile.TemporaryDirectory() as folder:
            checkout = Path(folder)
            (checkout / ".git").write_text("gitdir: ignored")
            target = checkout / "private" / "textures"
            with self.assertRaisesRegex(wt.PackError, "Git checkout"):
                wt.outside_checkouts(target)
            self.assertFalse(target.parent.exists())

        # Build synthetic DC folder (TESTLVL.DDC + TESTLVL.VDC) with shifted index (DC 0 -> WIN 1)
        # and synthetic Windows ISO containing LEVEL.PKR (TESTLVL.DFX + TESTLVL.VD3)!
        dc_words = [_rgb565(31, 0, 0) if (x + y) % 2 == 0 else _rgb565(0, 63, 0) for y in range(4) for x in range(4)]
        win_words_hi = [_bgr555(31, 0, 0) if ((x // 2) + (y // 2)) % 2 == 0 else _bgr555(0, 31, 0)
                        for y in range(8) for x in range(8)]
        dummy_win = [_bgr555(0, 0, 31)] * 16

        ddc = _make_minimal_level([0])
        vdc = _make_vdc([_make_pvrt_rect(4, 4, 1, dc_words)], logical_count=1)
        dfx = _make_minimal_level([1])  # shifted index 1 on Windows!
        vd3 = _make_vd3([
            (4, 4, 4, 4, "DUMMY", dummy_win),
            (8, 8, 8, 8, "UPGRADED", win_words_hi),
        ])
        pkr = _make_pkr([
            ("LEVEL/test", "TESTLVL.DFX", dfx, True),
            ("LEVEL/test", "TESTLVL.VD3", vd3, False),
        ])
        iso = _make_iso9660("LEVEL.PKR", pkr)

        with tempfile.TemporaryDirectory() as tmp:
            base = Path(tmp)
            dc_dir = base / "dc"
            dc_dir.mkdir()
            (dc_dir / "TESTLVL.DDC").write_bytes(ddc)
            (dc_dir / "TESTLVL.VDC").write_bytes(vdc)
            win_iso = base / "SYNTH.ISO"
            win_iso.write_bytes(iso)
            pack_out = base / "pack"

            stats = wt.build_pack(dc_dir, win_iso, pack_out, include_small=False, quiet=True)
            self.assertEqual(stats.levels_processed, 1)
            self.assertEqual(stats.paired_structural, 1)
            self.assertEqual(stats.written_images, 1)
            self.assertEqual(stats.higher_res_images, 1)

            dc_tex = wt.read_vdc_logical(vdc)[0].texture
            expected_digest, _ = wt.dreamcast_digest_and_rgba(dc_tex)
            expected_png = pack_out / wt.texpack_filename(4, 4, expected_digest)
            self.assertTrue(expected_png.is_file())
            png_bytes = expected_png.read_bytes()
            self.assertTrue(png_bytes.startswith(b"\x89PNG\r\n\x1a\n"))
            # Verify IHDR width/height is upgraded 8x8!
            pw, ph = struct.unpack_from(">2I", png_bytes, 16)
            self.assertEqual((pw, ph), (8, 8))
            manifest = (pack_out / "manifest.tsv").read_text(encoding="utf-8")
            self.assertIn("UPGRADED", manifest)
            self.assertIn(expected_png.name, manifest)


class TestBindingsProfiles(unittest.TestCase):
    EXPECTED_PROFILES = {
        "keyboard.txt": "1",
        "2p-keyboard-pad.txt": "2",
        "3p.txt": "3",
        "4p.txt": "4",
    }

    def test_profiles_exist_and_validate_with_katana_bindings_checker(self):
        bindings_dir = ROOT / "bindings"
        self.assertTrue(bindings_dir.is_dir())
        checker = ROOT / "katana-recomp/tools/bindings.py"
        cc = shutil.which(os.environ.get("CC", "cc")) or shutil.which("gcc") or shutil.which("clang")
        if not checker.is_file() or not cc:
            self.skipTest("katana-recomp/tools/bindings.py or C compiler unavailable")

        for filename, expected_players in self.EXPECTED_PROFILES.items():
            path = bindings_dir / filename
            with self.subTest(profile=filename):
                self.assertTrue(path.is_file())
                res = subprocess.run(
                    [sys.executable, "-B", str(checker), "--cc", cc, str(path)],
                    capture_output=True,
                    text=True,
                    check=False,
                )
                self.assertEqual(res.returncode, 0, f"{filename} failed validation:\n{res.stderr}")
                self.assertEqual(res.stderr.strip(), "", f"{filename} emitted warnings:\n{res.stderr}")
                parsed = {}
                for line in res.stdout.splitlines():
                    if "=" in line:
                        k, v = line.split("=", 1)
                        parsed[k.strip()] = v.strip()
                self.assertEqual(parsed.get("players"), expected_players)
                self.assertEqual(parsed.get("keyboard"), "A")
                self.assertEqual(parsed.get("pads"), "auto")
                self.assertEqual(parsed.get("mouse-steer"), "off")
                self.assertIn("key:Space", parsed.get("a", ""))
                self.assertIn("pad:south", parsed.get("a", ""))
                self.assertIn("pad:east", parsed.get("b", ""))
                self.assertIn("pad:right-trigger", parsed.get("right-trigger", ""))
                self.assertIn("key:Enter", parsed.get("start", ""))


class TestPackagePlayer(unittest.TestCase):
    def test_options_txt_generation(self):
        opt_default = pkg.format_options_txt(bindings_rel="bindings/keyboard.txt")
        self.assertIn("--bindings bindings/keyboard.txt", opt_default)
        self.assertIn("--memory saves", opt_default)
        self.assertIn("--states states", opt_default)
        self.assertIn("--scale 2", opt_default)
        self.assertIn("# --wide", opt_default)
        self.assertIn("# --msaa 4", opt_default)
        self.assertIn("# --fullscreen", opt_default)
        self.assertIn("# --textures textures", opt_default)

        opt_full = pkg.format_options_txt(
            bindings_rel="bindings/4p.txt",
            scale=3,
            wide=True,
            msaa=4,
            fullscreen=True,
            textures_rel="my textures",
        )
        lines = [ln for ln in opt_full.splitlines() if ln and not ln.startswith("#")]
        self.assertEqual(
            lines,
            [
                "--bindings bindings/4p.txt",
                "--memory saves",
                "--states states",
                "--scale 3",
                "--wide",
                "--msaa 4",
                "--fullscreen",
                '--textures "my textures"',
            ],
        )

    def test_options_txt_rejects_invalid_values(self):
        with self.assertRaises(pkg.PackageError):
            pkg.format_options_txt(bindings_rel="bindings/keyboard.txt", scale=0)
        with self.assertRaises(pkg.PackageError):
            pkg.format_options_txt(bindings_rel="bindings/keyboard.txt", scale=9)
        with self.assertRaises(pkg.PackageError):
            pkg.format_options_txt(bindings_rel="bindings/keyboard.txt", msaa=3)

    def test_readme_and_git_checkout_refusal(self):
        text = pkg.format_player_readme(
            binary_name="OpenMagicalRacingTour",
            players=4,
            scale=2,
            wide=True,
            msaa=4,
            has_textures=True,
            extracted_tracks=False,
        )
        self.assertIn("1708 x 960 (16:9 widescreen), MSAA 4x", text)
        self.assertIn("4 player(s)", text)
        self.assertIn("enabled (textures/)", text)
        self.assertIn("saves/A1.bin", text)

        with tempfile.TemporaryDirectory() as folder:
            checkout = Path(folder)
            (checkout / ".git").mkdir()
            target = checkout / "player-inside-git"
            with self.assertRaisesRegex(pkg.PackageError, "Git checkout"):
                pkg.outside_checkouts(target)
            self.assertFalse(target.exists())


if __name__ == "__main__":
    unittest.main()
