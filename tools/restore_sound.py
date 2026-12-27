#!/usr/bin/env python3
"""Optional local, offline restoration for a player's restored.omra.

Requires NumPy, SciPy and soxr. The opt-in bandwidth extension also needs
PyTorch and the user's own FlashSR inference environment and checkpoints.
There are no model or media downloads. The ordinary HD mode needs none of
these packages. This tool never writes in the source checkout or to a disc.
"""

from __future__ import annotations

import argparse
import json
import math
import os
from pathlib import Path
import tempfile

import numpy as np
from scipy import ndimage, signal

import sound_pack as bank

RATE = 48000
WINDOW = 245760
# Keep incidental music and sustained musical cues on the resampling path.
PRESERVE = {"GENERAL.KAT#67", "JUNGLE01.KAT#24"}


def base_signal(clip):
    x = np.asarray(clip.pcm, dtype=np.float64) / 32768
    hz = 37800 if clip.kind == bank.PCM and clip.source == "pc" else clip.rate
    target = round(clip.samples * RATE / clip.rate)
    if clip.loop:
        # An entire period is the unit of interpolation, including the wrap.
        y = signal.resample(x, target)
    else:
        import soxr
        y = soxr.resample(x, hz, RATE, quality="VHQ")
    if abs(len(y) - target) > 2:
        raise ValueError(f"{clip.name} has the wrong duration")
    return np.pad(y[:target], (0, max(0, target - len(y)))), hz


def extendable(clip, hz):
    return (hz <= 24000 and len(clip.pcm) >= 256 and max(clip.pcm) > 63
            and clip.name not in PRESERVE and not (clip.kind == bank.BANK and clip.samples > 300000))


class Flash:
    """Thin adapter for an existing local install. Keep model output separate."""

    def __init__(self, folder, device):
        os.environ["TORCH_FORCE_WEIGHTS_ONLY_LOAD"] = "1"
        os.environ["HF_HUB_OFFLINE"] = "1"
        import torch
        from FlashSR.FlashSR import FlashSR

        self.torch = torch
        self.device = device
        torch.set_num_threads(1)
        paths = [str((folder / name).resolve(strict=True)) for name in
                 ("student_ldm.pth", "sr_vocoder.pth", "vae.pth")]
        self.model = FlashSR(*paths).eval().to(device)

    def __call__(self, x, rate, loop, seed):
        # The model expects 5.12 s of 48 kHz audio per inference. Supply actual
        # bandwidth (including unusual 5-11 kHz rates) and undo conditioning gain.
        lowpass = signal.butter(4, min(10300, rate * .445), fs=RATE, output="sos")
        if loop:
            sample = signal.sosfiltfilt(lowpass, np.tile(x, 3))[len(x):2 * len(x)]
            margin = 24000
            data = np.pad(sample, margin, mode="wrap")
        else:
            margin = 24000
            sample = signal.sosfiltfilt(lowpass, x)
            data = np.pad(sample, margin)
        scale = .50118723 / max(1e-5, np.max(np.abs(data)))
        out = np.zeros_like(data)
        fade = np.sin(np.linspace(0, math.pi / 2, 48000)) ** 2
        for i, start in enumerate(range(0, len(data), WINDOW - len(fade))):
            chunk = data[start:start + WINDOW]
            n = len(chunk)
            frame = np.pad(chunk * scale, (0, WINDOW - n), mode="wrap" if loop else "constant")
            torch = self.torch
            with torch.no_grad():
                torch.manual_seed((seed + i) & 0x7fffffff)
                inputs = torch.from_numpy(frame.astype("float32")).unsqueeze(0).to(self.device)
                y = self.model(inputs, num_steps=1, lowpass_input=False)
                src = y.squeeze(0).cpu().numpy()[:n].astype(np.float64) / scale
            if i:
                src[:len(fade)] *= fade
            if start + n < len(data):
                src[-len(fade):] *= 1 - fade
            out[start:start + n] += src
            if start + n == len(data):
                break
        return out[margin:margin + len(x)]


def weighted(x):
    # BS.1770 K weighting at 48 kHz, used for relative energy only.
    return signal.sosfilt(np.array([
        [1.53512485958697, -2.69169618940638, 1.19839281085285, 1, -1.69065929318241, .73248077421585],
        [1, -2, 1, 1, -1.99004745483398, .99007225036621],
    ]), x)


def energy(x):
    return float(np.sqrt(np.mean(np.square(x))))


def db(ratio):
    return 20 * math.log10(max(float(ratio), 1e-12))


def align(x, y, rate):
    """Bounded, normalized fine alignment in the shared band. No time warping."""
    n = min(len(x), len(y), 96000)
    bp = signal.butter(3, (350, min(rate * .38, 4100)), fs=RATE, output="sos", btype="bandpass")
    a, b = (signal.sosfilt(bp, z[:n]) for z in (x, y))
    c = signal.correlate(a, b, method="fft")
    bound = min(192, n - 1)
    c = c[n - 1 - bound:n + bound]
    i = int(np.argmax(abs(c)))
    corr = float(c[i]) / max(1e-12, np.linalg.norm(a) * np.linalg.norm(b))
    return (i - bound if abs(corr) >= .30 else 0), corr


def add_band(x, y, hz, loop):
    """Keep the dry source and add only gated, level-bounded high frequencies."""
    if not len(y) or len(y) > len(x) or not np.isfinite(y).all():
        raise ValueError("Invalid restoration signal")
    lag, corr = align(x, y, hz)
    y = np.roll(y, lag) * (-1 if corr < 0 else 1)
    if not loop and lag:
        if lag > 0:
            y[:lag] = 0
        else:
            y[lag:] = 0
    boundary = "wrap" if loop else "constant"
    # The center of the transition is just above the source Nyquist.
    taps = signal.firwin(513, [hz * .502, 17200], fs=RATE, pass_zero=False, window=("kaiser", 9))
    z = signal.fftconvolve(np.pad(y, 256, mode=boundary), taps, mode="valid")
    if len(z) < len(x):
        z = np.pad(z, (0, len(x) - len(z)))
    envelope = np.sqrt(np.maximum(0, ndimage.uniform_filter1d(x * x, 289, mode=boundary)))
    outside = np.sqrt(np.maximum(0, ndimage.uniform_filter1d(z * z, 289, mode=boundary)))
    gate = np.clip((envelope / max(1e-7, envelope.max()) - .0015) * 100, 0, 1)
    z *= gate * np.minimum(1, .35 * envelope / np.maximum(outside, 1e-8))
    # Never invent the attack of a sound, or an impulse at the period boundary.
    if loop:
        width = min(192, max(1, len(x) // 5))
        taper = np.sin(np.linspace(0, math.pi / 2, width)) ** 2
        z[:width] *= taper
        z[-width:] *= taper[::-1]
    else:
        active = np.flatnonzero(abs(x) > max(1 / 32768, abs(x).max() * .0005))
        if len(active):
            z[:active[0]] = z[active[-1] + 1:] = 0
    # Never amplify a weak prediction. Tighten the cap on sustained loops.
    weight = energy(weighted(x))
    gain = min(.8, (.18 if loop else .26) * weight / max(1e-9, energy(weighted(z))))
    if abs(corr) < .30:
        gain *= .35
    while gain > 1e-6 and energy(weighted(x + gain * z)) > weight * 1.06:
        gain *= .8
    return x + z * gain, dict(lag=lag, correlation=round(corr, 5), added_db=round(db(energy(z * gain) / max(energy(x), 1e-9)), 3))


def peaks(x, loop):
    y = signal.resample_poly(x, 4, 1, padtype="wrap" if loop else "constant")
    return np.max(abs(y).reshape(-1, 4), axis=1)


def master(x, seed, loop):
    """Limit only local peaks and keep fixed-point silence exactly silent."""
    if not np.isfinite(x).all():
        raise ValueError("Non-finite audio")
    if loop:
        x = x - np.mean(x)
    ceiling = 10 ** (-.35 / 20)
    mode = "wrap" if loop else "nearest"
    crest = peaks(x, loop)
    if crest.max() > ceiling:
        bound = ndimage.maximum_filter1d(crest, 109, mode=mode)
        gain = np.minimum(1., ceiling / np.maximum(1e-8, bound))
        smooth = ndimage.uniform_filter1d(gain, 97, mode=mode)
        y = x * smooth
        ratio = energy(weighted(x)) / max(1e-9, energy(weighted(y)))
        if ratio > 1.04:
            # Let narrow transients approach the ceiling smoothly.
            y = x * ((.62 * smooth + .38) * min(1.18, ratio ** .65))
            mode2 = "wrap" if loop else "constant"
            y = signal.resample_poly(y, 4, 1, padtype=mode2)
            edge = ceiling * .90
            outside = abs(y) > edge
            y[outside] = np.sign(y[outside]) * (edge + (ceiling-edge)*np.tanh((abs(y[outside])-edge)/(ceiling-edge)))
            y = signal.resample_poly(y, 1, 4, padtype=mode2)
        if loop:
            y -= y.mean()
        x = y * min(1., ceiling / max(1e-8, np.max(peaks(y, loop))))
    rng = np.random.default_rng(seed)
    dither = rng.random(len(x)) - rng.random(len(x))
    quantized = np.rint(x * 32768 + np.where(abs(x) > 1e-7, dither, 0)).clip(-32768, 32767).astype("<i2")
    return quantized


def finish(x, high, hz, loop, seed):
    y, stats = (x.copy(), {}) if high is None else add_band(x, high, hz, loop)
    q = master(y, seed, loop)
    raw = q.astype(float) / 32768
    rms = max(1e-9, energy(weighted(x)))
    stats.update(frames=len(q), peak_db=round(db(peaks(raw, loop).max()), 4),
                 level_db=round(db(max(1e-9, energy(weighted(raw))) / rms), 4),
                 offset=round(float(q.mean()), 3))
    if stats["peak_db"] > -.29 or abs(stats["level_db"]) > .6:
        raise ValueError(f"Restoration exceeded peak or relative level bound {stats}")
    return q.tobytes(), stats


def pc_sources(path):
    """Reuse the local pre-matched PCM from setup without the Windows ISO."""
    bank.verify(path)
    sources = {}
    with path.open("rb") as f:
        count = bank.HEADER.unpack(f.read(bank.HEADER.size))[1]
        for _ in range(count):
            kind, bits, size, frames, rate, pages, key = bank.ENTRY.unpack(f.read(bank.ENTRY.size))
            expected = size * 8 // bits
            if kind == bank.PCM:
                expected = (expected * 12 + 3) // 7
            if kind == bank.STR or frames != expected or (kind, key.hex()) in sources:
                raise ValueError("Unexpected recording in PC source bank")
            f.seek(pages * 32, os.SEEK_CUR)
            sources[kind, key.hex()] = (rate, size, bank.pcm16(f.read(frames * 2)))
    return sources


def apply_source(sources, clip):
    item = sources.get((clip.kind, clip.key))
    if item is None:
        return
    rate, size, pcm = item
    if rate != clip.rate or size != len(clip.encoded):
        raise ValueError("Installed sound and data track disagree")
    if clip.kind == bank.PCM or clip.pcm != pcm:
        clip.source, clip.pcm = "pc", pcm


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("disc", type=Path, nargs="?", help="Override installed tracks with a GDI or CHD")
    parser.add_argument("player", type=Path, help="Existing private player folder")
    inputs = parser.add_mutually_exclusive_group()
    inputs.add_argument("--windows", type=Path, help="Optional UK Windows ISO")
    inputs.add_argument("--dreamcast-only", action="store_true", help="Ignore an installed PC bank")
    parser.add_argument("--toolkit", type=Path, default=Path(__file__).resolve().parents[1] / "katana-recomp")
    parser.add_argument("--weights", type=Path, help="Optional local FlashSR checkpoint directory")
    parser.add_argument("--device", default="cuda", choices=("cuda", "cpu"))
    parser.add_argument("--report", type=Path, help="New local JSON report outside Git")
    args = parser.parse_args()
    root = bank.outside_checkouts(args.player.resolve(strict=True))
    target = root / bank.RESTORED
    if not (root / "disc.txt").is_file() or os.path.lexists(target):
        parser.error("Use a player folder without an existing restored.omra")
    if args.report:
        bank.outside_checkouts(args.report.parent)
        if os.path.lexists(args.report):
            parser.error("Choose a new report path")
    if args.report and args.report.resolve() == target:
        parser.error("Choose a separate report path")
    sources = {}
    if not args.disc:
        import setup_player as setup
        # The offline host may differ from the target OS (e.g. Linux preparing a
        # Windows player). Validate the sources we use without launching anything.
        meta = json.loads(setup.checked_file(root, setup.MANAGED).read_text(encoding="utf8"))
        if meta.get("schema") != 1 or meta.get("version") == "v0.1.0":
            parser.error("Use a new player with HD sound support")
        hashes = meta["sha256"]

        def local(name):
            path = setup.checked_file(root, name)
            if setup.bd.file_hash(path) != hashes.get(name):
                parser.error(f"Installed {name} has changed")
            return path

        local("disc.txt")
        if not (args.windows or args.dreamcast_only) and bank.PC_NAME in hashes:
            sources = pc_sources(local(bank.PC_NAME))
    model = Flash(args.weights, args.device) if args.weights else None
    records = []

    def restore(clip):
        apply_source(sources, clip)
        base, hz = base_signal(clip)
        seed = int(clip.key[:8], 16) & 0x7fffffff
        high = model(base, hz, clip.loop, seed) if model and extendable(clip, hz) else None
        pcm, metrics = finish(base, high, hz, clip.loop, seed)
        records.append(dict(name=clip.name, source=clip.source, hz=hz, sha256=clip.key,
                            extended=high is not None, **metrics))
        print(f"{len(records):3}  {clip.name}", flush=True)
        return pcm

    with tempfile.TemporaryDirectory(prefix=".omrt-restore-", dir=root) as work:
        path = Path(work) / bank.RESTORED
        disc = args.disc or setup.installed_image(root, Path(work))
        stats = bank.build(disc, path, toolkit=args.toolkit, windows=args.windows, restore=restore)
        bank.verify(path)
        # Exclusive creation even if another process completed its own run.
        if os.name == "nt":
            path.rename(target)
        else:
            os.link(path, target)
    if args.report:
        with args.report.open("x", encoding="utf8") as f:
            json.dump(dict(bank=stats, recordings=records), f, indent=2)
    print(f"Ready in {target}. Reopen Settings and choose Restored.")


if __name__ == "__main__":
    main()
