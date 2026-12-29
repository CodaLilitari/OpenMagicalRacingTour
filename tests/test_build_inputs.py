"""Synthetic data only. No disc, generated code, or SDK needed."""
from __future__ import annotations

import json
from pathlib import Path
import sys
import tempfile
import unittest
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
import build_dc as bd
import disc_inputs as di
from package_android import stage_gdi


class BuildInputs(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        # Match build_dc.ROOT even when Windows reports a short TEMP path.
        self.root = Path(tmp.name).resolve(strict=True)

    def test_headless_build_with_a_bundled_toolkit(self):
        """A verified release has no Git checkout or toolkit stamp in its work folder."""
        root, work = self.root / "bundle", self.root / "work"
        toolkit = root / "katana-recomp"
        (toolkit / "tools").mkdir(parents=True)
        entries = {}
        for name in ("tools/headless.py", "tools/play.py"):
            file = toolkit / name
            file.write_bytes(b"# stub\n")
            entries[name] = di.file_hash(file)
        inputs = {"katana_recomp_commit": "1" * 40, "patches_sha256": {}}
        (root / "omrt-source.json").write_text(
            json.dumps(dict(inputs, schema=1, toolkit_files=entries)), encoding="utf-8")
        boot = self.root / "boot.bin"
        boot.write_bytes(b"test boot")
        output = work / "builds/kr-headless-test/kr_headless.exe"

        def compile_runner(*command, **options):
            self.assertIn(toolkit / "tools/headless.py", command)
            output.parent.mkdir()
            output.write_bytes(b"test runner")

        with (patch.object(bd, "ROOT", root),
              patch.object(bd, "verified_boot", return_value=boot),
              patch.object(bd, "prepare_tracks"),
              patch.object(bd, "run", side_effect=compile_runner),
              patch.object(sys, "argv", ["build_dc.py", "test.gdi", str(work), "--baseline"])):
            self.assertEqual(bd.main(), 0)
        self.assertFalse((work / "omrt-toolkit.json").exists())
        metadata = json.loads(output.with_name("omrt-build.json").read_text(encoding="utf-8"))
        self.assertEqual(metadata, bd.runner_metadata(output, boot, "baseline", inputs))

    def test_native_build_refuses_partial_overrides(self):
        with patch.object(bd, "ROOT", self.root):
            with self.assertRaisesRegex(ValueError, "incomplete native"):
                bd.native_build_flags(clean_room=False)
            for table, src in bd.NATIVE_FAMILIES:
                for name in (table, src):
                    file = self.root / name
                    file.parent.mkdir(exist_ok=True)
                    file.touch()
            self.assertEqual(bd.native_build_flags(clean_room=False).count("--native"), 7)
            with self.assertRaisesRegex(ValueError, "incomplete cleanroom"):
                bd.native_build_flags()

    def test_build_subfolder_cannot_leave_private_work_or_enter_git(self):
        nested = self.root / "builds"
        nested.mkdir()
        (nested / ".git").write_text("gitdir: ignored")
        with self.assertRaisesRegex(ValueError, "Git checkout"):
            bd.work_subdir(self.root, "builds")
        with self.assertRaisesRegex(ValueError, "Git checkout"):
            bd.external_folder(self.root / ".git" / "build")
        redirect = self.root / "redirect"
        try:
            redirect.symlink_to(nested, target_is_directory=True)
        except OSError:
            # Creating symlinks may require Windows developer mode.
            return
        with self.assertRaisesRegex(ValueError, "linked build"):
            bd.work_subdir(self.root, "redirect")

    def test_gdi_shared_slices_and_changed_input(self):
        gdi, data, stage = self.root / "test.gdi", self.root / "data file.bin", self.root / "stage"
        stage.mkdir()
        gdi.write_text('3\n1 0 4 2352 "data file.bin" 0\n2 20 0 2352 "data file.bin" 3\n'
                       '3 40 4 2352 "data file.bin" 6\n', encoding="ascii")
        data.write_bytes(b"ABCDEFGHI")
        before = di.source_hashes(gdi)
        stage_gdi(gdi, stage, self.root / "dest.chd")
        self.assertEqual([p.read_bytes() for p in sorted(stage.glob("*.bin"))], [b"ABC", b"DEF", b"GHI"])
        self.assertEqual(before, di.source_hashes(gdi))
        data.write_bytes(b"JBCDEFGHI")
        self.assertNotEqual(before, di.source_hashes(gdi))

    def test_full_fresh_track_set_and_reuse(self):
        image = self.root / "disc.chd"
        image.write_bytes(b"one")
        target = self.root / "tracks"
        calls = []
        layout = ["1 data 0 1 track01.iso", "2 audio 3 1 -", "3 audio 5 1 -"]
        sample = self.root / "data"
        sample.write_bytes(b"d" * 2048)

        def fake(cmd, **kwargs):
            action, folder = cmd[3], Path(cmd[5])
            calls.append(action)
            if action == "tracks":
                folder.mkdir()
                (folder / "disc.toc").write_text("1 data 0 3 track01.iso\n2 audio 3 2 -\n3 audio 5 1 -\n")
                (folder / "track01.iso").write_bytes(sample.read_bytes() + b"0" * 4096)
            else:
                (folder / "track02.raw").write_bytes(b"A" * (2352 * 2))
                (folder / "track03.raw").write_bytes(b"B" * 2352)

        with patch.object(di, "EXPECTED_TOC", layout), \
                patch.object(di, "DATA_TRACK_SHA256", {"track01.iso": di.file_hash(sample)}), \
                patch.object(di.subprocess, "run", side_effect=fake):
            for _ in range(2):
                self.assertEqual(di.prepare_tracks(image, self.root, target), target)
            self.assertEqual(calls, ["tracks", "audio"])
            self.assertEqual((target / "disc.toc").read_text().splitlines()[1:], layout)
            self.assertEqual((target / "track02.raw").read_bytes(), b"A" * 2352)
            image.write_bytes(b"two")
            with self.assertRaisesRegex(ValueError, "stale"):
                di.prepare_tracks(image, self.root, target)
            image.write_bytes(b"one")
            raw = target / "track03.raw"
            raw.write_bytes(b"C" * 2352)
            with self.assertRaisesRegex(ValueError, "stale"):
                di.prepare_tracks(image, self.root, target)
            self.assertEqual(raw.read_bytes(), b"C" * 2352)
            raw.unlink()
            with self.assertRaisesRegex(ValueError, "incomplete track"):
                di.prepare_tracks(image, self.root, target)
            self.assertEqual(calls, ["tracks", "audio"])

    def test_legacy_folders_are_preserved(self):
        saved = self.root / "katana-recomp"
        saved.mkdir()
        (saved / "original").write_bytes(b"keep")
        source = self.root / "source"
        source.mkdir()
        with patch.object(bd, "ROOT", source), patch.object(bd, "toolkit_inputs", return_value={}):
            with self.assertRaisesRegex(ValueError, "stale"):
                bd.patched_toolkit(self.root)
            (source / "omrt-source.json").write_text("{}")
            with self.assertRaisesRegex(ValueError, "fresh workspace"):
                bd.patched_toolkit(self.root)
        self.assertEqual((saved / "original").read_bytes(), b"keep")
        tracks = self.root / "tracks"
        tracks.mkdir()
        raw = tracks / "track02.raw"
        raw.write_bytes(b"original")
        image = self.root / "in.chd"
        image.write_bytes(b"test")
        with self.assertRaisesRegex(ValueError, "stale"):
            di.prepare_tracks(image, self.root, tracks)
        self.assertEqual(raw.read_bytes(), b"original")

    def test_older_runner_cannot_be_labelled_as_new(self):
        old = self.root / "kr-headless-old"
        old.mkdir()
        (old / "kr_headless.exe").touch()
        with self.assertRaisesRegex(ValueError, "expected one new"):
            bd.new_binary(self.root, {old}, "kr_headless")
        new = self.root / "kr-headless-new"
        new.mkdir()
        (new / "kr_headless").touch()
        self.assertEqual(bd.new_binary(self.root, {old}, "kr_headless"), new / "kr_headless")

    def test_update_requires_current_unchanged_baseline(self):
        boot, runner = self.root / "boot", self.root / "runner"
        boot.write_bytes(b"game")
        runner.write_bytes(b"runner")
        marker = self.root / "omrt-build.json"
        inputs = {"katana_recomp_commit": "a" * 40, "patches_sha256": {"0001.patch": "b" * 64}}
        with patch.object(bd, "toolkit_inputs", return_value=inputs):
            with self.assertRaisesRegex(ValueError, "omrt-build.json"):
                bd.baseline_metadata(runner, boot)
            for mode in ("native", "libraries", "baseline"):
                marker.write_text(json.dumps(bd.runner_metadata(runner, boot, mode, inputs)))
                if mode != "baseline":
                    with self.assertRaisesRegex(ValueError, "does not match"):
                        bd.baseline_metadata(runner, boot)
            meta = bd.baseline_metadata(runner, boot)
            self.assertEqual(meta["katana_recomp_commit"], "a" * 40)
            self.assertEqual(meta["patches_sha256"], inputs["patches_sha256"])
            self.assertEqual(meta["runner_sha256"], di.file_hash(runner))
            runner.write_bytes(b"other")
            with self.assertRaisesRegex(ValueError, "does not match"):
                bd.baseline_metadata(runner, boot)
            runner.write_bytes(b"runner")
            inputs["patches_sha256"]["0002.patch"] = "c" * 64
            with self.assertRaisesRegex(ValueError, "does not match"):
                bd.baseline_metadata(runner, boot)


if __name__ == "__main__":
    unittest.main()
