"""Tiny synthetic textures exercise the private recipe with no game data."""
from contextlib import redirect_stdout
import hashlib
import io
import json
import os
from pathlib import Path
import shutil
import struct
import subprocess
import sys
import tempfile
from types import SimpleNamespace
import unittest
from unittest import mock
import zlib

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tools"))
import disc_inputs
import hd_recipe as hd
import setup_player as setup


class Recipe(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.work = Path(temp.name).resolve()

    def test_recipe_targets_original_files(self):
        rules = hd.recipe()
        self.assertEqual(rules["data_sha256"], disc_inputs.DATA_TRACK_SHA256)
        self.assertEqual(len(rules["vdc"]), 36)
        self.assertEqual(len(set(rules["movies"])), 7)
        self.assertEqual((rules["images"], rules["pc_detail"]), (5987, 334))
        self.assertEqual(rules["audio_hz"], 48000)
        for name, spec in rules["vdc"].items():
            self.assertTrue(name.endswith(".VDC"))
            self.assertGreater(spec["bytes"], 0)
            self.assertRegex(spec["sha256"], "^[0-9a-f]{64}$")
        path = self.work / "test.json"
        path.write_text(json.dumps(dict(rules, images=1)))
        with mock.patch.object(hd, "RECIPE", path), self.assertRaises(ValueError):
            hd.recipe()

    def test_reject_wrong_sources_before_scaling(self):
        r = hd.recipe()
        wrong = self.work / "LEVEL.PKR"
        wrong.write_bytes(b"x")
        with self.assertRaises(ValueError):
            hd.windows_input(wrong, r)
        with self.assertRaises(ValueError):
            hd.build(wrong, self.work / "out", toolkit=self.work, compiler="unused", windows=wrong)
        self.assertFalse((self.work / "out").exists())
        with self.assertRaisesRegex(ValueError, "new local"):
            hd.build(wrong, wrong, toolkit=self.work, compiler="unused")
        self.assertEqual(wrong.read_bytes(), b"x")
        image = mock.Mock()
        entry = SimpleNamespace(path="/one.vdc", size=2, is_dir=False)
        image.walk.return_value = [entry]
        image.read_file.return_value = b"xx"
        with self.assertRaisesRegex(ValueError, "V1.001"):
            list(hd.originals(image, r))
        image.read_file.assert_not_called()
        with self.assertRaisesRegex(ValueError, "differs"):
            list(hd.originals(image, dict(vdc={"/ONE.VDC": {"bytes": 2, "sha256": "0" * 64}})))

    def test_alternates_are_not_slots(self):
        a = SimpleNamespace(texture=0, sub_textures=tuple(range(1, 13)))
        b = SimpleNamespace(texture=13, sub_textures=())
        with mock.patch.object(hd.art, "read_vdc_logical", return_value=[a, b]):
            self.assertEqual(list(hd.textures(b"")), list(range(14)))

    def test_descriptor_is_portable_and_never_overwrites(self):
        path = setup.disc_descriptor(self.work)
        for row in disc_inputs.EXPECTED_TOC:
            i, kind, _, _, name = row.split()
            if kind == "audio":
                name = f"track{int(i):02d}.raw"
            (self.work / name).write_bytes(b"x")
        rows = disc_inputs.gdi_rows(path)
        self.assertEqual(len(rows), 19)
        self.assertNotIn(str(self.work), path.read_text())
        for spec, row in zip(disc_inputs.EXPECTED_TOC, rows):
            i, kind, start, _, name = spec.split()
            audio = kind == "audio"
            expect = f"track{int(i):02d}.raw" if audio else name
            self.assertEqual(row, (i, start, "0" if audio else "4", "2352" if audio else "2048",
                                   self.work / expect, 0))
        path.write_bytes(b"keep")
        with self.assertRaises(FileExistsError):
            setup.disc_descriptor(self.work)
        self.assertEqual(path.read_bytes(), b"keep")

    def test_coverage_and_integrity(self):
        name = "2x2-1234567890abcdef.png"
        data = hd.fmt.png(4, 4, bytes([255, 1, 2, 255]) * 16)
        layout = hashlib.sha256(f"{name}\tuk-2x\t4\t4\n".encode()).hexdigest()
        rules = dict(images=1, pc_detail=1, layouts={"hd-pc": layout, "hd": layout})
        detail = {name: (2, 2, b"a" * 16)}
        stage = self.work / "stage"
        stage.mkdir()
        fake = [(name, 2, 2, b"x" * 16)]
        with mock.patch.object(hd, "originals", return_value=fake), mock.patch.object(hd, "recipe", return_value=rules):
            with mock.patch.object(hd, "expand", return_value=[(name, data)]) as scale:
                result = hd._write(None, stage, rules, None, detail)
                self.assertTrue(scale.called)
            with mock.patch.dict(rules["layouts"], {"hd-pc": "0" * 64}), self.assertRaises(ValueError):
                hd.verify(stage, pc=True)
            self.assertEqual(result, hd.Result(1, 1, 16))
            self.assertEqual(hd.verify(stage, pc=True), result)
            with self.assertRaises(ValueError):
                hd.verify(stage, pc=False)
            (stage / name).write_bytes(data[:-1] + b"x")
            with self.assertRaisesRegex(ValueError, "changed"):
                hd.verify(stage, pc=True)
            (stage / name).write_bytes(data)
            (stage / "extra").write_bytes(b"x")
            with self.assertRaises(ValueError):
                hd.verify(stage, pc=True)
            (stage / hd.INDEX).write_bytes(b"changed")
            with self.assertRaisesRegex(ValueError, "recipe changed"):
                hd.verify(stage, pc=True)

    def test_complete_pack_required(self):
        with mock.patch.object(hd, "originals", return_value=[]), self.assertRaisesRegex(ValueError, "original artwork"):
            hd._write(None, self.work, hd.recipe(), None, None)
        self.assertFalse((self.work / hd.RECEIPT).exists())
        bad = [("x", 2, 1, bytes(7))]
        with self.assertRaises(ValueError):
            list(hd.expand(None, bad))

    def test_pack_choice_movie_and_defaults(self):
        self.assertFalse(setup.Settings().hd_movies)
        self.assertEqual(setup.Settings().textures, "dreamcast")
        for name in ("hd", "hd-pc"):
            setup.Settings(hd_movies=True, textures=name).validate()
        with self.assertRaises(ValueError):
            setup.Settings(hd_movies="False").validate()
        with self.assertRaisesRegex(ValueError, "Windows"):
            image = self.work / "dc.gdi"
            image.touch()
            setup.create(image, self.work / "new", setup.Settings(textures="hd-pc"))

    def test_upgrade_is_a_verified_independent_copy(self):
        old, fresh = self.work / "Árcade" / "tracks", self.work / "new" / "tracks"
        old.mkdir(parents=True)
        contents = {"track01.iso": b"A" * 2048, "track02.raw": b"B" * 2352}
        rows = ["1 data 0 1 track01.iso", "2 audio 1 1 -"]
        for name, data in contents.items():
            (old / name).write_bytes(data)
        (old / "disc.toc").write_text("\n".join(rows) + "\n")
        digests = {k: hashlib.sha256(v).hexdigest() for k, v in contents.items()}
        (old / "omrt-tracks.json").write_text(json.dumps({"tracks_sha256": digests}))
        before = sorted(x.name for x in old.iterdir())
        with (mock.patch.object(disc_inputs, "EXPECTED_TOC", rows),
              mock.patch.object(disc_inputs, "DATA_TRACK_SHA256", {"track01.iso": digests["track01.iso"]})):
            with redirect_stdout(io.StringIO()):
                result = setup.reuse_tracks(old, fresh)
                self.assertEqual(disc_inputs.prepare_tracks(result, self.work, fresh), fresh)
            self.assertEqual(before, sorted(x.name for x in old.iterdir()))
            for name, data in contents.items():
                self.assertEqual((fresh / name).read_bytes(), data)
                self.assertFalse((old / name).samefile(fresh / name))
            (old / "track02.raw").write_bytes(b"?" * 2352)
            with self.assertRaisesRegex(ValueError, "tracks changed"), redirect_stdout(io.StringIO()):
                setup.reuse_tracks(old, self.work / "bad")
            self.assertFalse((self.work / "bad").exists())

    def test_only_memory_cards_are_transferred(self):
        old, new = self.work / "old", self.work / "new"
        for root in (old, new):
            (root / "saves").mkdir(parents=True)
            (root / "states").mkdir()
        (old / setup.MANAGED).write_text("{}")
        (old / "states" / "slot1").write_bytes(b"previous")
        data = bytes(range(256)) * 512
        for name in ("A1.bin", "D2.bin", "notes.txt", "A3.bin", "slot"):
            (old / "saves" / name).write_bytes(data)
        with redirect_stdout(io.StringIO()):
            setup.transfer_cards(old, new)
        self.assertEqual(sorted(x.name for x in (new / "saves").iterdir()), ["A1.bin", "D2.bin"])
        self.assertEqual(list((new / "states").iterdir()), [])
        self.assertEqual((new / "saves/A1.bin").read_bytes(), data)
        (new / "saves/A1.bin").write_bytes(b"changed")
        with self.assertRaises(FileExistsError):
            setup.transfer_cards(old, new)
        self.assertEqual((old / "saves/A1.bin").read_bytes(), data)
        self.assertEqual((new / "saves/A1.bin").read_bytes(), b"changed")
        (old / "saves/A1.bin").write_bytes(b"bad")
        with self.assertRaisesRegex(ValueError, "size"):
            setup.transfer_cards(old, new)

    def test_upgrade_requires_fresh_independent_output(self):
        source = self.work / "old" / "tracks" / "disc.toc"
        source.parent.mkdir(parents=True)
        source.touch()
        with self.assertRaisesRegex(ValueError, "direct read"):
            setup.create(source, self.work / "new", setup.Settings(), tracks=False)
        with self.assertRaisesRegex(ValueError, "outside the old"):
            setup.create(source, source.parent.parent / "new", setup.Settings())
        gdi = self.work / "disc.gdi"
        gdi.touch()
        with self.assertRaisesRegex(ValueError, "Copy cards"):
            setup.create(gdi, self.work / "new", setup.Settings(), copy_cards=True)


class Scale(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        compiler = os.environ.get("CC") or ("clang" if os.name == "nt" else "cc")
        if not shutil.which(compiler):
            raise unittest.SkipTest("No C compiler for the texture helper")
        tmp = tempfile.TemporaryDirectory()
        cls.addClassCleanup(tmp.cleanup)
        cls.binary = hd.compile_helper(Path(tmp.name).resolve(), compiler)

    def run_helper(self, data):
        return subprocess.run([str(self.binary)], input=data, capture_output=True, timeout=15, cwd=self.binary.parent)

    def test_bad_records(self):
        for data in (b"?", struct.pack("<HH", 0, 2), struct.pack("<HH", 1025, 1),
                     struct.pack("<HH", 1, 1025), struct.pack("<HH", 1, 1) + b"abc"):
            self.assertNotEqual(self.run_helper(data).returncode, 0)

    def test_constant_batches_and_binary_io(self):
        pixel = bytes([13, 10, 26, 255])
        batch = [("a", 1, 1, pixel), ("b", 7, 5, pixel * 35)]
        outputs = list(hd.expand(self.binary, batch))
        for (name, w, h, _), (out, png) in zip(batch, outputs, strict=True):
            self.assertEqual(name, out)
            self.assertEqual(hd._png_size(png), (w * 2, h * 2))
            self.assertEqual(zlib.decompress(png[41:-16]), (b"\0" + pixel * (w * 2)) * (h * 2))

    def test_cutout_coverage_and_colour_bleed(self):
        rgba = bytes([210, 5, 2, 255, 0, 255, 255, 0]) * 2
        result = self.run_helper(struct.pack("<HH", 2, 2) + rgba)
        self.assertEqual(result.returncode, 0)
        self.assertEqual(result.stdout[3::4], bytes([255, 255, 0, 0]) * 4)
        self.assertEqual(result.stdout[:12], bytes([210, 5, 2, 255]) * 2 + bytes([210, 5, 2, 0]))
        rgba = bytes([255, 0, 0, 128, 0, 255, 255, 0])
        data = self.run_helper(struct.pack("<HH", 2, 1) + rgba).stdout
        self.assertEqual(data[3::4], bytes([128, 96, 32, 0]) * 2)
        self.assertEqual(data[4:12], bytes([255, 0, 0, 96, 255, 0, 0, 32]))

    def test_reconstruction_is_symmetric_and_bounded(self):
        pixels = [bytes([v, v, v, 255]) for v in (32, 32, 217, 217, 32, 217, 217, 217, 32)]
        def scale(items):
            result = self.run_helper(struct.pack("<HH", 3, 3) + b"".join(items))
            self.assertEqual(result.returncode, 0)
            self.assertEqual(len(result.stdout), 6 * 6 * 4)
            return result.stdout[::4]
        original = scale(pixels)
        self.assertEqual(original, scale(reversed(pixels))[::-1])
        self.assertEqual((min(original), max(original)), (32, 217))
        self.assertTrue(any(32 < v < 217 for v in original))


if __name__ == "__main__":
    unittest.main()
