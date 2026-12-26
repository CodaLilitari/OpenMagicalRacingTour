"""Unit tests for the Android (arm64-v8a) template and tools/package_android.py."""

from __future__ import annotations

from pathlib import Path
import sys
import tempfile
import unittest
from unittest.mock import patch
import xml.etree.ElementTree as ET

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tools"))
import package_android  # noqa: E402
import package_player  # noqa: E402


class AndroidTemplateTests(unittest.TestCase):
    def test_manifest_settings(self):
        manifest = ROOT / "android/AndroidManifest.xml"
        self.assertTrue(manifest.is_file())
        tree = ET.parse(manifest)
        root = tree.getroot()
        ns = "{http://schemas.android.com/apk/res/android}"
        self.assertEqual(root.attrib.get("package"), package_android.APP_ID)

        uses_sdk = root.find("uses-sdk")
        self.assertIsNotNone(uses_sdk)
        self.assertEqual(uses_sdk.attrib.get(f"{ns}minSdkVersion"), "26")
        self.assertEqual(uses_sdk.attrib.get(f"{ns}targetSdkVersion"), "34")

        gles = [f for f in root.findall("uses-feature") if f.attrib.get(f"{ns}glEsVersion") == "0x00030000"]
        self.assertEqual(len(gles), 1)
        self.assertEqual(gles[0].attrib.get(f"{ns}required"), "true")

        app = root.find("application")
        self.assertIsNotNone(app)
        self.assertEqual(app.attrib.get(f"{ns}isGame"), "true")
        self.assertEqual(app.attrib.get(f"{ns}extractNativeLibs"), "true")

        act = app.find("activity")
        self.assertIsNotNone(act)
        self.assertEqual(act.attrib.get(f"{ns}name"), ".OpenMagicalRacingTourActivity")
        self.assertEqual(act.attrib.get(f"{ns}screenOrientation"), "sensorLandscape")
        self.assertEqual(act.attrib.get(f"{ns}exported"), "true")

    def test_styles_cutout_mode(self):
        styles = (ROOT / "android/res/values/styles.xml").read_text(encoding="utf-8")
        self.assertIn("windowLayoutInDisplayCutoutMode", styles)
        self.assertIn("shortEdges", styles)

    def test_launcher_activity_hooks(self):
        java = (
            ROOT / "android/src/io/github/codalilitari/openmagicalracingtour/OpenMagicalRacingTourActivity.java"
        ).read_text(encoding="utf-8")
        self.assertIn("extends SDLActivity", java)
        self.assertIn('"SDL3"', java)
        self.assertIn('"main"', java)
        self.assertIn("takePersistableUriPermission", java)
        self.assertIn("FLAG_KEEP_SCREEN_ON", java)
        self.assertIn("BEHAVIOR_SHOW_TRANSIENT_BARS_BY_SWIPE", java)

    def test_launcher_icon_is_vector_xml(self):
        icon = ROOT / "android/res/drawable/ic_launcher.xml"
        self.assertTrue(icon.is_file())
        root = ET.parse(icon).getroot()
        self.assertEqual(root.tag, "vector")


class PackageAndroidHelpersTests(unittest.TestCase):
    def test_refuses_output_inside_git_checkout(self):
        with tempfile.TemporaryDirectory() as folder:
            checkout = Path(folder)
            (checkout / ".git").mkdir()
            target = checkout / "tmp-android-out"
            with self.assertRaisesRegex(package_player.PackageError, "Git checkout"):
                package_player.outside_checkouts(target)
            self.assertFalse(target.exists())

    def test_version_key_sorting(self):
        names = ["26.0.10792818", "27.3.13750724", "27.1.12297006", "25.2.9519653"]
        self.assertEqual(max(names, key=package_android._version_key), "27.3.13750724")

    def test_c_string_escaping(self):
        self.assertEqual(package_android.c_string('Open"MRT'), '"Open\\042MRT"')

    def test_format_android_readme(self):
        text = package_android.format_android_readme(
            apk_name=package_android.APK_FILENAME, scale=2, wide=True
        )
        self.assertIn("1708 x 960 (16:9 widescreen)", text)
        self.assertIn("OpenGL ES 3.0", text)
        self.assertIn(package_android.APP_ID, text)
        self.assertIn("--make-chd", text)
        self.assertIn("225 sectors", text)
        self.assertNotIn("chdman createcd", text)

    def test_make_chd_isolates_runs_and_track_names(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            work, out = root / "work", root / "copy.chd"
            sources = {}
            observations = []
            stage_dirs = []

            def convert(cmd):
                src = Path(cmd[cmd.index("-i") + 1])
                if cmd[1] == "verify":
                    self.assertEqual(src.read_bytes(), b"checked")
                    return
                stage_dirs.append(src.parent)
                rows = [row.split() for row in src.read_text().splitlines()[1:]]
                self.assertEqual(len(set(row[4] for row in rows)), len(rows))
                self.assertTrue(all(row[5] == "0" for row in rows))
                observations.append([(src.parent / row[4]).read_bytes() for row in rows])
                Path(cmd[cmd.index("-o") + 1]).write_bytes(b"checked")

            with patch.object(package_android.shutil, "which", return_value="chdman"), \
                    patch.object(package_android, "_run", side_effect=convert):
                for name, offset in [("one", 0), ("two", 0), ("three", 2)]:
                    base = root / name
                    (base / "alt").mkdir(parents=True)
                    for sub, prefix in [(".", b"A"), ("alt", b"B")]:
                        p = base / sub / "track one.bin"
                        sources[p] = prefix + b"-" + name.encode()
                        p.write_bytes(sources[p])
                    gdi = base / "disc.gdi"
                    gdi.write_text(f'2\n1 0 4 2352 "track one.bin" {offset}\n'
                                   '2 150 0 2352 "alt/track one.bin" 0\n')
                    self.assertEqual(package_android.build_chd_from_gdi(gdi, out, work), out)
                    self.assertTrue(all(src.read_bytes() == data for src, data in sources.items()))
            self.assertEqual(observations, [[b"A-one", b"B-one"], [b"A-two", b"B-two"], [b"three", b"B-three"]])
            self.assertEqual(len(set(stage_dirs)), 3)
            self.assertTrue(all(not p.exists() for p in stage_dirs))

    def test_verified_container_with_the_wrong_boot_preserves_the_previous_image(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            track, gdi, out = root / "track.bin", root / "game.gdi", root / "good.chd"
            track.write_bytes(b"original")
            gdi.write_text("1\n1 0 4 2352 track.bin 0\n")
            out.write_bytes(b"previous")

            def chdman(cmd):
                if cmd[1] == "createcd":
                    self.assertEqual(cmd[cmd.index("-np") + 1], "1")
                    Path(cmd[cmd.index("-o") + 1]).write_bytes(b"new")
                else:
                    self.assertEqual(cmd[1], "verify")

            with patch.object(package_android.shutil, "which", return_value="chdman"), \
                    patch.object(package_android, "_run", side_effect=chdman) as run, \
                    patch.object(package_android.build_dc, "verified_boot", side_effect=ValueError("wrong boot")) as boot:
                with self.assertRaisesRegex(ValueError, "wrong boot"):
                    package_android.build_chd_from_gdi(gdi, out, root, tools=root / "tools")
                self.assertEqual(run.call_count, 2)
                boot.assert_called_once()
            self.assertEqual(track.read_bytes(), b"original")
            self.assertEqual(out.read_bytes(), b"previous")
            self.assertEqual({p.name for p in root.iterdir()}, {"game.gdi", "track.bin", "good.chd"})

    def test_chd_input_guards_and_failed_verify_preserve_files(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            track, gdi, out = root / "track.bin", root / "disc.gdi", root / "good.chd"
            track.write_bytes(b"original")
            out.write_bytes(b"good")
            with patch.object(package_android.shutil, "which", return_value="chdman"), \
                    patch.object(package_android, "_run") as run:
                for offset, dest in [(0, track), (0, gdi), (-1, out), (8, out), (9, out)]:
                    gdi.write_text(f"1\n1 0 4 2352 track.bin {offset}\n")
                    with self.assertRaises(package_android.AndroidPackageError):
                        package_android.build_chd_from_gdi(gdi, dest, root)
                run.assert_not_called()
                gdi.write_text("1\n1 0 4 2352 track.bin 0\n")

                def fail_verify(cmd):
                    if cmd[1] == "verify":
                        raise package_android.AndroidPackageError("verification failed")
                    Path(cmd[cmd.index("-o") + 1]).write_bytes(b"bad")

                run.side_effect = fail_verify
                with patch.object(Path, "symlink_to", side_effect=OSError), \
                        self.assertRaisesRegex(package_android.AndroidPackageError, "verification failed"):
                    package_android.build_chd_from_gdi(gdi, out, root)
            self.assertEqual(track.read_bytes(), b"original")
            self.assertEqual(out.read_bytes(), b"good")

    def test_ndk_override_and_missing_directory(self):
        # Hosted runners can supply a working NDK even with an empty SDK tree.
        variables = ("ANDROID_NDK_HOME", "ANDROID_NDK_ROOT", "NDK_HOME")
        with tempfile.TemporaryDirectory() as tmp, patch.object(package_android, "os") as environment:
            empty = Path(tmp) / "no-sdk"
            empty.mkdir()
            ndk = Path(tmp) / "test-ndk"
            marker = ndk / "build/cmake/android.toolchain.cmake"
            marker.parent.mkdir(parents=True)
            marker.touch()
            for key in variables:
                with self.subTest(variable=key):
                    environment.environ = {key: str(ndk)}
                    self.assertEqual(package_android.find_android_ndk(empty), ndk.resolve())
            environment.environ = {}
            with self.assertRaisesRegex(package_android.AndroidPackageError, "Android NDK not found") as error:
                package_android.find_android_ndk(empty)
            self.assertIn("sdkmanager", str(error.exception))


if __name__ == "__main__":
    unittest.main()
