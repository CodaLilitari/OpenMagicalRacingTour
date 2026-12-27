"""Optional numerical checks. Only synthetic signals enter these tests."""
from pathlib import Path
import sys
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tools"))
import sound_pack as bank

try:
    import numpy as np
    import scipy
except ImportError:
    np = None
else:
    import restore_sound as audio


@unittest.skipIf(np is None, "NumPy and SciPy are optional")
class Restoration(unittest.TestCase):
    def test_mastering_preserves_silence_and_bounds_peaks(self):
        silence, metrics = audio.finish(np.zeros(4000), None, 11025, False, 4)
        self.assertEqual(silence, bytes(8000))
        self.assertEqual(metrics["level_db"], 0)
        x = np.zeros(4800)
        x[501:4401] = .45 * np.sin(np.arange(3900) * .36)
        x[2560] = 1.2
        q, metrics = audio.finish(x, None, 11025, False, 42)
        self.assertEqual(len(q), 2 * len(x))
        self.assertEqual(q, audio.finish(x, None, 11025, False, 42)[0])
        self.assertLessEqual(metrics["peak_db"], -.29)
        self.assertLess(abs(metrics["level_db"]), .60)
        self.assertEqual(q[:600], bytes(600))
        with self.assertRaises(ValueError):
            audio.finish(np.array([np.nan]), None, 11025, False, 4)

    def test_only_add_the_high_band_and_gate_outside_the_take(self):
        t = np.arange(48000) / 48000
        x = .25 * np.sin(t * 2 * np.pi * 920)
        x[:2400] = x[-2400:] = 0
        guess = .5 * x + .02 * np.sin(t * 2 * np.pi * 10500)
        y, stats = audio.add_band(x, guess, 11025, False)
        self.assertEqual(stats["lag"], 0)
        self.assertEqual(len(x), len(y))
        self.assertTrue(np.array_equal(x[:2400], y[:2400]))
        self.assertTrue(np.array_equal(x[-2400:], y[-2400:]))
        energy = abs(np.fft.rfft(y-x))
        self.assertGreater(energy[10500], 10)
        self.assertLess(energy[920], .001 * energy[10500])
        self.assertLess(stats["added_db"], -10)

    def test_reuse_installed_recordings_only_on_a_full_key_match(self):
        with tempfile.TemporaryDirectory() as tmp:
            path = Path(tmp) / bank.PC_NAME
            data = bytes([0x12, 0x87, 0x30, 0x9a] * 128)
            clean = bank.array.array("h", range(2 * len(data)))
            pc = bank.Clip("synthetic", bank.BANK, data, 4, 8000, False, clean, "pc")
            bank.write_pack([pc], path)
            stored = audio.pc_sources(path)
            dc = bank.Clip("same", bank.BANK, data[::-1], 4, 8000, False, bank.adpcm(data))
            audio.apply_source(stored, dc)
            self.assertEqual(dc.source, "dc")
            dc.encoded = data
            audio.apply_source(stored, dc)
            self.assertEqual((dc.source, dc.pcm), ("pc", clean))
            dc.rate = 22050
            with self.assertRaises(ValueError):
                audio.apply_source(stored, dc)

    def test_loop_period_alignment_and_boundary_preserved(self):
        x = np.random.default_rng(57).normal(0, .04, 24000)
        shifted = np.roll(x, 64)
        self.assertEqual(audio.align(x, shifted, 16000)[0], -64)
        y, _ = audio.add_band(x, shifted, 16000, True)
        self.assertEqual((x[0], x[-1]), (y[0], y[-1]))
        with self.assertRaises(ValueError):
            audio.add_band(x, np.full_like(x, np.inf), 16000, True)
        pcm = bank.array.array("h", np.rint(x * 32768).astype(np.int16))
        clip = bank.Clip("synthetic", bank.BANK, bank.little(pcm), 16, 16000, True, pcm)
        self.assertTrue(audio.extendable(clip, 16000))
        self.assertFalse(audio.extendable(clip, 44100))
        base, rate = audio.base_signal(clip)
        self.assertEqual(rate, 16000)
        self.assertEqual(len(base), 3 * len(pcm))
        self.assertTrue(np.allclose(base[::3], np.array(pcm) / 32768))


if __name__ == "__main__":
    unittest.main()
