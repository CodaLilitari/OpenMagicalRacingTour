"""Unit tests for the Android (arm64-v8a) template and tools/package_android.py."""

from __future__ import annotations

import os
from pathlib import Path
import sys
import tempfile
import unittest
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
        with self.assertRaises(package_player.PackageError):
            package_player.outside_checkouts(ROOT / "tmp-android-out")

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
        self.assertIn("chdman createcd", text)

    def test_missing_sdk_raises_actionable_error(self):
        with tempfile.TemporaryDirectory() as tmp:
            empty = Path(tmp) / "no-sdk"
            empty.mkdir()
            old_sdk = os.environ.pop("ANDROID_SDK_ROOT", None)
            old_home = os.environ.pop("ANDROID_HOME", None)
            try:
                with self.assertRaises(package_android.AndroidPackageError):
                    package_android.find_android_ndk(empty)
            finally:
                if old_sdk is not None:
                    os.environ["ANDROID_SDK_ROOT"] = old_sdk
                if old_home is not None:
                    os.environ["ANDROID_HOME"] = old_home


if __name__ == "__main__":
    unittest.main()
