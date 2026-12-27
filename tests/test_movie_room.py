"""Movie Room uses only the verified track and its own local viewer."""
import hashlib
from dataclasses import replace
from pathlib import Path
import sys
import tempfile
import unittest
from unittest import mock

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tools"))
import build_dc as bd
import disc_inputs
import movie_room as room
import setup_player as setup


class Movies(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.p = Path(temp.name).resolve()
        self.track = self.p / "tracks/track19.iso"
        self.track.parent.mkdir()
        self.track.write_bytes(b"test data, no movie")
        self.program = self.p / room.PROGRAM
        self.program.write_bytes(b"test viewer")
        for name in ("SDL3.dll", setup.pkg.player_binary_name(), setup.pkg.PLAYER_BINDINGS[1]):
            target = self.p / name
            target.parent.mkdir(exist_ok=True)
            target.write_bytes(b"test")
        (self.p / "disc.txt").write_text("tracks\n")
        self.cfg = setup.Settings()

    def register(self):
        setup._store(self.p, self.cfg, "dreamcast", setup.VERSION, viewer=bd.file_hash(self.program))

    def test_selection_and_backup_are_distinct(self):
        self.assertEqual(list(room.FILMS), ["logos", "credits", "english", "french", "german",
                                           "italian", "spanish", "backup"])
        start = 0
        for name, sector, size in sorted(room.FILMS.values(), key=lambda v: v[1]):
            self.assertGreaterEqual(sector * 2048, start)
            self.assertGreater(size, 0)
            start = sector * 2048 + size
        self.assertLessEqual(start, 538431488)
        for film in ("", "../backup", "english.exe", ["english"], None, 1):
            with self.assertRaisesRegex(ValueError, "Choose a film"):
                room.watch(self.p, film)

    def test_originals_required_and_provided_on_stdin(self):
        self.register()
        with mock.patch.object(room.subprocess, "run") as run:
            with self.assertRaisesRegex(ValueError, "movie track"):
                room.watch(self.p, "english")
            run.assert_not_called()
            before = {p: bd.file_hash(p) for p in self.p.rglob("*") if p.is_file()}
            seen = []

            def verify(args, **kw):
                self.assertTrue(kw["check"])
                self.assertEqual(args[0], str(self.program))
                self.assertEqual(kw["stdin"].read(), self.track.read_bytes())
                self.assertEqual(kw["cwd"], self.p)
                seen.append(args[1:])
            run.side_effect = verify
            with mock.patch.dict(disc_inputs.DATA_TRACK_SHA256, {"track19.iso": bd.file_hash(self.track)}):
                for key in room.FILMS:
                    room.watch(self.p, key)
            self.assertEqual(seen, [[str(sector * 2048), str(size), title]
                                    for title, sector, size in room.FILMS.values()])
            with mock.patch.dict(disc_inputs.DATA_TRACK_SHA256, {"track19.iso": bd.file_hash(self.track)}):
                meta, cfg = setup.load(self.p)
                for mode in ("hd", "hd-dc", "restored"):
                    with mock.patch.object(setup, "load", return_value=(meta, replace(cfg, sound=mode))):
                        room.watch(self.p, "backup")
                    self.assertEqual(seen[-1][-1], "--hd-sound")
                    self.assertEqual(seen[-1][:-1], seen[len(room.FILMS) - 1])
            self.assertEqual(before, {p: bd.file_hash(p) for p in self.p.rglob("*") if p.is_file()})

    def test_save_keeps_the_original_receipt(self):
        self.register()
        old = bd.file_hash(self.program)
        self.program.write_bytes(b"other")
        setup.configure(self.p, replace(self.cfg, scale=3))
        meta, _ = setup.load(self.p)
        self.assertEqual(old, meta["sha256"][room.PROGRAM])
        with self.assertRaisesRegex(ValueError, "changed"):
            room.check_program(self.p, meta)

    def test_extra_files_do_not_become_programs(self):
        setup._store(self.p, self.cfg, "dreamcast", setup.VERSION)
        setup.configure(self.p, replace(self.cfg, scale=3))
        self.assertNotIn(room.PROGRAM, setup.load(self.p)[0]["sha256"])
        with mock.patch.dict(disc_inputs.DATA_TRACK_SHA256, {"track19.iso": bd.file_hash(self.track)}), \
                mock.patch.object(room.subprocess, "run") as run, self.assertRaisesRegex(ValueError, "Windows Full"):
            room.watch(self.p, "backup")
        run.assert_not_called()

    def test_check_the_track_before_viewing(self):
        self.register()
        self.track.unlink()
        with mock.patch.object(room.subprocess, "run") as run, self.assertRaisesRegex(ValueError, "track19"):
            room.watch(self.p, "logos")
        run.assert_not_called()

    def test_viewer_links_the_film_reader_and_mpeg_decoder(self):
        # Exercise both compiler commands without requiring installed SDL headers.
        output = self.p / "new"
        output.mkdir()
        sdk = self.p / "tools"
        for sdl in (sdk, None):
            with self.subTest(sdl=sdl), mock.patch.object(room.subprocess, "run") as run:
                run.return_value.stdout = "-lSDL3"
                room.build(output, sdk, "cc", sdl)
                argv = run.call_args.args[0]
                for path in ("runtime/src/kr_film.c", "runtime/lib/kr_mpeg.c"):
                    self.assertIn(str(sdk / path), argv)
                self.assertIn(str(Path(room.__file__).with_suffix(".c")), argv)
                self.assertIn("-lSDL3", argv)
                self.assertTrue(run.call_args.kwargs["check"])

    def test_protect_an_existing_destination(self):
        before = hashlib.sha256(self.program.read_bytes()).hexdigest()
        with self.assertRaisesRegex(ValueError, "occupied"):
            room.build(self.p, self.p, "cc")
        self.assertEqual(bd.file_hash(self.program), before)


if __name__ == "__main__":
    unittest.main()
