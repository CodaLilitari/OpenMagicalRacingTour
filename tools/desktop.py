"""Local, single-request bridge between the optional Windows window and the setup library."""
from __future__ import annotations

from dataclasses import asdict
import json
from pathlib import Path
import shutil
import subprocess
import sys

import build_dc as bd
import disc_inputs
import movie_room
import setup_player as setup


WINDOWS = {
    ".iso": (605708288, "414dde0c9dd7b81de990f2dc6863dd9ecbfdd7dbd5e55d8ecd4558e06e9af3e3"),
    ".pkr": (35151898, "2c0a6fe4353241fd73de77926899b573678bd665ed650ef6f8bf7ed927e4edba"),
}


def verify_pc(path):
    if not path:
        raise ValueError("Choose your UK Windows image or LEVEL.PKR to add Windows artwork.")
    source = Path(path).resolve(strict=True)
    expected = WINDOWS.get(source.suffix.lower())
    if (not expected or not source.is_file() or source.stat().st_size != expected[0]
            or bd.file_hash(source) != expected[1]):
        raise ValueError("Windows artwork needs the UK disc or its original LEVEL.PKR. Your files are unchanged.")
    return source


def inspect(folder, *, verify=False):
    folder = Path(folder).resolve(strict=True)
    meta, settings = setup.load(folder)
    packs = setup.packs(meta)
    source = setup.disc_path(folder)
    if source == folder / "tracks":
        receipt = setup.checked_file(folder, "tracks/omrt-tracks.json")
        for row in disc_inputs.EXPECTED_TOC:
            i, kind, lba, n, name = row.split()
            rel = f"track{int(i):02d}.raw" if kind == "audio" else name
            size = int(n) * (2352 if kind == "audio" else 2048)
            if setup.checked_file(source, rel).stat().st_size != size:
                raise ValueError(f"Installed track {i} is incomplete. Keep your saves and set up in a new folder.")
        toc = setup.checked_file(source, "disc.toc").read_text(encoding="ascii")
        if [line for line in toc.splitlines() if line and not line.startswith("#")] != disc_inputs.EXPECTED_TOC:
            raise ValueError("The installed disc layout differs from US V1.001.")
        if verify:
            print("Checking all 19 tracks...", flush=True)
            saved = json.loads(receipt.read_text(encoding="utf8"))
            if disc_inputs._tracks(source, fresh=False) != saved["tracks_sha256"]:
                raise ValueError("Installed track hashes changed. Preserve your saves and use a new install folder.")
    elif not source.is_file():
        raise ValueError("This direct installation needs the original image at its saved location.")
    counts = {}
    for name, subdir in packs.items():
        rows = setup.checked_file(folder, subdir + "/manifest.tsv").read_text(encoding="utf8").splitlines()[1:]
        if not rows:
            raise ValueError("Installed artwork manifest is empty")
        counts[name] = len(rows)
        if verify and name in setup.hd_recipe.PROFILES:
            setup.hd_recipe.verify(folder / subdir, pc=name == "hd-pc")
        elif verify:
            for row in rows:
                f = row.split("\t", 1)[0]
                if "/" in f or "\\" in f or not f.endswith(".png"):
                    raise ValueError("Unexpected texture record")
                if setup.checked_file(folder, subdir + "/" + f).stat().st_size < 40:
                    raise ValueError("An installed texture is incomplete")
    restored = (folder / setup.sound_pack.RESTORED).is_file()
    if verify and restored:
        setup.sound_pack.verify(setup.checked_file(folder, setup.sound_pack.RESTORED))
    viewer = movie_room.PROGRAM in meta["sha256"]
    if viewer and verify:
        movie_room.check_program(folder, meta)
    return dict(installed=True, folder=str(folder), settings=asdict(settings), packs=counts, movie_room=viewer,
                restored=restored, pc_sound=setup.sound_pack.PC_NAME in meta["sha256"],
                version=meta["version"], extracted=source == folder / "tracks")


def request(data):
    cmd = data["action"]
    if cmd.startswith("update-"):
        import updates
        updater = updates.Updater(bd.ROOT, setup.VERSION)
        try:
            return updater.run(cmd, data.get("mode", ""), data.get("tag", ""), data.get("digest", ""))
        except (OSError, KeyError, ValueError) as exc:
            if isinstance(exc, ValueError):
                raise
            raise ValueError("Could not reach the release or write the update. Your current files are unchanged.") from exc
    folder = data.get("folder")
    if not folder and cmd == "status":
        folder = setup.last_player() or bd.ROOT.parent / ("MagicalRacing-" + setup.VERSION)
    if not folder or not Path(folder).is_absolute():
        raise ValueError("Choose an absolute player folder")
    dest = Path(folder)
    if cmd in ("status", "verify"):
        if cmd == "status" and not (dest / setup.MANAGED).is_file():
            return dict(installed=False, folder=str(dest), settings=asdict(setup.Settings()), packs={})
        return inspect(dest, verify=cmd == "verify")
    if cmd == "movie":
        try:
            movie_room.watch(dest, data.get("film"))
        except subprocess.CalledProcessError as exc:
            raise ValueError("Could not play this movie. Check the player files in Setup.") from exc
        return inspect(dest)
    if cmd not in ("create", "save"):
        raise ValueError("Unknown setup request")
    settings = setup.Settings(**data["settings"]).validate()
    source = data.get("windows")
    if cmd == "create":
        if not data.get("disc"):
            raise ValueError("Choose your Dreamcast CHD or GDI first.")
        if settings.textures in setup.hd_recipe.PC_PROFILES or source:
            print("Checking your Windows disc...", flush=True)
            source = verify_pc(source)
        disc = Path(data["disc"]).resolve(strict=True)
        if (disc.suffix.lower() not in (".chd", ".gdi") and not setup.from_tracks(disc)) or not disc.is_file():
            raise ValueError("Choose your Dreamcast CHD, GDI or an installed player's tracks/disc.toc.")
        if disc.suffix.lower() == ".gdi":
            rows = disc_inputs.gdi_rows(disc)
            if len(rows) != len(disc_inputs.EXPECTED_TOC):
                raise ValueError("This edition needs the 19-track Dreamcast US V1.001 GDI.")
        elif not setup.from_tracks(disc):
            with disc.open("rb") as f:
                if f.read(8) != b"MComprHD":
                    raise ValueError("This file does not have a CHD header. Choose your original Dreamcast disc image.")
        parent = bd.external_folder(dest.parent)
        if shutil.disk_usage(parent).free < (3 << 30):
            raise ValueError("Choose a drive with at least 3 GiB free.")
        try:
            setup.create(disc, dest, settings, tracks=True, windows=source, bundled=True,
                         copy_cards=data.get("copy_cards") is True)
        except subprocess.CalledProcessError as exc:
            if any(str(a).lower().endswith("dcdisc.py") for a in exc.cmd):
                raise ValueError("Disc extraction failed. Check your US V1.001 image and free space. See Details.") from exc
            raise ValueError("Player build failed. Check the extracted setup folder and open Details.") from exc
    else:
        existing = inspect(dest)
        if ((settings.textures != "dreamcast" and settings.textures not in existing["packs"]) or
                (setup.sound_pack.is_disc(source) and not existing["pc_sound"] and existing["version"] != "v0.1.0")):
            if source or settings.textures != "hd":
                print("Checking your Windows disc...", flush=True)
                source = verify_pc(source)
            setup.add_art(dest, source, settings)
        elif asdict(settings) != existing["settings"]:
            setup.configure(dest, settings)
    result = inspect(dest)
    try:
        setup.remember(dest)
    except (OSError, ValueError) as exc:
        result["warning"] = f"Choose your player folder next time. {exc}"
    return result


def main():
    try:
        data = json.loads(sys.stdin.buffer.readline(65537).decode("utf-8-sig"))
        result = request(data)
        print("OMRT_RESULT " + json.dumps(result, ensure_ascii=True), flush=True)
        return 0
    except Exception as exc:
        print("OMRT_ERROR " + json.dumps(str(exc), ensure_ascii=True), flush=True)
        return 1


if __name__ == "__main__":
    sys.exit(main())
