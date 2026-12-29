"""What must hold for the repository itself: no game files, no dead links, patches that apply."""

from functools import lru_cache
import json
import os
import re
import shutil
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tools"))
import build_dc  # noqa: E402

GAME_EXTENSIONS = {".bin", ".iso", ".cue", ".gdi", ".cdi", ".chd", ".img", ".raw", ".exe", ".dll", ".drv", ".dat",
                   ".drm", ".ddc", ".dfx", ".vrm", ".vdc", ".vd3", ".kat", ".snc", ".pkr", ".str", ".xa", ".sfd", ".bak", ".rpl",
                   ".adx", ".wav", ".pvr", ".mlt", ".zip", ".7z", ".omra", ".s16", ".npz", ".pcm", ".sd3", ".pth"}
SCREENSHOTS = "docs/screenshots/"


@lru_cache(maxsize=1)
def tracked():
    if (ROOT / "omrt-source.json").is_file() and not (ROOT / ".git").exists():
        # The release manifest covers the project files in the source bundle. The
        # embedded interpreter and offline tool archive in Windows Full are separate.
        files = json.loads((ROOT / "omrt-source.json").read_text(encoding="utf-8"))["project_files"]
        for path, digest in files.items():
            file = ROOT / path
            if (file.is_symlink() or not file.resolve().is_relative_to(ROOT)
                    or build_dc.file_hash(file) != digest):
                raise AssertionError(path)
        return tuple(files)
    listed = subprocess.run(["git", "-C", str(ROOT), "ls-files", "-s"], capture_output=True, text=True, check=True, timeout=30)
    names = []
    for line in listed.stdout.splitlines():
        mode, path = line.split()[0], line.split("\t", 1)[1]
        if mode != "160000":                    # not the submodule
            names.append(path)
    return tuple(names)


class Repository(unittest.TestCase):
    def test_tracker_matches_the_input(self):
        import json
        raw = (ROOT / ".recomp.json").read_bytes()
        self.assertLess(len(raw), 8192)
        manifest = json.loads(raw.decode("utf-8"))
        self.assertEqual(manifest["$schema"], "https://recomp.fyi/schema/v1.json")
        self.assertEqual(manifest["wikidata"], "Q7963953")
        self.assertEqual(manifest["system"], "Dreamcast")
        self.assertEqual(manifest["toolchain"], "katana-recomp")
        self.assertIn("Windows", manifest["targets"])
        self.assertEqual(manifest["type"], ["recomp"])
        self.assertEqual(manifest["targets"], ["Windows", "Linux"])
        disc = json.loads((ROOT / "data/known-files.json").read_text(encoding="utf-8"))["builds"][0]
        self.assertEqual(manifest["original"]["serial"], disc["ipbin"]["product_number"])
        self.assertEqual(manifest["original"]["revision"], disc["ipbin"]["product_version"])
        self.assertEqual(manifest["optional"][0]["system"], "PC (Windows)")

    def test_tracker_fits_the_board_and_links_to_current_guides(self):
        # The board's reader limits are stricter than the v1 JSON Schema.
        manifest = json.loads((ROOT / ".recomp.json").read_text(encoding="utf-8"))
        self.assertLessEqual(len(manifest["approach"]), 200)
        self.assertLessEqual(len(manifest["notes"]), 600)
        self.assertLessEqual(len(manifest["links"]), 6)
        prefix = "https://github.com/CodaLilitari/OpenMagicalRacingTour/blob/main/"
        paths = set(tracked())
        for link in manifest["links"]:
            with self.subTest(link=link):
                self.assertLessEqual(len(link["label"]), 32)
                self.assertTrue(link["url"].startswith("https://"))
                if link["url"].startswith(prefix):
                    self.assertIn(link["url"][len(prefix):].split("#")[0], paths)

    def test_no_game_files(self):
        for path in tracked():
            with self.subTest(path=path):
                self.assertNotIn(Path(path).suffix.lower(), GAME_EXTENSIONS)
                if not path.startswith(SCREENSHOTS):
                    data = (ROOT / path).read_bytes()
                    self.assertLess(len(data), 300_000)
                    self.assertNotIn(b"\0", data, "a binary file outside docs/screenshots")

    def test_links_lead_somewhere(self):
        for path in tracked():
            if not path.endswith(".md"):
                continue
            text = (ROOT / path).read_text(encoding="utf-8")
            for target in re.findall(r"\]\(([^)\s]+)\)", text):
                if "://" in target or target.startswith("#"):
                    continue
                with self.subTest(page=path, link=target):
                    self.assertTrue((ROOT / path).parent.joinpath(target.split("#")[0]).exists())

    def test_known_files_are_complete(self):
        builds = json.loads((ROOT / "data/known-files.json").read_text(encoding="utf-8"))["builds"]
        self.assertEqual([build["id"] for build in builds], ["dreamcast-us", "playstation-us", "windows-uk"])
        for build in builds:
            for item in [build["boot_file"], *build["files"]]:
                self.assertRegex(item["sha256"], "^[0-9a-f]{64}$")

    def test_symbol_table_hashes_match_known_boot_files(self):
        builds = json.loads((ROOT / "data/known-files.json").read_text(encoding="utf-8"))["builds"]
        known_boots = {build["boot_file"]["sha256"].lower() for build in builds}
        for path in tracked():
            if not (path.startswith("symbols/") and path.endswith(".csv")):
                continue
            with self.subTest(path=path):
                hashes = []
                for line in (ROOT / path).read_text(encoding="utf-8").splitlines():
                    if not line.startswith("#"):
                        break
                    hashes.extend(m.lower() for m in re.findall(r"(?i)sha-?256\s*[:=]\s*([0-9a-f]{64})", line))
                self.assertTrue(hashes, f"{path}: missing '# SHA-256:' header comment")
                for digest in hashes:
                    self.assertIn(digest, known_boots, f"{path}: SHA-256 {digest} does not match any boot_file in data/known-files.json")

    def test_toolkit_patches_apply(self):
        toolkit = ROOT / "katana-recomp"
        if not (toolkit / "tools").is_dir():
            self.skipTest("the katana-recomp submodule is not checked out")
        with tempfile.TemporaryDirectory() as folder:
            clone = build_dc.patched_toolkit(Path(folder))
            self.assertEqual(build_dc.patched_toolkit(Path(folder)), clone)
            cc = shutil.which(os.environ.get("CC", "clang" if os.name == "nt" else "cc"))
            if cc:
                play = clone / "runtime/play"
                exe = Path(folder) / ("touch.exe" if os.name == "nt" else "touch")
                subprocess.run([cc, "-std=c11", "-O1", "-I", play, "-I", play.parent / "include",
                                "-I", play.parent, ROOT / "tests/touch_controls.c",
                                *([] if os.name == "nt" else ["-lm"]), "-o", exe], cwd=folder,
                               check=True, timeout=90)
                subprocess.run([exe], cwd=folder, check=True, timeout=10)
                coach = Path(folder) / ("coach.exe" if os.name == "nt" else "coach")
                subprocess.run([cc, "-std=c11", "-O1", "-I", play.parent / "include",
                                "-I", play.parent, ROOT / "tests/coach.c", "-o", coach], cwd=folder,
                               check=True, timeout=90)
                subprocess.run([coach], cwd=folder, check=True, timeout=10,
                               env=dict(os.environ, OMRT_COACH="1"))
                refill = Path(folder) / ("refill.exe" if os.name == "nt" else "refill")
                sound = clone / "runtime/src"
                subprocess.run([cc, "-std=c11", "-O1", "-I", play.parent / "include",
                                ROOT / "tests/stream_refill.c", sound / "kr_voice.c", sound / "kr_mixer.c",
                                *([] if os.name == "nt" else ["-lm"]), "-o", refill],
                               cwd=folder, check=True, timeout=90)
                subprocess.run([refill], cwd=folder, check=True, timeout=10)
            if clone == toolkit:
                # A release supplies a prepatched, read-only toolkit with verified file hashes.
                self.assertIsNotNone(build_dc.bundled_toolkit())
                return
            edited = clone / "tools" / "play.py"
            with edited.open("a", encoding="utf-8") as f:
                f.write("\n# local change\n")
            with self.assertRaisesRegex(ValueError, "stale"):
                build_dc.patched_toolkit(Path(folder))
            self.assertTrue(edited.read_text(encoding="utf-8").endswith("# local change\n"))


if __name__ == "__main__":
    unittest.main()
