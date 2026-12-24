#!/usr/bin/env python3
"""Look into your own copies of Walt Disney World Quest: Magical Racing Tour. Read-only.

    python tools/mrt.py identify FILE...             which version and which file this is, by SHA-256
    python tools/mrt.py unpack   ARCHIVE OUT         BIGFILE.DAT or *.PKR into a new folder
    python tools/mrt.py level    LEVEL...            terrain, objects, animations, splines and signals
    python tools/mrt.py textures FILE [--png OUT]    list a .VDC or .VD3, or write it as PNG files
    python tools/mrt.py sound    FILE...             inspect .KAT, .SNC, .STR, .SD3, aSND or aSMP files

Dreamcast: `identify` wants the track files of a GDI or CUE set, or 1ST_READ.BIN. To list or
extract that disc's files, use katana-recomp/tools/dcdisc.py.

What `unpack` and `--png` write is the game's own data. Both refuse a folder inside a Git
checkout, so that it cannot be committed by accident. Standard library only.
"""

from __future__ import annotations

import argparse
import hashlib
import json
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import mrt_formats as formats  # noqa: E402

KNOWN = Path(__file__).resolve().parents[1] / "data" / "known-files.json"


def outside_checkouts(folder):
    """The folder, made if need be. Refuses one inside a Git checkout."""
    path = Path(folder).resolve()
    if any((parent / ".git").exists() for parent in (path, *path.parents)):
        raise SystemExit(f"{path} is inside a Git checkout. Choose a folder outside it.")
    path.mkdir(parents=True, exist_ok=True)
    return path


def sha256(path):
    digest = hashlib.sha256()
    with open(path, "rb") as file:
        while block := file.read(1 << 20):
            digest.update(block)
    return digest.hexdigest()


def known_hashes(known=KNOWN):
    """SHA-256 -> (build, file) of everything in data/known-files.json."""
    found = {}
    for build in json.loads(Path(known).read_text(encoding="utf-8"))["builds"]:
        for item in [build["boot_file"], *build["files"]]:
            found[item["sha256"]] = (build["name"], item["name"])
    return found


def identify(args):
    known, unknown = known_hashes(), 0
    for path in args.files:
        match = known.get(sha256(path))
        print(f"{path}: " + (f"{match[0]}, {match[1]}" if match else "not one of the files in data/known-files.json"))
        unknown += match is None
    return 1 if unknown else 0


def unpack(args):
    data, out, count = Path(args.archive).read_bytes(), outside_checkouts(args.out), 0
    if data[:4] == b"PKR2":
        entries = ((f"{folder}/{name}" if folder else name, body) for folder, name, body in formats.read_pkr(data))
    else:
        entries = ((f"{i:03d}_{key:08x}.bin", body) for i, key, body in formats.read_bigfile(data))
    for name, body in entries:
        target = (out / name.replace("\\", "/").lstrip("/")).resolve()
        if out not in target.parents:
            raise SystemExit(f"refusing to write {name!r} outside {out}")
        target.parent.mkdir(parents=True, exist_ok=True)
        target.write_bytes(body)
        count += 1
    print(f"{count} files in {out}")
    return 0


def level(args):
    for path in args.files:
        found = formats.read_level(Path(path).read_bytes())
        print(f"{path}: terrain {found.terrain_vertices} vertices, {found.terrain_faces} faces, "
              f"{len(found.objects)} objects")
        for item in found.objects if args.objects else ():
            models = " ".join(f"{m.vertices}/{m.faces}" for m in item.models)
            print(f"  {item.name:<10} {item.script:<10} animations {item.animations:<3} "
                  f"models (vertices/faces) {models}")
        if args.animations:
            anims = formats.read_level_animations(found)
            print(f"  animations: {len(anims)} total")
            for anim in anims:
                print(f"    {anim.object_name:<10} [{anim.index:2d}] {anim.name:<14} "
                      f"keys {anim.key_count:<4} segs {anim.num_segments:<3} "
                      f"channels {len(anim.channels)}")
        if args.splines:
            splines = formats.read_level_splines(found)
            print(f"  splines: {len(splines)} MultiSplines")
            for sp in splines:
                parts = [f"{nm}={len(tr.keys)}" for nm, tr in
                         (("pos", sp.pos), ("rot", sp.rot), ("scale", sp.scale), ("color", sp.color)) if tr]
                print(f"    intro[{sp.intro_index:3d}] {sp.object_name:<10} {' '.join(parts)}")
        if args.signals:
            signals = formats.read_level_signals(found)
            print(f"  signals: {len(signals)} MultiSignals")
            for sig in signals:
                preview = " ".join(op.name or f"0x{op.opcode:02x}" for op in sig.ops[:6])
                tail = " ..." if len(sig.ops) > 6 else ""
                print(f"    {sig.source:<12} id={sig.signal_id:<4} ops={len(sig.ops):<3} {preview}{tail}")
    return 0


def sound(args):
    for path in args.files:
        data = Path(path).read_bytes()
        lower = path.lower()
        if data[:4] == b"DNSa":
            bank = formats.read_asnd(data)
            print(f"{path}: PlayStation aSND v{bank.version:#x}, {len(bank.programs)} programs, "
                  f"{len(bank.tones)} tones, {len(bank.wave_offsets)} waves, {len(bank.sequence_offsets)} sequences")
        elif data[:4] == b"PMSa":
            pcm = formats.read_asmp(data)
            print(f"{path}: PlayStation aSMP SPU ADPCM bank, {len(pcm)} bytes")
        elif lower.endswith(".kat"):
            entries = formats.read_kat(data)
            print(f"{path}: Dreamcast KAT bank, {len(entries)} entries")
            for e in entries:
                print(f"  {e.index:3d}  {e.kind_name:<8} {e.size:8d} B  {e.sample_rate:5d} Hz  "
                      f"{e.bit_depth:2d}-bit{' loop' if e.loop else ''}")
        elif lower.endswith(".snc"):
            cues = formats.read_snc(data)
            print(f"{path}: Dreamcast SNC cue table, {len(cues)} active cues")
            for c in cues:
                print(f"  {c.index:3d}  {c.name:<15} src={c.source:<13} kat={c.kat_index:<3} "
                      f"vol={c.volume:<3} pan={c.pan}")
        elif lower.endswith(".str"):
            stream = formats.read_str_audio(data)
            tracks = ", ".join(f"{t.channels}ch/{t.chunks}chks/{t.byte_size}B" for t in stream.tracks)
            print(f"{path}: Dreamcast STR stream, {stream.sample_rate} Hz {stream.bit_depth}-bit, "
                  f"chunk {stream.chunk_size} B, tracks [{tracks}]")
        elif lower.endswith(".sd3"):
            entries = formats.read_sd3(data)
            active = sum(1 for e in entries if e.format_tag)
            print(f"{path}: Windows SD3 bank, {len(entries)} slots ({active} populated)")
            for e in entries:
                if e.format_tag:
                    print(f"  {e.index:3d}  tag={e.format_tag} {e.channels}ch {e.sample_rate:5d} Hz "
                          f"{e.bits_per_sample:2d}-bit  {len(e.body):7d} B")
        else:
            raise formats.FormatError(f"{path}: unrecognised sound file extension or magic")
    return 0


def textures(args):
    data = Path(args.file).read_bytes()
    found = (formats.read_vd3 if args.file.lower().endswith(".vd3") else formats.read_vdc)(data)
    out = outside_checkouts(args.png) if args.png else None
    for i, item in enumerate(found):
        if out:
            (out / f"{i:03d}.png").write_bytes(formats.png(item.width, item.height, item.rgba()))
        else:
            print(f"{i:4d}  {item.width:4d} x {item.height:<4d}  {item.kind}{' with mipmaps' if item.mipmaps else ''}  {item.name}")
    if out:
        print(f"{len(found)} pictures in {out}")
    return 0


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    commands = parser.add_subparsers(dest="command", required=True)
    one = commands.add_parser("identify", help="which version a file belongs to")
    one.add_argument("files", nargs="+")
    one.set_defaults(run=identify)
    one = commands.add_parser("unpack", help="unpack BIGFILE.DAT or a PKR archive")
    one.add_argument("archive")
    one.add_argument("out")
    one.set_defaults(run=unpack)
    one = commands.add_parser("level", help="terrain, objects, animations, splines and signals of level files")
    one.add_argument("files", nargs="+")
    one.add_argument("--objects", action="store_true", help="list the objects and their models")
    one.add_argument("--animations", action="store_true", help="list G2Anim animations and channels")
    one.add_argument("--splines", action="store_true", help="list intro MultiSpline tracks")
    one.add_argument("--signals", action="store_true", help="list startSignal and terrain MultiSignals")
    one.set_defaults(run=level)
    one = commands.add_parser("textures", help="list or convert a texture file")
    one.add_argument("file")
    one.add_argument("--png", metavar="OUT")
    one.set_defaults(run=textures)
    one = commands.add_parser("sound", help="inspect Dreamcast, Windows or PlayStation sound files")
    one.add_argument("files", nargs="+")
    one.set_defaults(run=sound)
    args = parser.parse_args(argv)
    try:
        return args.run(args)
    except (formats.FormatError, OSError) as error:
        print(f"mrt: {error}", file=sys.stderr)
        return 2


if __name__ == "__main__":
    sys.exit(main())
