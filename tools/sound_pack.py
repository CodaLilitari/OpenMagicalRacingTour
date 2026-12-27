#!/usr/bin/env python3
"""Build a local replacement bank for the native high-quality audio output.

Use this only with your own media. Standard library only. No network, decoder
executables, patches to assets or implicit search through personal folders.
"""

from __future__ import annotations

import argparse
import array
import hashlib
import io
import math
import os
from dataclasses import dataclass
from pathlib import Path
import struct
import sys
import wave

import mrt_formats as fmt
from win_textures import outside_checkouts, read_iso9660_files

NAME = "sound.omra"
PC_NAME = "sound-pc.omra"
RESTORED = "restored.omra"
MAGIC = b"KRSOUND1"
PAGE = 8192
SCALE = (230, 230, 230, 230, 307, 409, 512, 614)
MAX_PACK = 192 * 1024 * 1024
# file header, recording descriptor. Payloads are signed little-endian PCM.
HEADER = struct.Struct("<8sII32s")
ENTRY = struct.Struct("<6I32s")
BANK, PCM, STR = range(3)


def is_disc(path):
    return bool(path and Path(path).suffix.lower() == ".iso")


def verify(path):
    """Check the manifest and payload before activation, without holding a copy."""
    with Path(path).open("rb") as fp:
        size = os.fstat(fp.fileno()).st_size
        if not HEADER.size <= size <= MAX_PACK:
            raise ValueError("Invalid local sound bank length")
        tag, count, length, sha = HEADER.unpack(fp.read(HEADER.size))
        if tag != MAGIC or not 1 <= count <= 4096 or size != HEADER.size + length:
            raise ValueError("Invalid local sound bank header")
        h = hashlib.sha256()
        page_count = 0
        for _ in range(count):
            header = fp.read(ENTRY.size)
            if len(header) != ENTRY.size:
                raise ValueError("Truncated sound bank entry")
            kind, bits, source, frames, rate, pages, _ = ENTRY.unpack(header)
            page_count += pages
            if (kind not in (BANK, PCM, STR) or bits not in (4, 16)
                    or not 0 < source <= 64 * 1024 * 1024 or (bits == 16 and source % 2)
                    or not 0 < frames <= 24 * 1024 * 1024 or not 4000 <= rate <= 48000
                    or (kind == PCM and bits != 16) or (kind == STR and bits != 4)
                    or (kind == BANK and pages) or (kind != BANK and (not pages or pages != source // PAGE))
                    or page_count > 65536):
                raise ValueError("Invalid sound bank entry")
            samples = source * 8 // bits
            left = pages * 32 + frames * 2
            if not samples <= frames <= samples * 12 or left > size - fp.tell():
                raise ValueError("Invalid sound bank entry size")
            h.update(header)
            while left:
                chunk = fp.read(min(left, 1024 * 1024))
                if not chunk:
                    raise ValueError("Truncated sound bank entry")
                left -= len(chunk)
                h.update(chunk)
        if fp.tell() != size or h.digest() != sha:
            raise ValueError("Local sound bank checksum mismatch")
        return count


def digest(data):
    return hashlib.sha256(data).digest()


def pcm16(data):
    samples = array.array("h")
    samples.frombytes(data)
    if sys.byteorder == "big":
        samples.byteswap()
    return samples


def little(samples):
    if sys.byteorder == "little":
        return samples.tobytes()
    copy = samples[:]
    copy.byteswap()
    return copy.tobytes()


def adpcm(data):
    """Decode just one pass, in the low-nibble-first order of kr_mixer.c."""
    samples = array.array("h")
    x, delta = 0, 127
    for byte in data:
        for n in (byte & 15, byte >> 4):
            change = (2 * (n & 7) + 1) * delta >> 3
            x += -change if n & 8 else change
            x = max(-32768, min(32767, x))
            delta = max(127, min(24576, delta * SCALE[n & 7] >> 8))
            samples.append(x)
    return samples


def affine(x, gain, bias=0):
    return array.array("h", (max(-32768, min(32767, round(v * gain + bias))) for v in x))


def correlation(x, y, step=1):
    """Pearson correlation and gain after removing constant offsets."""
    if len(x) != len(y) or len(x) < 32:
        return 0, 0
    xy = xx = yy = sx = sy = 0
    indices = range(0, len(x), step)
    for i in indices:
        a, b = x[i], y[i]
        xy += a * b
        xx += a * a
        yy += b * b
        sx += a
        sy += b
    n = len(indices)
    xy = xy * n - sx * sy
    xx = xx * n - sx * sx
    yy = yy * n - sy * sy
    if xx <= 0 or yy <= 0:
        return 0, 0
    return xy / math.sqrt(xx * yy), math.sqrt(xx / yy)


def windows_audio(source):
    if not source:
        return {}
    source = Path(source).resolve(strict=True)
    if source.is_dir():
        dirs = [source, source / "audio", source / "cd" / "wav", source / "AUDIO", source / "CD" / "WAV"]
        files = {f.name.upper(): f.read_bytes() for folder in set(dirs) if folder.is_dir()
                 for f in sorted(folder.iterdir()) if f.is_file() and
                 (f.suffix.lower() == ".sd3" or f.name.upper() == "VOICE.PKR")}
    elif source.suffix.lower() == ".iso":
        files = read_iso9660_files(source, audio=True)
    elif source.name.upper() == "VOICE.PKR" or source.suffix.lower() == ".sd3":
        files = {source.name: source.read_bytes()}
    else:
        # An art-only LEVEL.PKR contains no audio.
        return {}
    return {Path(k).name.upper(): v for k, v in sorted(files.items())}


def effect_index(files):
    by_rate = {}
    seen = set()
    for filename, raw in files.items():
        if not filename.endswith(".SD3"):
            continue
        for e in fmt.read_sd3(raw):
            if (e.format_tag, e.channels, e.bits_per_sample, e.block_align) != (1, 1, 16, 2) or not e.body:
                continue
            key = e.sample_rate, digest(e.body)
            if key not in seen:
                seen.add(key)
                by_rate.setdefault(e.sample_rate, []).append(pcm16(e.body))
    return by_rate


def pc_effect(x, candidates, loop=False):
    """Only accept same-rate, time-aligned, unambiguous uncompressed takes.

    A clipped ADPCM accumulator can carry a large offset for the remainder
    of the cue. Compare sample differences as well as the waveform. Insist on
    positive alignment in both and reject ambiguous or differently timed takes.
    """
    n = len(x)
    if n < 128:
        return None
    found = []
    for y in candidates:
        # Some Windows loop exports have 28 leading samples. The Dreamcast
        # bank rounds the length to a multiple of eight decoded samples.
        for lead in (0, 28):
            if abs(len(y) - n - lead) > 8:
                continue
            m = min(n, len(y) - lead)
            a, b = x[:m], y[lead:lead + m]
            if correlation(a, b, max(1, m // 1024))[0] < .50:
                continue
            wave_corr, wave_gain = correlation(a, b)
            if wave_corr < .55:
                continue
            diff_corr, diff_gain = correlation(
                [v - u for u, v in zip(a, a[1:])],
                [v - u for u, v in zip(b, b[1:])])
            if wave_corr >= .98 and .78 <= wave_gain <= 1.25:
                found.append((wave_corr, wave_gain, b))
            elif diff_corr >= .96 and .78 <= diff_gain <= 1.25:
                found.append((diff_corr, diff_gain, b))
    if not found:
        return None
    found.sort(key=lambda a: -a[0])
    if len(found) > 1 and found[0][0] - found[1][0] < .01:
        return None
    _, gain, b = found[0]
    gain = min(gain, 32766 / max(1, max(b), -min(b)))
    if gain < .77:
        return None
    out = affine(b, gain)
    # Alignment padding belongs to the ADPCM container. Appending the last
    # decoded samples can reintroduce a DC step after a quiet PCM tail.
    missing = n - len(out)
    if missing:
        start = out[-1]
        end = out[0] if loop else 0
        out.extend(round(start + (end - start) * (i + 1) / (missing + int(loop)))
                   for i in range(missing))
    return out


def pc_voices(files):
    voices = {}
    if "VOICE.PKR" in files:
        for _, filename, raw in fmt.read_pkr(files["VOICE.PKR"]):
            name = filename.upper()
            if not name.startswith("USJMC") or not name.endswith(".WAV"):
                continue
            with wave.open(io.BytesIO(raw), "rb") as f:
                if (f.getframerate(), f.getnchannels(), f.getsampwidth()) != (37800, 2, 2):
                    continue
                pair = pcm16(f.readframes(f.getnframes()))
            if pair[::2] == pair[1::2]:
                voices[name[2:-4]] = pair[::2]
    return voices


# Measured whole-sample offsets in the 22050 Hz US PCM stream relative
# to the 37800 Hz UK PC takes. Always verify the actual audio as well.
VOICE_SHIFT = {
    16: -1909, 17: -1049, 18: -121, 19: -819, 20: -194, 21: -253, 22: -311,
    23: -243, 24: -385, 25: -111, 26: -723, 27: 12, 29: -151, 30: -83,
    31: -777, 32: 12, 33: -95, 34: -731, 35: -403, 41: -732, 67: -164,
}


def pc_voice(x, y, shift):
    # Seven DC samples take exactly twelve PC samples. Compare coincident
    # points and reject another language, edit, polarity, or displaced take.
    start = max(0, (-shift + 6) // 7)
    stop = min((len(x) - shift) // 7, len(y) // 12)
    if stop - start < 500 or abs(len(x) - 44100 - (len(y) * 7 // 12 + shift)) > 3000:
        return None
    a = x[shift + start * 7:shift + stop * 7:7]
    b = y[start * 12:stop * 12:12]
    corr, gain = correlation(a, b)
    if corr < 0.96 or not 0.85 <= gain <= 1.25:
        return None
    frames = (len(x) * 12 + 3) // 7
    at = round(shift * 12 / 7)
    z = y[max(0, -at):frames - at]
    gain = min(gain, 32766 / max(1, max(z), -min(z)))
    return (array.array("h", [0]) * max(at, 0) + affine(z, gain)
            + array.array("h", [0]) * (frames - max(at, 0) - len(z)))


@dataclass
class Clip:
    name: str
    kind: int
    encoded: bytes
    bits: int
    rate: int
    loop: bool
    pcm: array.array
    source: str = "dc"

    @property
    def key(self):
        return digest(self.encoded).hex()

    @property
    def samples(self):
        return len(self.encoded) * 8 // self.bits


def seam(x, hz):
    """Blend across an outlying wrap jump without moving either endpoint in time."""
    n = len(x)
    if n < 64:
        return x
    jumps = sorted(abs(a - b) for a, b in zip(x, x[1:]))
    if abs(x[0] - x[-1]) <= 1.10 * max(8, jumps[int(.998 * len(jumps))]):
        return x
    width = min(n // 10, max(6, round(hz * .0015)))
    join = (x[width] + x[-width - 1]) / 2
    out = x[:]
    for i in range(width):
        t = .5 - .5 * math.cos(math.pi * (i + .5) / width)
        for j in (i, -1 - i):
            out[j] = round(t * x[j] + (1 - t) * join)
    return out


def remove_drift(x, rate, loop):
    """Suppress large, slowly drifting offsets in decoded static ADPCM only."""
    if len(x) < 128 or max(x) - min(x) < 256:
        return x
    # Estimate the subsonic component in both directions. At a loop, include
    # the opposite edge in the estimate instead of padding with silence.
    margin = min(len(x), rate // 8) if loop else 0
    data = list(x[-margin:]) + list(x) + list(x[:margin]) if margin else list(x)
    alpha = 1 - math.exp(-2 * math.pi * 12 / rate)
    for _ in range(2):
        y = data[0]
        for i, value in enumerate(data):
            y += alpha * (value - y)
            data[i] = y
        data.reverse()
    drift = data[margin:margin + len(x)]
    if max(max(drift), -min(drift)) < 512:
        return x
    result = [v - d for v, d in zip(x, drift)]
    if not loop:
        # Never fade the attack. Bring a displaced tail to zero in one ms.
        width = round(.001 * rate)
        for i in range(width):
            result[-1-i] *= .5 - .5 * math.cos(math.pi * i / width)
    gain = min(1., 32766 / max(1., max(result), -min(result)))
    return affine(result, gain)


def bank_clip(name, e, index):
    if e.bit_depth not in (4, 16) or not e.body or not 4000 <= e.sample_rate <= 48000:
        raise ValueError(f"Unsupported wave in {name}")
    x = adpcm(e.body) if e.bit_depth == 4 else pcm16(e.body)
    take = pc_effect(x, index.get(e.sample_rate, []), e.loop) if e.bit_depth == 4 else None
    if take is not None:
        x = take
    elif e.bit_depth == 4:
        x = remove_drift(x, e.sample_rate, e.loop)
    if e.loop:
        # Lock the exact period. A static looping bank is not a ring being
        # refilled by the game. Never carry ADPCM state into its next cycle.
        x = seam(x, e.sample_rate)
        x = affine(x, 1, -sum(x) / len(x))
    return Clip(f"{name}#{e.index}", BANK, e.body, e.bit_depth, e.sample_rate,
                e.loop, x, "pc" if take is not None else "dc")


def assets(disc, windows=None, *, all_streams=False):
    files = windows_audio(windows)
    effects, voices = effect_index(files), pc_voices(files)
    seen = {}
    for item in disc.walk():
        if item.is_dir:
            continue
        name = item.path.upper().lstrip("/")
        if name.endswith(".KAT"):
            for e in fmt.read_kat(disc.read_file(item)):
                if e.kind != 1:
                    continue
                key = digest(e.body)
                sig = e.bit_depth, e.sample_rate, e.loop
                if key in seen:
                    if sig != seen[key]:
                        raise ValueError(f"Conflicting duplicated wave in {name}")
                    continue
                seen[key] = sig
                yield bank_clip(name, e, effects)
        elif "/JMC" in name and name.endswith(".PCM"):
            english = name.startswith("ENGLISH/")
            stem = Path(name).stem
            shift = VOICE_SHIFT.get(int(stem[3:])) if stem[3:].isdigit() else None
            candidate = voices.get(stem) if english and shift is not None else None
            if not all_streams and candidate is None:
                continue
            raw = disc.read_file(item)
            x = pcm16(raw)
            take = pc_voice(x, candidate, shift) if candidate is not None else None
            if take is not None or all_streams:
                yield Clip(name, PCM, raw, 16, 22050, False, take if take is not None else x,
                           "pc" if take is not None else "dc")
        elif all_streams and "/JMC" in name and name.endswith(".STR"):
            stream = disc.read_file(item)
            info = fmt.read_str_audio(stream)
            if (info.sample_rate, info.bit_depth, len(info.tracks), info.tracks[0].channels) == (22050, 4, 1, 1):
                raw = stream[2048:2048 + info.tracks[0].byte_size]
                if not raw or len(raw) != info.tracks[0].byte_size:
                    raise ValueError(f"Truncated voice in {name}")
                yield Clip(name, STR, raw, 4, 22050, False, adpcm(raw))


def write_pack(clips, output, restore=None):
    """Write a self-contained bank, keyed by what the driver really plays.

    Built-in mode keeps original-rate PCM for a single band-limited conversion
    to output rate at the requested pitch. An external local restoration pass
    may instead supply 48 kHz PCM. Never change the game's sample clock.
    """
    payload = bytearray()
    count = pc_banks = pc_lines = restored = 0
    for clip in clips:
        data = restore(clip) if restore is not None else None
        if data is None:
            data = little(clip.pcm)
        else:
            if len(data) != 2 * round(48000 * clip.samples / clip.rate):
                raise ValueError(f"Restoration length mismatch for {clip.name}")
            restored += 1
        pages = 0 if clip.kind == BANK else len(clip.encoded) // PAGE
        if clip.kind != BANK and pages == 0:
            raise ValueError(f"Short streaming recording in {clip.name}")
        payload += ENTRY.pack(clip.kind, clip.bits, len(clip.encoded), len(data) // 2,
                              clip.rate, pages, digest(clip.encoded))
        for i in range(pages):
            payload += digest(clip.encoded[i * PAGE:(i + 1) * PAGE])
        payload += data
        if len(payload) > MAX_PACK - HEADER.size:
            raise ValueError("Sound bank exceeds the player limit")
        count += 1
        pc_banks += clip.kind == BANK and clip.source == "pc"
        pc_lines += clip.kind == PCM and clip.source == "pc"
    if not 1 <= count <= 4096:
        raise ValueError("No usable audio or too many entries")
    with Path(output).open("xb") as fp:
        fp.write(HEADER.pack(MAGIC, count, len(payload), digest(payload)))
        fp.write(payload)
    return dict(recordings=count, pc_effects=pc_banks, pc_lines=pc_lines, restored=restored)


def build(disc, output, *, toolkit, windows=None, restore=None):
    directory = outside_checkouts(Path(output).parent)
    tools = Path(toolkit) / "tools"
    if not (tools / "gdrom.py").is_file():
        raise ValueError("The matching katana-recomp disc reader is required")
    sys.path.insert(0, str(tools))
    try:
        import gdrom
    finally:
        sys.path.pop(0)
    with gdrom.open_image(str(disc)) as image:
        return write_pack(assets(image, windows, all_streams=restore is not None),
                          directory / Path(output).name, restore)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("disc", type=Path, help="Dreamcast GDI or CHD")
    parser.add_argument("output", type=Path, help="New sound.omra outside Git")
    parser.add_argument("--toolkit", type=Path, default=Path(__file__).resolve().parents[1] / "katana-recomp")
    parser.add_argument("--windows", type=Path, help="UK ISO or extracted game directory")
    args = parser.parse_args()
    print(build(args.disc, args.output, toolkit=args.toolkit, windows=args.windows))


if __name__ == "__main__":
    main()
