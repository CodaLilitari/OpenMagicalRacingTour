#!/usr/bin/env python3
"""Verify a controller recording on a local desktop player. See docs/replays.md."""
from __future__ import annotations

import argparse
import hashlib
import json
from pathlib import Path
import re
import subprocess
import sys

from race_driver import Driver, checked
from build_dc import external_folder, file_hash

DIGEST = re.compile(r"[0-9a-f]{64}")
SUMMARY = re.compile(r"katana-recomp: (\d+) frames, (\d+) render requests \((\d+) drawn, "
                     r"(\d+) without a scene\).*?(\d+) dropped, (\d+) unsupported")
GRAPHICS = re.compile(r"katana-recomp: (OpenGL [^\n]*?), \d+ x \d+")
PACK = re.compile(r"texture pack: (\d+) textures drawn from it, (\d+) images read \((\d+) could not be\)")


def require(condition, msg):
    if not condition:
        raise ValueError(msg)


def read_route(path):
    require(path.stat().st_size <= 512000, "oversize recording")
    route = json.loads(path.read_text(encoding="utf-8"))
    required = {"schema", "name", "description", "level", "events", "summary", "card"}
    require(isinstance(route, dict) and set(route) == required and route["schema"] == 1, "unexpected recording")
    for key in ("name", "level"):
        require(isinstance(route[key], str) and re.fullmatch("[a-z0-9_-]{1,32}", route[key]), "invalid route name")
    require(isinstance(route["description"], str) and len(route["description"]) <= 144, "invalid description")
    require(route["card"] is None or isinstance(route["card"], str) and DIGEST.fullmatch(route["card"]),
            "expected a VMU hash or null")
    require(isinstance(route["events"], list) and 0 < len(route["events"]) <= 20000, "bad event count")
    total, last, pictures = 1, 0, 0
    for row in route["events"]:
        require(isinstance(row, list) and len(row) in (3, 4), "expected a step or a picture")
        if len(row) == 3:
            count, p1, p2 = row
            total += checked(count, 1, 7200)
            checked(p1, 0, 262143)
            checked(p2, 0, 262143)
            require(total <= 120000, "recording exceeds the frame budget")
        else:
            kind, frame, renders, digest = row
            require(kind == "shot" and type(frame) is int and frame == total and frame > last,
                    "invalid picture order")
            checked(renders, 0, 1000000)
            require(isinstance(digest, str) and DIGEST.fullmatch(digest), "bad picture hash")
            last, pictures = frame, pictures + 1
    counts = route["summary"]
    require(0 < pictures <= 500 and isinstance(counts, list) and len(counts) == 6
            and all(type(n) is int and n >= 0 for n in counts) and counts[0] == total
            and counts[1] == counts[2] + counts[3], "inconsistent totals")
    return route


def drive(session, route, *, folder=None, checkpoint=None, renewed=None):
    """Run from boot to the end or through one numbered shot. Keep the session open.
    With a list for `renewed`, put the same steps there with this player's own pictures."""
    same, different, active, peaks = 0, [], 0, set()
    telemetry = hashlib.sha256()
    target = route["name"]
    state = session.state()
    require(state["frame"] == 1, "unexpected initial frame")
    if checkpoint is not None:
        checked(checkpoint, 1, sum(len(event) == 4 for event in route["events"]))
    for event in route["events"]:
        if len(event) == 3:
            prev = state["frame"]
            state = session.step(*event)
            require(state["frame"] == prev + event[0], "player advanced by an unexpected number of frames")
            if renewed is not None:
                renewed.append(event)
            game = state["game"]
            if game.get("active"):
                active += 1
                peaks.add(game["course"])
                telemetry.update(json.dumps([state["frame"], state["renders"], game],
                                            sort_keys=True, separators=(",", ":")).encode("ascii") + b"\n")
        else:
            state, frame = session.shot()
            _, f, r, expected = event
            digest = file_hash(frame)
            if renewed is not None:
                renewed.append(["shot", state["frame"], state["renders"], digest])
            else:
                require((state["frame"], state["renders"]) == (f, r), f"{target} diverged at frame {f}")
            if digest == expected:
                same += 1
            else:
                different.append(f)
            if folder is not None:
                (folder / f"frame-{f:06d}.ppm").write_bytes(frame.read_bytes())
            if checkpoint == same + len(different):
                break
    return state, {"name": target, "images_equal": same, "images_changed": different,
                   "samples": active, "race_sha256": telemetry.hexdigest(), "courses": sorted(peaks)}


def renew(route, events, counts, card, path):
    """Write a recording of the same buttons with what this player made of them."""
    renewed = {**route, "events": events, "summary": counts, "card": card}
    with path.open("x", encoding="utf-8", newline="\n") as f:
        f.write(json.dumps(renewed, separators=(",", ":"), ensure_ascii=False) + "\n")
    return read_route(path)


def play(route, args):
    target = route["name"]
    folder, renewed = None, [] if args.renew else None
    if args.keep_frames:
        folder = external_folder(args.keep_frames) / target
        folder.mkdir(exist_ok=False)
    with Driver(args.player, args.disc, args.scratch, card=bool(route["card"]), coach=args.coach,
                pack=args.textures, wide=args.wide, original_sight=True, scale=args.scale, msaa=args.msaa,
                clear_picture=args.clear_picture, sound_check=args.sound_check, hd_movies=args.hd_movies,
                hd_sound=args.hd_sound, sound_pack=args.sound_pack) as session:
        _, results = drive(session, route, folder=folder, renewed=renewed)
        log = session.finish()
        card = file_hash(session.unit / "A1.bin") if route["card"] else None
    counts = SUMMARY.findall(log)
    require(counts, f"{target} no render totals")
    counts = list(map(int, counts[-1]))
    if args.renew:
        path = args.renew / f"{target}.json"
        route = renew(route, renewed, counts, card, path)
        results["route_sha256"] = file_hash(path)
    require(card == route["card"], f"{target} VMU result changed")
    require(counts == route["summary"], f"{target} render totals changed")
    levels = [s.lower() for s in re.findall(r'files: open "([^"]+)\.ddc"', log, re.I)]
    require(route["level"] in levels, f"{target} expected course did not load")
    peaks = results.pop("courses")
    require(results["samples"] > 0 and len(peaks) == 1, f"{target} missing or ambiguous race telemetry")
    pack = PACK.findall(log)
    if args.textures:
        require(pack and int(pack[-1][0]) and not int(pack[-1][2]), "no pack use or failed texture reads")
    if args.clear_picture:
        require("clear picture active" in log, "no final picture pass")
    if args.sound_check or args.hd_sound or args.sound_pack:
        meter = re.search(r"offline sound: (\d+) Hz, (\d+) frames, (\d+) active, (\d+) at rail, peak (\d+)", log)
        require(meter, "missing audio check")
        hz, samples, active, clipped, peak = map(int, meter.groups())
        enhanced = args.hd_sound or bool(args.sound_pack)
        require(hz == (48000 if enhanced else 44100) and active > 0, "silent or wrong rate")
        require(not enhanced or clipped == 0, "HD sound reached a digital rail")
        found = re.search(r"audio matches: (\d+) bank starts, (\d+) stream pages", log)
        require(found, "no sound report")
        starts, pages = map(int, found.groups())
        if args.sound_pack:
            require(starts > 0 and "invalid or missing sound pack" not in log, "sound bank was not used")
        results["audio"] = dict(hz=hz, frames=samples, active=active, clipped=clipped, peak=peak,
                                bank_starts=starts, stream_pages=pages)
    graphics = GRAPHICS.search(log)
    return {**results, "summary": route["summary"], "card_sha256": route["card"], "course": peaks[0],
            "pack": list(map(int, pack[-1])) if pack else None, "graphics": graphics[1] if graphics else None}


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("player", type=Path)
    p.add_argument("disc", type=Path)
    p.add_argument("routes", nargs="+", type=Path, help="recordings in JSON format or a directory of them")
    p.add_argument("--scratch", required=True, type=Path, help="external work folder")
    p.add_argument("--report", type=Path, help="new output file outside Git")
    p.add_argument("--keep-frames", type=Path, help="private parent for new per-case folders outside Git")
    p.add_argument("--compare", type=Path, help="require identical live observations to a prior report")
    p.add_argument("--timing-only", action="store_true", help="still count pixel differences, allow them in this run")
    p.add_argument("--renew", type=Path, help="new folder outside Git: write the recordings with this player's own "
                   "pictures and counters. A strict run needs pictures from the same graphics driver")
    p.add_argument("--coach", action="store_true")
    p.add_argument("--wide", action="store_true")
    p.add_argument("--scale", type=int, default=1)
    p.add_argument("--msaa", type=int, default=0)
    p.add_argument("--textures", type=Path)
    p.add_argument("--clear-picture", action="store_true", help="Capture the actual filtered window, use --timing-only")
    p.add_argument("--sound-check", action="store_true", help="Check audio without playing or exporting it")
    p.add_argument("--hd-movies", action="store_true")
    p.add_argument("--hd-sound", action="store_true")
    p.add_argument("--sound-pack", type=Path, help="Enable HD audio with this local bank")
    args = p.parse_args()
    if args.report:
        external_folder(args.report.parent)
        require(not args.report.exists() and not args.report.is_symlink(), "choose a fresh report file")
    if args.renew:
        args.renew = external_folder(args.renew)
        require(not any(args.renew.iterdir()) and not args.compare, "--renew needs a new folder and no --compare")
    paths = [p for d in args.routes for p in (sorted(d.glob("*.json")) if d.is_dir() else [d])]
    require(0 < len(paths) <= 100, "select 1 to 100 routes")
    data = [(read_route(path), file_hash(path)) for path in paths]
    require(len({r["name"] for r, _ in data}) == len(data), "repeated route")
    reference = {}
    if args.compare:
        prev = json.loads(args.compare.read_text(encoding="utf8"))
        require(prev["schema"] == 1 and prev["strict"] and prev["passed"], "use a successful strict reference")
        reference = {r["name"]: r for r in prev["results"]}
        require(len(reference) == len(prev["results"]), "duplicate reference cases")
    records, passed = [], True
    for route, checksum in data:
        result = play(route, args)
        result.setdefault("route_sha256", checksum)
        if args.compare:
            ref = reference.get(result["name"])
            require(ref and all(result[k] == ref[k] for k in ("race_sha256", "samples", "route_sha256")),
                    f"{result['name']} race telemetry or controller inputs changed")
        if result["images_changed"] and not args.timing_only and not args.renew:
            passed = False
        records.append(result)
        print(f"{route['name']} | {result['samples']} active samples | {result['images_equal']} identical, "
              f"{len(result['images_changed'])} different images | timing and saves OK", flush=True)
    if args.report:
        with args.report.open("x", encoding="utf-8") as f:
            json.dump({"schema": 1, "strict": not args.timing_only and not args.renew, "passed": passed,
                       "player_sha256": file_hash(args.player), "results": records}, f, indent=2)
            f.write("\n")
    return 0 if passed else 1


if __name__ == "__main__":
    try:
        sys.exit(main())
    except (ValueError, KeyError, TypeError, OSError, RuntimeError, subprocess.SubprocessError) as exc:
        sys.exit(f"replay: {exc}")
