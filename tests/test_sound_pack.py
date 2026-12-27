"""Synthetic output, player settings and replacement-bank tests. No game files."""

from __future__ import annotations

from dataclasses import replace
import json
import math
from pathlib import Path
import sys
import tempfile
import unittest
from unittest import mock

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tools"))
import race_driver
import setup_player as setup
import sound_pack as audio


def samples(count, phase=0):
    return audio.array.array("h", (round(math.sin(.031 * (i + phase) ** 1.36) * 11000) for i in range(count)))


def synthetic():
    data = bytes([0x12, 0x08, 0xF0, 0x27] * 64)
    return audio.Clip("bell", audio.BANK, data, 4, 11025, False, audio.adpcm(data))


class Signal(unittest.TestCase):
    def test_low_nibble_first_and_pcm_endianness(self):
        self.assertEqual(list(audio.adpcm(b"\x81\x10")), [47, 32, 47, 94])
        raw = b"\x00\x80\xff\x7f\x34\x12"
        self.assertEqual(list(audio.pcm16(raw)), [-32768, 32767, 4660])
        self.assertEqual(audio.little(audio.pcm16(raw)), raw)

    def test_effect_match_requires_alignment_and_a_unique_take(self):
        x = samples(4096)
        leading = samples(28, 33)
        self.assertEqual(audio.pc_effect(x, [leading + x]), x)
        self.assertIsNone(audio.pc_effect(x, [x, leading + x]))
        self.assertIsNone(audio.pc_effect(x, [samples(4096, 4)]))
        self.assertIsNone(audio.pc_effect(x, [audio.affine(x, -1)]))
        self.assertIsNone(audio.pc_effect(x, [audio.affine(x, .5)]))
        self.assertIsNone(audio.pc_effect(x, [samples(5100)]))
        self.assertIsNone(audio.pc_effect(x, [audio.affine(x, 0)]))

    def test_adpcm_drift_and_alignment_padding_stay_out_of_the_clean_take(self):
        clean = samples(4092)
        clean[-5:] = audio.array.array("h", [0] * 5)
        drift = audio.array.array("h", (v + round(9400 * math.sin(i / 500))
                                        for i, v in enumerate(clean)))
        drift.extend([9000] * 4)
        take = audio.pc_effect(drift, [clean])
        self.assertEqual(len(take), len(drift))
        self.assertEqual(list(take[-4:]), [0] * 4)
        self.assertGreater(audio.correlation(clean, take[:-4])[0], .9999)
        self.assertIsNone(audio.pc_effect(drift, [samples(4092, 1)]))
        self.assertIsNone(audio.pc_effect(drift, [clean, clean]))
        filtered = audio.remove_drift(drift, 11025, False)
        self.assertLess(abs(sum(filtered) / len(filtered)), 512)
        self.assertEqual(filtered[-1], 0)
        self.assertEqual(len(filtered), len(drift))

    def test_english_voice_uses_only_matching_audio_and_keeps_the_tail(self):
        pc = samples(36000)
        x = audio.array.array("h", [0]) * (21000 + 44100)
        x[:21000:7] = pc[::12]
        y = audio.pc_voice(x, pc, 0)
        self.assertEqual(len(y), len(x)*12//7)
        self.assertEqual(y[:len(pc)], pc)
        self.assertEqual(max(y[len(pc):]), 0)
        self.assertIsNone(audio.pc_voice(x, pc, -300))

    def test_outlying_join_only_and_exact_period(self):
        x = samples(700, 1)
        x[0], x[-1] = 31000, -31000
        result = audio.seam(x, 11025)
        self.assertEqual(len(result), len(x))
        self.assertLess(abs(result[0] - result[-1]), 1000)
        self.assertEqual(x[32:-32], result[32:-32])
        self.assertEqual(x[0], 31000)
        self.assertEqual(audio.seam(result, 11025), result)


class Bank(unittest.TestCase):
    def setUp(self):
        t = tempfile.TemporaryDirectory()
        self.addCleanup(t.cleanup)
        self.root = Path(t.name).resolve()
        self.file = self.root / audio.NAME

    def test_pack_key_and_reject_corruption(self):
        clip = synthetic()
        result = audio.write_pack([clip], self.file)
        self.assertEqual(result["recordings"], 1)
        self.assertEqual(audio.verify(self.file), 1)
        raw = self.file.read_bytes()
        entry = audio.ENTRY.unpack_from(raw, audio.HEADER.size)
        self.assertEqual(entry, (0, 4, len(clip.encoded), clip.samples, 11025, 0, bytes.fromhex(clip.key)))
        with self.assertRaises(FileExistsError):
            audio.write_pack([clip], self.file)
        self.assertEqual(raw, self.file.read_bytes())
        for data in (b"", raw[1:], raw + b"x", raw[:-1] + bytes([raw[-1] ^ 255])):
            self.file.write_bytes(data)
            with self.assertRaises(ValueError):
                audio.verify(self.file)

    def test_reject_malformed_entry_even_with_recomputed_hash(self):
        audio.write_pack([synthetic()], self.file)
        payload = bytearray(self.file.read_bytes()[audio.HEADER.size:])
        for index, value in [(0, 3), (1, 13), (2, 0), (3, 1), (4, 3000), (5, 5)]:
            altered = payload.copy()
            audio.struct.pack_into("<I", altered, index * 4, value)
            self.file.write_bytes(audio.HEADER.pack(audio.MAGIC, 1, len(altered), audio.digest(altered)) + altered)
            with self.assertRaisesRegex(ValueError, "entry"):
                audio.verify(self.file)

    def test_refilled_streams_are_keyed_by_the_complete_page(self):
        x = samples(audio.PAGE + 500)
        raw = audio.little(x)
        c = audio.Clip("dialogue", audio.PCM, raw, 16, 22050, False, x, "pc")
        info = audio.write_pack([c], self.file)
        self.assertEqual(info["pc_lines"], 1)
        encoded = self.file.read_bytes()
        at = audio.HEADER.size + audio.ENTRY.size
        self.assertEqual(encoded[at:at+32], audio.digest(raw[:audio.PAGE]))
        self.assertEqual(encoded[at+32:at+64], audio.digest(raw[audio.PAGE:2*audio.PAGE]))
        self.assertEqual(encoded[at+64:], raw)

    def test_external_restoration_length_guard(self):
        with self.assertRaisesRegex(ValueError, "length mismatch"):
            audio.write_pack([synthetic()], self.file, restore=lambda _: b"short")
        self.assertFalse(self.file.exists())

    def player(self, version):
        for filename in ("disc.txt", setup.pkg.player_binary_name(), "SDL3.dll", setup.pkg.PLAYER_BINDINGS[1],
                         "saves/A1.bin", "states/quick.state"):
            f = self.root / filename
            f.parent.mkdir(exist_ok=True)
            f.write_bytes(b"preserved")
        setup._store(self.root, setup.Settings(), "dreamcast", version)

    def test_independent_toggle_and_reversible_settings(self):
        self.player(setup.VERSION)
        options = self.root / "options.txt"
        stock = options.read_bytes()
        audio.write_pack([synthetic()], self.file)
        for mode, name in (("hd", audio.NAME), ("hd", audio.PC_NAME), ("restored", audio.RESTORED)):
            if name != audio.NAME:
                audio.write_pack([synthetic()], self.root / name)
            for clear in (True, False):
                cfg = setup.Settings(clear_picture=clear, sound=mode)
                setup.configure(self.root, cfg)
                txt = options.read_text(encoding="utf8")
                self.assertEqual("--clear-picture" in txt, clear)
                self.assertIn(f"--sound-pack {name}", txt)
                self.assertEqual(setup.load(self.root)[1], cfg)
        setup.configure(self.root, setup.Settings())
        self.assertEqual(stock, options.read_bytes())
        for name in ("saves/A1.bin", "states/quick.state"):
            self.assertEqual((self.root / name).read_bytes(), b"preserved")

    def test_old_player_remains_usable_and_ignores_no_new_options_silently(self):
        self.player("v0.1.0")
        meta = self.root / setup.MANAGED
        info = json.loads(meta.read_text(encoding="utf8"))
        for k in ("clear_picture", "sound"):
            info["settings"].pop(k)
        meta.write_text(json.dumps(info), encoding="utf8")
        self.assertEqual(setup.load(self.root)[1], setup.Settings())
        before = (self.root / "options.txt").read_bytes()
        with self.assertRaisesRegex(ValueError, "new player"):
            setup.configure(self.root, setup.Settings(clear_picture=True))
        self.assertEqual((self.root / "options.txt").read_bytes(), before)

    def test_pc_import_can_add_only_audio_and_keep_both_profiles(self):
        disc = self.root / "my disc.gdi"
        disc.touch()
        windows = self.root / "UK Disc.ISO"
        windows.touch()
        self.player(setup.VERSION)
        (self.root / "disc.txt").write_text(str(disc), encoding="utf8")
        audio.write_pack([synthetic()], self.file)
        setup._store(self.root, setup.Settings(), "dreamcast", setup.VERSION)
        old = self.file.read_bytes()

        def make_bank(source, target, **kwargs):
            self.assertEqual(source, disc)
            self.assertEqual(kwargs["windows"], windows)
            return audio.write_pack([synthetic()], target)

        with mock.patch.object(setup.bd, "patched_toolkit", return_value=self.root), \
                mock.patch.object(audio, "build", side_effect=make_bank):
            self.assertEqual(setup.add_art(self.root, windows, setup.Settings(sound="hd")), 0)
            self.assertIn(audio.PC_NAME, (self.root / "options.txt").read_text("utf8"))
            with self.assertRaisesRegex(ValueError, "already available"):
                setup.add_art(self.root, windows, setup.Settings(sound="hd"))
        setup.configure(self.root, setup.Settings(sound="hd-dc"))
        self.assertIn(audio.NAME, (self.root / "options.txt").read_text("utf8"))
        self.assertEqual(old, self.file.read_bytes())
        self.assertEqual((self.root / "saves/A1.bin").read_bytes(), b"preserved")
        self.assertFalse((self.root / "textures-dreamcast").exists())

    def test_missing_or_altered_bank_does_not_replace_settings(self):
        self.player(setup.VERSION)
        original = (self.root / "options.txt").read_bytes()
        with self.assertRaisesRegex(ValueError, "restored"):
            setup.configure(self.root, setup.Settings(sound="restored"))
        self.assertEqual(original, (self.root / "options.txt").read_bytes())
        audio.write_pack([synthetic()], self.file)
        setup.configure(self.root, setup.Settings(sound="hd"))
        self.file.write_bytes(b"manual")
        with self.assertRaisesRegex(ValueError, "changed"):
            setup.load(self.root)

    def test_local_meters_are_optional_and_expose_only_numbers(self):
        import mrt_mcp
        factory = mock.MagicMock()
        meters = dict(hz=48000, frames=800, active=601, clipped=0, peak=12345, bank_starts=3, stream_pages=2)
        state = dict(frame=2, sound=meters)
        driver = object.__new__(race_driver.Driver)
        driver.args = []
        driver._ask = mock.Mock(return_value=state)
        with self.assertRaisesRegex(ValueError, "offline sound"):
            driver.sound()
        self.assertNotIn("race_audio", mrt_mcp.Bridge(factory).tools)
        live = mrt_mcp.Bridge(factory, sound_check=True)
        self.addCleanup(live.close)
        self.assertNotIn("race_screen", live.tools)
        driver.args = ["--sound-check"]
        factory.return_value.__enter__.return_value = driver
        self.assertEqual(json.loads(live.call("race_audio", {})["content"][0]["text"]), state)
        driver._ask.assert_called_once_with("sound")
        meters["path"] = "anything"
        with self.assertRaisesRegex(ValueError, "Malformed"):
            driver.sound()
        with self.assertRaisesRegex(ValueError, "argument"):
            live.call("race_audio", {"file": "anything"})

    def test_offline_driver_has_no_audio_or_final_pass_by_default(self):
        exe, disc = self.root / "player", self.root / "test.gdi"
        exe.touch()
        disc.touch()
        self.file.touch()
        args = race_driver.launch_args(exe, disc)
        self.assertFalse({"--hd-sound", "--clear-picture", "--sound-check"}.intersection(args))
        args = race_driver.launch_args(exe, disc, clear_picture=True, sound_pack=self.file)
        for flag in ("--clear-picture", "--sound-check", "--hd-sound", "--sound-pack"):
            self.assertIn(flag, args)
        with self.assertRaises(ValueError):
            race_driver.launch_args(exe, disc, sound_pack=disc)


if __name__ == "__main__":
    unittest.main()
