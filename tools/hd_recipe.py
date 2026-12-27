"""Build a private texture pack from the supported original disc. No downloads."""

from __future__ import annotations

from dataclasses import dataclass
from pathlib import Path
import hashlib
import json
import os
import re
import struct
import subprocess
import sys
import tempfile

import build_dc
import disc_inputs
import mrt_formats as fmt
import win_textures as art

RECIPE = Path(__file__).resolve().parents[1] / "recipes" / "hd-v1.json"
PROFILES = ("hd", "hd-pc")
PC_PROFILES = ("detail", "full", "hd-pc")
INDEX = "manifest.tsv"
RECEIPT = "hd-pack.json"
NAME = re.compile(r"([1-9][0-9]{0,3})x([1-9][0-9]{0,3})-[0-9a-f]{16}\.png")


@dataclass(frozen=True)
class Result:
    written_images: int
    higher_source: int
    pixels: int


def recipe():
    r = json.loads(RECIPE.read_text(encoding="utf8"))
    if (r.get("schema") != 1 or r.get("game") != "dreamcast-us"
            or r.get("data_sha256") != disc_inputs.DATA_TRACK_SHA256
            or r.get("scaler") != "edge-cubic-2x-v1"
            or r.get("audio_hz") != 48000 or r.get("movie") != "bounded-luma-v1"
            or set(r.get("layouts", {})) != set(PROFILES)
            or r.get("images") != 5987 or r.get("pc_detail") != 334
            or len(r.get("movies", [])) != 7 or len(r.get("vdc", {})) != 36):
        raise ValueError("Unsupported HD recipe. Use the one supplied with this player.")
    return r


def windows_input(path, rules):
    source = Path(path).resolve(strict=True)
    known = rules["windows"].get(source.suffix.lower())
    if not known or not source.is_file() or source.stat().st_size != known["bytes"] or build_dc.file_hash(source) != known["sha256"]:
        raise ValueError("HD + PC requires the original UK ISO or LEVEL.PKR")
    return source


def compile_helper(work, compiler):
    binary = Path(work) / ("hd-scale.exe" if os.name == "nt" else "hd-scale")
    src = Path(__file__).with_name("hd_scale.c")
    if os.path.lexists(binary):
        raise ValueError("Use fresh scratch space for the texture builder")
    subprocess.run([str(compiler), "-std=c11", "-O2", "-Wall", "-Wextra", "-Werror",
                    str(src), "-o", str(binary)], cwd=work, check=True, timeout=150)
    return binary


def expand(binary, batch):
    data = bytearray()
    count = 0
    for _, w, h, rgba in batch:
        if not 0 < w <= 1024 or not 0 < h <= 1024 or len(rgba) != 4 * w * h:
            raise ValueError("Bad dimensions in texture input")
        data.extend(struct.pack("<HH", w, h))
        data.extend(rgba)
        count += 16 * w * h
    if not count:
        return
    output = subprocess.run([str(binary)], input=data, stdout=subprocess.PIPE,
                            cwd=binary.parent, timeout=150, check=True).stdout
    if len(output) != count:
        raise ValueError("Incomplete texture output")
    start = 0
    for name, w, h, _ in batch:
        end = start + w * h * 16
        yield name, fmt.png(w * 2, h * 2, output[start:end])
        start = end


def textures(raw):
    # The header counts logical slots. One such slot can also own twelve
    # alternates. Consuming those as slots loses artwork near the end.
    for slot in art.read_vdc_logical(raw):
        yield slot.texture
        yield from slot.sub_textures


def originals(image, rules):
    entries = {e.path.upper(): e for e in image.walk() if not e.is_dir and e.path.upper().endswith(".VDC")}
    if entries.keys() != rules["vdc"].keys():
        raise ValueError("The HD recipe requires the Dreamcast US V1.001 disc")
    seen, encoded = set(), set()
    for i, name in enumerate(sorted(entries), 1):
        item = entries[name]
        spec = rules["vdc"][name]
        if item.size != spec["bytes"]:
            raise ValueError(f"Unexpected size for {name}")
        raw = image.read_file(item)
        if hashlib.sha256(raw).hexdigest() != spec["sha256"]:
            raise ValueError(f"{name} differs from the Dreamcast original")
        print(f"HD artwork {i}/{len(entries)}  {name}", flush=True)
        for t in textures(raw):
            key = (t.width, t.height, t.kind, t.pixel, t.mipmaps, hashlib.sha256(t.body).digest())
            if key in encoded:
                continue
            encoded.add(key)
            digest, rgba = art.dreamcast_digest_and_rgba(t)
            file = art.texpack_filename(t.width, t.height, digest)
            if file not in seen:
                seen.add(file)
                yield file, t.width, t.height, rgba


def _png_size(data):
    if len(data) < 45 or data[:16] != b"\x89PNG\r\n\x1a\n\x00\x00\x00\rIHDR":
        raise ValueError("Malformed texture in local pack")
    return struct.unpack_from(">II", data, 16)


def _write(image, stage, rules, binary, detail):
    rows = {}
    batch, pixels, copied = [], 0, 0
    pc = detail is not None

    def save(name, data, origin):
        if name in rows or not NAME.fullmatch(name):
            raise ValueError("Duplicate or invalid HD texture key")
        w, h = _png_size(data)
        with (stage / name).open("xb") as out:
            out.write(data)
        rows[name] = (origin, w, h, hashlib.sha256(data).hexdigest())

    def flush():
        for file, data in expand(binary, batch):
            save(file, data, "uk-2x" if pc and file in detail else "dc-2x")
        batch.clear()

    for name, w, h, rgba in originals(image, rules):
        if pc and name in detail:
            # Match on the original Dreamcast hash, then scale the selected
            # pixels. Stored dimensions may include different amounts of padding.
            w, h, rgba = detail[name]
            copied += 1
        if pixels + w * h > (1 << 20) or len(batch) >= 256:
            flush()
            pixels = 0
        batch.append((name, w, h, rgba))
        pixels += w * h
    flush()
    if len(rows) != rules["images"] or (pc and copied != rules["pc_detail"]):
        raise ValueError("The original artwork did not match the HD recipe")
    index = ["file\tsource\twidth\theight\tsha256"]
    index += ["\t".join(map(str, (name, *rows[name]))) for name in sorted(rows)]
    (stage / INDEX).write_text("\n".join(index) + "\n", encoding="utf8", newline="\n")
    receipt = dict(schema=1, recipe=build_dc.file_hash(RECIPE), index=build_dc.file_hash(stage / INDEX),
                   images=len(rows), pc=copied, pixels=sum(w * h for _, w, h, _ in rows.values()))
    (stage / RECEIPT).write_text(json.dumps(receipt, indent=2) + "\n", encoding="utf8", newline="\n")
    return Result(len(rows), copied, receipt["pixels"])


def verify(folder, *, pc):
    folder = Path(folder).absolute()
    rules = recipe()

    def local(name):
        path = folder / name
        if path.is_symlink() or not path.is_file() or path.resolve() != path:
            raise ValueError(f"Missing or linked HD file {name}")
        return path

    stamp = json.loads(local(RECEIPT).read_text(encoding="utf8"))
    index = local(INDEX)
    if (stamp.get("schema") != 1 or stamp.get("recipe") != build_dc.file_hash(RECIPE)
            or stamp.get("index") != build_dc.file_hash(index)):
        raise ValueError("The HD pack or its recipe changed")
    names = set()
    layout = hashlib.sha256()
    count = pixels = 0
    for row in index.read_text(encoding="utf8").splitlines()[1:]:
        name, origin, w, h, sha = row.split("\t")
        match = NAME.fullmatch(name)
        if not match or name in names or origin not in ("dc-2x", "uk-2x"):
            raise ValueError("Unknown or duplicate HD texture")
        data = local(name).read_bytes()
        size = _png_size(data)
        if (hashlib.sha256(data).hexdigest() != sha or size != (int(w), int(h))
                or (origin == "dc-2x" and size != tuple(int(n) * 2 for n in match.groups()))):
            raise ValueError(f"HD texture changed: {name}")
        names.add(name)
        pixels += int(w) * int(h)
        count += int(origin == "uk-2x")
        layout.update(f"{name}\t{origin}\t{w}\t{h}\n".encode("ascii"))
    if (len(names) != rules["images"] or len(names) != stamp["images"] or pixels != stamp["pixels"]
            or layout.hexdigest() != rules["layouts"]["hd-pc" if pc else "hd"]
            or count != stamp["pc"] or count != (rules["pc_detail"] if pc else 0)
            or {p.name for p in folder.iterdir()} != names | {INDEX, RECEIPT}):
        raise ValueError("Unexpected local HD pack contents")
    return Result(len(names), count, pixels)


def build(disc, out, *, toolkit, compiler, windows=None):
    """Build beside the destination and only rename a complete, verified pack."""
    rules = recipe()
    out = Path(out).absolute()
    parent = art.outside_checkouts(out.parent)
    if os.path.lexists(out) or out.parent != parent:
        raise ValueError("Use a new local folder for your HD pack")
    if windows:
        windows = windows_input(windows, rules)
    tools = Path(toolkit) / "tools"
    if not (tools / "gdrom.py").is_file():
        raise ValueError("Missing disc reader")
    sys.path.insert(0, str(tools))
    try:
        import gdrom
    finally:
        sys.path.pop(0)
    with tempfile.TemporaryDirectory(prefix=".hd-", dir=parent) as scratch:
        work = Path(scratch)
        stage = work / "pack"
        stage.mkdir()
        binary = compile_helper(work, compiler)
        detail = None
        if windows:
            print("Selecting higher-detail Windows originals...", flush=True)
            detail = {}

            def collect(name, w, h, rgba):
                detail[name] = (w, h, rgba)

            art.build_pack(Path(disc), windows, work / "detail", toolkit=toolkit,
                           detail_only=True, on_image=collect)
        with gdrom.open_image(str(disc)) as image:
            result = _write(image, stage, rules, binary, detail)
        if result != verify(stage, pc=detail is not None) or os.path.lexists(out):
            raise ValueError("HD verification failed or the destination changed")
        stage.rename(out)
    print(f"HD pack ready. {result.written_images} textures including {result.higher_source} PC matches.", flush=True)
    return result
