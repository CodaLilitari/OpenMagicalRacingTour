"""What must hold for the repository itself: no game files, no dead links, patches that apply."""

import json
import re
import shutil
import subprocess
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
GAME_EXTENSIONS = {".bin", ".iso", ".cue", ".gdi", ".cdi", ".chd", ".img", ".raw", ".exe", ".dll", ".drv", ".dat",
                   ".drm", ".ddc", ".dfx", ".vrm", ".vdc", ".vd3", ".kat", ".snc", ".pkr", ".str", ".xa", ".sfd",
                   ".adx", ".wav", ".pvr", ".mlt", ".zip", ".7z"}
SCREENSHOTS = "docs/screenshots/"


def tracked():
    listed = subprocess.run(["git", "-C", str(ROOT), "ls-files", "-s"], capture_output=True, text=True, check=True)
    for line in listed.stdout.splitlines():
        mode, path = line.split()[0], line.split("\t", 1)[1]
        if mode != "160000":                    # not the submodule
            yield path


class Repository(unittest.TestCase):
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
            clone = Path(folder) / "toolkit"
            subprocess.run(["git", "clone", "--quiet", str(toolkit), str(clone)], check=True)
            for patch in sorted((ROOT / "patches/katana-recomp").glob("*.patch")):
                subprocess.run(["git", "-C", str(clone), "apply", "--index", str(patch)], check=True)
            shutil.rmtree(clone, ignore_errors=True)


if __name__ == "__main__":
    unittest.main()
