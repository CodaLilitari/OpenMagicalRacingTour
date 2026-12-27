"""Use invented version numbers and in-memory release bundles. No network."""
import io
import json
from pathlib import Path
import shutil
import stat
import sys
import tempfile
import unittest
from unittest import mock
import zipfile

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tools"))
import updates as u


class Updates(unittest.TestCase):
    OLD = "v1.9.12"
    NEW = "v1.10.0"

    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.base = Path(tmp.name).resolve()
        self.old = self.base / "My setup"
        self.old.mkdir()
        self.saved = self.old / "saves" / "card"
        self.saved.parent.mkdir()
        self.saved.write_bytes(b"personal save")
        self.fetch = mock.patch.object(u, "fetch", side_effect=self.respond).start()
        self.addCleanup(mock.patch.stopall)
        self.bundle()

    def bundle(self, full=False, *, extra=None, missing=None):
        files = ["omrt-source.json", "Setup.pyw", "tools/setup_player.py", "tools/desktop.py"]
        if full:
            files.extend(["Setup.exe", "windows-x64.zip", "python/python.exe"])
            for f in ("Setup.exe", "windows-x64.zip"):
                (self.old / f).write_bytes(b"old")
        self.app = u.Updater(self.old, self.OLD)
        self.assertEqual(self.app.full, full)
        self.top = u.folder_name(self.NEW, full)
        data = io.BytesIO()
        with zipfile.ZipFile(data, "w") as z:
            for f in files:
                if f != missing:
                    z.writestr(self.top + "/" + f, b"new")
            if extra is not None:
                z.writestr(extra, b"extra")
        self.payload = data.getvalue()
        if isinstance(extra, str) and "\\" in extra:
            # Windows normalizes separators while writing. Test the wire spelling.
            self.payload = self.payload.replace(extra.replace("\\", "/").encode(), extra.encode())
        self.asset = dict(name=u.archive_name(self.NEW, full), state="uploaded",
                          browser_download_url=u.download_url(self.NEW, full), size=len(self.payload),
                          digest="sha256:" + u.hashlib.sha256(self.payload).hexdigest())
        self.release = dict(tag_name=self.NEW, draft=False, prerelease=False, assets=[self.asset])

    def respond(self, url):
        if url == u.LATEST:
            return io.BytesIO(json.dumps(self.release).encode())
        self.assertEqual(url, self.asset["browser_download_url"])
        return io.BytesIO(self.payload)

    def tearDown(self):
        self.assertEqual(self.saved.read_bytes(), b"personal save")
        self.assertFalse(list(self.base.glob(".omrt-update-*")))

    def test_default_off_and_explicit_off_do_not_connect(self):
        self.assertFalse(self.app.run("update-start")["tag"])
        self.assertFalse(self.app.prefs.exists())
        self.app.run("update-mode", mode="off")
        self.assertFalse(u.Updater(self.old, self.OLD).run("update-start")["tag"])
        self.fetch.assert_not_called()
        with self.assertRaises(ValueError):
            self.app.run("update-mode", mode="other")

    def test_check_only_and_manual_download(self):
        self.app.run("update-mode", mode="check")
        offer = u.Updater(self.old, self.OLD).run("update-start")
        self.assertEqual(offer["tag"], self.NEW)
        self.assertFalse(offer["ready"])
        self.assertFalse((self.base / self.top).exists())
        self.fetch.assert_called_once_with(u.LATEST)
        with self.assertRaisesRegex(ValueError, "different build"):
            self.app.run("update-stage", tag=self.NEW, digest="0" * 64)
        self.assertFalse((self.base / self.top).exists())
        ready = self.app.run("update-stage", tag=self.NEW, digest=offer["digest"])
        self.assertTrue(ready["ready"])
        self.assertEqual(ready["path"], "")
        self.assertTrue((self.base / self.top / "Setup.pyw").is_file())

    def test_automatic_download_requires_user_to_open_and_rechecks_tree(self):
        self.bundle(True)
        self.app.run("update-mode", mode="stage")
        result = self.app.run("update-start")
        self.assertTrue(result["ready"])
        self.assertEqual(result["path"], "")
        dest = self.base / self.top
        self.assertEqual((dest / "Setup.exe").read_bytes(), b"new")
        self.assertEqual((self.old / "Setup.exe").read_bytes(), b"old")
        self.assertEqual(self.fetch.call_count, 2)
        self.assertTrue(self.app.run("update-start")["ready"])
        self.assertEqual(self.fetch.call_count, 3)
        choice = dict(tag=self.NEW, digest=result["digest"])
        self.fetch.reset_mock()
        (dest / "omrt-last-player.json").write_text("{}")
        self.assertEqual(self.app.run("update-open", **choice)["path"], str(dest))
        (dest / "Setup.exe").write_bytes(b"modified")
        with self.assertRaisesRegex(ValueError, "changed"):
            self.app.run("update-open", **choice)
        self.fetch.assert_not_called()
        with self.assertRaisesRegex(ValueError, "exists"):
            self.app.run("update-start")
        self.assertEqual((dest / "Setup.exe").read_bytes(), b"modified")

    def test_never_replace_existing_directory(self):
        dest = self.base / self.top
        dest.mkdir()
        self.app.run("update-mode", mode="stage")
        with self.assertRaisesRegex(ValueError, "exists"):
            self.app.run("update-start")
        self.assertEqual(list(dest.iterdir()), [])
        self.fetch.assert_called_once_with(u.LATEST)

    def test_no_downgrade_or_preview(self):
        for values in (dict(draft=True), dict(prerelease=True), dict(tag_name=self.OLD),
                       dict(tag_name="v1.8.98")):
            with mock.patch.dict(self.release, values):
                self.assertEqual(self.app.run("update-check")["tag"], "")
        for tag in ("v01.2.3", "v1.2", "1.2.3", "v1.2.3-rc", "v1.2.3\n"):
            with self.assertRaises(ValueError):
                u.version(tag)
        self.assertGreater(u.version(self.NEW), u.version(self.OLD))

    def test_metadata_and_download_fail_closed(self):
        for values in (dict(size=True), dict(size=0), dict(size=u.LIMIT + 1), dict(digest=None),
                       dict(browser_download_url="https://github.com/other"), dict(name="foo.zip"),
                       dict(state="unfinished")):
            with mock.patch.dict(self.asset, values), self.assertRaises(ValueError):
                self.app.run("update-check")
        with mock.patch.dict(self.release, assets=[self.asset] * 2), self.assertRaises(ValueError):
            self.app.run("update-check")
        self.app.run("update-mode", mode="stage")
        original = self.payload
        for changed in (original + b"x", original[:-1], b"x" + original[1:]):
            self.payload = changed
            with self.assertRaises(ValueError):
                self.app.run("update-start")
            self.assertFalse((self.base / self.top).exists())
        self.assertFalse(self.app.proof.exists())

    def test_update_urls_and_archive_layout(self):
        for url in ("http://github.com/path", "https://github.com.localhost/", "https://example.org",
                    "https://user@api.github.com/path", "file:///file.zip"):
            with self.assertRaises(ValueError):
                u.trusted(url)
        self.app.run("update-mode", mode="stage")
        link = zipfile.ZipInfo(self.top + "/link")
        link.external_attr = (stat.S_IFLNK | 0o777) << 16
        for extra in (link, "/absolute", "elsewhere/file", self.top + "/SETUP.PYW",
                      self.top + "/bad.", self.top + "/con.txt", self.top + "/../escape",
                      self.top + "/x:y", self.top + "/sub\\dir", self.top + "/./dir"):
            self.bundle(extra=extra)
            with self.subTest(extra=extra), self.assertRaises(ValueError):
                self.app.run("update-start")
            self.assertFalse((self.base / self.top).exists())
        self.bundle(missing="tools/desktop.py")
        with self.assertRaisesRegex(ValueError, "Incomplete"):
            self.app.run("update-start")

    def test_disk_space_preflight_and_preserve_settings(self):
        self.app.run("update-mode", mode="stage")
        with mock.patch.object(shutil, "disk_usage", return_value=mock.Mock(free=0)):
            with self.assertRaisesRegex(ValueError, "space"):
                self.app.run("update-start")
        self.fetch.assert_called_once_with(u.LATEST)
        self.app.prefs.write_bytes(b'{"schema": 1, "other": true}')
        with self.assertRaises(ValueError):
            self.app.run("update-mode", mode="off")
        self.assertEqual(self.app.prefs.read_bytes(), b'{"schema": 1, "other": true}')

    def test_checkout_keeps_state_outside_source(self):
        (self.old / ".git").mkdir()
        app = u.Updater(self.old, self.OLD)
        app.run("update-mode", mode="check")
        self.assertEqual(app.prefs.parent, self.base)
        self.assertEqual(app.proof.parent, self.base)
        self.assertFalse((self.old / "omrt-updates.json").exists())


if __name__ == "__main__":
    unittest.main()
