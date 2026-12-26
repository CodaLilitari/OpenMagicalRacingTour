"""Disc-free coverage of the single-request launcher bridge and portable player state."""
from dataclasses import asdict, replace
import json
from pathlib import Path
import sys
import tempfile
import unittest
from unittest import mock

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tools"))
import desktop
import disc_inputs
import setup_player as setup


class Desktop(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.base = Path(tmp.name).resolve()
        self.player = self.base / "Písta 1"
        self.root = self.base / "Setup"
        self.root.mkdir()
        self.patch(desktop.bd, "ROOT", self.root)
        self.patch(disc_inputs, "EXPECTED_TOC", ["1 data 0 1 track01.iso", "2 audio 1 1 -"])
        self.state = setup.Settings()

    def patch(self, module, name, value):
        p = mock.patch.object(module, name, value)
        self.addCleanup(p.stop)
        return p.start()

    def make(self):
        p = self.player
        for name in (setup.pkg.player_binary_name(), "SDL3.dll", *setup.pkg.PLAYER_BINDINGS.values(),
                     "saves/A1.bin", "states/slot", "tracks/track01.iso", "tracks/track02.raw"):
            path = p / name
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_bytes(b"local")
        tracks = p / "tracks"
        (tracks / "disc.toc").write_text("# table\n" + "\n".join(disc_inputs.EXPECTED_TOC) + "\n")
        (tracks / "track01.iso").write_bytes(b"a" * 2048)
        (tracks / "track02.raw").write_bytes(b"b" * 2352)
        self.patch(disc_inputs, "DATA_TRACK_SHA256", {"track01.iso": disc_inputs.file_hash(tracks / "track01.iso")})
        hashes = disc_inputs._tracks(tracks, fresh=False)
        (tracks / "omrt-tracks.json").write_text(json.dumps({"tracks_sha256": hashes}))
        (p / "disc.txt").write_text("tracks\n")
        setup._store(p, self.state, "dreamcast", setup.VERSION)
        return p

    def request(self, action, **opts):
        return desktop.request(dict(action=action, folder=str(self.player), **opts))

    def test_empty_defaults_and_bad_commands(self):
        info = desktop.request({"action": "status"})
        self.assertFalse(info["installed"])
        self.assertEqual(info["settings"], asdict(self.state))
        self.assertFalse(Path(info["folder"]).exists())
        with self.assertRaisesRegex(ValueError, "absolute"):
            desktop.request({"action": "status", "folder": "../player"})
        with self.assertRaisesRegex(ValueError, "Unknown"):
            self.request("run")
        with self.assertRaisesRegex(ValueError, "Dreamcast"):
            self.request("create", settings=asdict(self.state))
        self.assertFalse(self.player.exists())

    def test_bad_disc_stops_before_a_build(self):
        chd = self.base / "wrong.chd"
        chd.write_bytes(b"other data")
        gdi = self.base / "incomplete.gdi"
        gdi.write_text("1\n1 0 4 2352 track01.bin 0\n", encoding="ascii")
        with mock.patch.object(setup, "create", side_effect=AssertionError("must not build")):
            for path, error in ((chd, "CHD header"), (gdi, "missing")):
                with self.subTest(path=path), self.assertRaisesRegex(ValueError, error):
                    self.request("create", disc=str(path), settings=asdict(self.state))
        self.assertFalse(self.player.exists())
        self.assertEqual(chd.read_bytes(), b"other data")

    def test_startup_remembers_sibling_and_tolerates_a_move(self):
        p = self.make()
        self.assertEqual(setup.disc_path(p), p / "tracks")
        self.assertIn("--disc tracks\n", (p / "options.txt").read_text())
        self.assertNotIn(str(self.base), (p / "options.txt").read_text())
        info = self.request("save", settings=asdict(self.state))
        self.assertTrue(info["extracted"] and info["installed"])
        state = setup.state_path()
        self.assertFalse(Path(json.loads(state.read_text())["player"]).is_absolute())
        self.assertEqual(desktop.request({"action": "status"}), info)
        new = self.base / "Písta 2"
        p.rename(new)
        self.assertIsNone(setup.last_player())
        self.assertEqual(setup.disc_path(new), new / "tracks")
        self.assertTrue(desktop.inspect(new, verify=True)["extracted"])
        setup.remember(new)
        self.assertEqual(setup.last_player(), new)

    def test_custom_state_is_left_alone(self):
        self.make()
        path = setup.state_path()
        path.write_text("custom config")
        self.assertIsNone(setup.last_player())
        result = self.request("save", settings=asdict(replace(self.state, scale=3)))
        self.assertIn("warning", result)
        self.assertEqual(path.read_text(), "custom config")
        self.assertEqual(setup.load(self.player)[1].scale, 3)

    def test_preflight_before_any_windows_import(self):
        p = self.make()
        config = asdict(replace(self.state, textures="detail"))
        wrong = self.base / "unknown.iso"
        wrong.write_bytes(b"disc")
        original = (p / setup.MANAGED).read_bytes()
        with self.assertRaisesRegex(ValueError, "UK"):
            self.request("save", windows=str(wrong), settings=config)
        self.assertEqual((p / setup.MANAGED).read_bytes(), original)
        self.assertFalse((p / "textures-detail").exists())
        self.patch(desktop, "WINDOWS", {".iso": (wrong.stat().st_size, disc_inputs.file_hash(wrong))})
        self.assertEqual(desktop.verify_pc(wrong), wrong)
        wrong.write_bytes(b"copy")
        with self.assertRaisesRegex(ValueError, "UK"):
            desktop.verify_pc(wrong)

    def test_damage_detection_without_repair_writes(self):
        p = self.make()
        track = p / "tracks/track02.raw"
        track.write_bytes(b"x" * 2352)
        self.assertTrue(self.request("status")["extracted"])
        with self.assertRaisesRegex(ValueError, "hashes"):
            self.request("verify")
        self.assertEqual(track.read_bytes(), b"x" * 2352)
        track.write_bytes(b"x")
        with self.assertRaisesRegex(ValueError, "incomplete"):
            self.request("status")
        self.assertEqual(track.read_bytes(), b"x")

    def test_pack_reuse_and_reject_unexpected_manifest_path(self):
        p = self.make()
        (p / "textures-full").mkdir()
        manifest = p / "textures-full/manifest.tsv"
        manifest.write_text("file\nlocal.png\n")
        (manifest.parent / "local.png").write_bytes(b"x" * 41)
        setup._store(p, self.state, "dreamcast", setup.VERSION, {"full": "textures-full"})
        selected = asdict(replace(self.state, textures="full", wide=True, coach=True, players=4))
        with mock.patch.object(setup, "add_art", side_effect=AssertionError("pack already installed")):
            result = self.request("save", settings=selected)
        self.assertEqual(result["packs"], {"full": 1})
        self.assertEqual(self.request("verify")["settings"], selected)
        self.assertEqual((p / "saves/A1.bin").read_bytes(), b"local")
        self.assertEqual((p / "states/slot").read_bytes(), b"local")
        manifest.write_text("file\n../fake.png\n")
        with self.assertRaisesRegex(ValueError, "Unexpected"):
            self.request("verify")

    def test_rollback_preserves_original_files(self):
        p = self.make()
        old = {f: f.read_bytes() for f in p.iterdir() if f.is_file()}
        real = setup._write

        def fail(path, value):
            if path.name == setup.MANAGED:
                raise OSError("unavailable")
            real(path, value)

        with mock.patch.object(setup, "_write", side_effect=fail), self.assertRaises(OSError):
            setup.configure(p, replace(self.state, wide=True, coach=True))
        for f, original in old.items():
            self.assertEqual(f.read_bytes(), original)
        if not setup.pkg.WINDOWS:
            self.assertTrue((p / "play.sh").stat().st_mode & 0o100)


if __name__ == "__main__":
    unittest.main()
