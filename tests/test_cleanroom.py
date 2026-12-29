"""The new camera code on made-up levels, and the promises about how it came about that a program can check."""
from __future__ import annotations

import os
from pathlib import Path
import re
import shutil
import subprocess
import sys
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tools"))
import build_dc  # noqa: E402

CLEAN_ROOM = ROOT / "cleanroom"


class CleanRoom(unittest.TestCase):
    def test_sight_does_what_its_description_says(self):
        cc = shutil.which(os.environ.get("CC", "clang" if os.name == "nt" else "cc"))
        if not cc:
            self.skipTest("needs a C compiler")
        if not (ROOT / "katana-recomp/runtime").is_dir():
            self.skipTest("the katana-recomp submodule is not checked out")
        with tempfile.TemporaryDirectory() as folder:
            exe = Path(folder) / ("sight.exe" if os.name == "nt" else "sight")
            subprocess.run([cc, "-std=c11", "-O1", "-Wall", "-Wextra", "-Werror", "-D_DEFAULT_SOURCE",
                            "-D_CRT_SECURE_NO_WARNINGS", "-fno-strict-aliasing",
                            "-I", ROOT / "katana-recomp/runtime/include", "-I", CLEAN_ROOM,
                            ROOT / "tests/sight.c", CLEAN_ROOM / "sight.c",
                            *([] if os.name == "nt" else ["-lm"]), "-o", exe], cwd=folder, check=True, timeout=120)
            done = subprocess.run([exe], cwd=folder, capture_output=True, text=True, timeout=120)
            self.assertEqual(done.returncode, 0, done.stdout + done.stderr)

    def test_when_the_wider_sight_is_on(self):
        cc = shutil.which(os.environ.get("CC", "clang" if os.name == "nt" else "cc"))
        if not cc:
            self.skipTest("needs a C compiler")
        if not (ROOT / "katana-recomp/runtime").is_dir():
            self.skipTest("the katana-recomp submodule is not checked out")
        cases = [  # player, picture's margin, classic, online, what everybody offers, OMRT_SIGHT -> margin, own offer
            ((1, 107, 0, 0, 0, ""), (107, 1)),              # 16:9
            ((1, 0, 0, 0, 0, ""), (0, 0)),                  # 4:3
            ((1, 107, 1, 0, 0, ""), (0, 0)),                # classic mode
            ((1, 107, 0, 0, 0, "original"), (0, 0)),        # a recording
            ((1, 107, 0, 1, 1, ""), (107, 1)),              # online, everybody shows 16:9
            ((1, 107, 0, 1, 0, ""), (0, 1)),                # online, somebody does not
            ((1, 0, 0, 1, 1, ""), (0, 0)),
            ((0, 107, 1, 0, 0, ""), (107, 1)),              # headless, which always says classic
        ]
        with tempfile.TemporaryDirectory() as folder:
            exe = Path(folder) / ("margin.exe" if os.name == "nt" else "margin")
            subprocess.run([cc, "-std=c11", "-Wall", "-Wextra", "-Werror", "-D_CRT_SECURE_NO_WARNINGS",
                            "-I", ROOT / "katana-recomp/runtime/include", ROOT / "tests/sight_margin.c",
                            "-o", exe], cwd=folder, check=True, timeout=120)
            for (*numbers, setting), expected in cases:
                with self.subTest(case=(*numbers, setting)):
                    done = subprocess.run([exe, *map(str, numbers)], cwd=folder, capture_output=True, text=True,
                                          timeout=30, env={**os.environ, "OMRT_SIGHT": setting}, check=True)
                    self.assertEqual(tuple(map(int, done.stdout.split())), (*expected, 12 if expected[0] else 0))

    def test_every_mask_of_the_drawing_routines_is_read_from_memory(self):
        host = (ROOT / build_dc.CLEAN_ROOM_HOST).read_text(encoding="utf-8")
        masks = re.findall(r"0x(8c[0-9a-f]{6})u", host[host.index("masks[] = {"):].split("}")[0])
        rows = (ROOT / build_dc.WIDE_LIMITS).read_text(encoding="utf-8").split()[1:]
        self.assertEqual([f"{address},(constant)" for address in masks], rows)
        self.assertEqual(len(rows), 13)

    def test_table_lists_every_routine(self):
        written = re.findall(r"^PORT\(([0-9a-f]{8})\)", (CLEAN_ROOM / "sight.c").read_text(encoding="utf-8"), re.M)
        rows = (ROOT / build_dc.CLEAN_ROOM_TABLE).read_text(encoding="utf-8").split()[1:]
        self.assertEqual(sorted(f"{a},port_{a}" for a in written), rows)
        self.assertEqual(len(rows), 10)

    def test_every_source_has_its_description(self):
        for source in CLEAN_ROOM.glob("*.c"):
            if source.name != "revision.c":
                with self.subTest(source=source.name):
                    self.assertTrue(source.with_suffix(".md").is_file())


if __name__ == "__main__":
    unittest.main()
