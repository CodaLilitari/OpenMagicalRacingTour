#!/usr/bin/env python3
"""Verify VMU memory unit saving, overwriting, and reloading for Magical Racing Tour (US V1.001).

Runs three isolated processes against a single temporary VMU folder (KR_MAPLE_MEMORY):
  1. Fresh VMU (A1.bin created): New Adventure Game (Amanda Sparkle, initials BCD) -> Park Map ->
     Pause -> Save Game -> Slot 0. Checks Maple bus writes, VMU filesystem layout, VMS CRC-16,
     header descriptions, slot 0 payload, and pinned SHA-256 digests.
  2. Reload & overwrite: second fresh process loads BCD 0%, adjusts Sound/Music options on the
     Park Map pause menu, and overwrites Slot 0 (OVERWRITE SAVED GAME? -> YES). Checks updated
     slot fields, valid CRC-16, and pinned overwrite digests.
  3. Read-only reload: third fresh process loads the updated BCD 0% save and opens Options.
     Checks that only block reads occur on the bus and A1.bin is completely unchanged.

With --native, asserts zero storage frames crossed the Maple bus and checks KR_LOG_BACKUP output.
No game data or VMU images are written inside the repository.
"""

from __future__ import annotations

import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import struct
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[1]
KNOWN_FILES = ROOT / "data/known-files.json"
REFERENCE = ROOT / "data/saves-us-v1.001.json"

BASE = 0x8C010000
BLOCK = 512
FILE_NAME_ADDR = 0x8C0F750C      # "WDWORLDQ_MRT"
UNIT_TEXT_ADDR = 0x8C0F74D4      # "WDworldquest:MRT"
CONSOLE_TEXT_ADDR = 0x8C0F74E8   # "Walt Disney World Quest:MRT     "
SLOT_MAGIC = 0xABACABCD
VMS_HEADER_BYTES = 128 + 512     # 128-byte header + 1 x 512-byte icon
EXPECTED_PAYLOAD_LEN = 1536      # 3 x 512-byte Adventure/Best-Times slots

# Cycles for each phase (200 MHz virtual SH-4 clock -> 3,333,333.3 cycles/frame at 60 Hz)
CREATE_CYCLES = 9_500_000_000    # frame 2850
OVERWRITE_CYCLES = 8_500_000_000 # frame 2550
RELOAD_CYCLES = 5_500_000_000    # frame 1650

# Once a slot has passed the game's own check and its options are in place, the game asks this routine how much
# progress to copy. At that moment the options are in its memory: music, effects and voice, and the character.
LOADED = "8c08d060"
LOADED_OPTIONS, LOADED_CHARACTER = "8c13b6a4", "8c13ba28"

# Phase 1: Boot -> skip VLOGO -> skip Main St -> Title -> Adventure -> New Game (VMU detected, skips
# "NO MEMORY CARD PRESENT") -> skip VINTRO -> Down (Amanda Sparkle) -> initials BCD -> OK ->
# Status 0% -> Park Map -> Start -> Down (SAVE GAME) -> A -> A (Slot 0) -> A (OKAY).
CREATE_SCRIPT = (
    "350:0008,360:0000,"
    "520:0008,530:0000,"
    "820:0008,830:0000,"
    "900:0004,910:0000,"
    "980:0004,990:0000,"
    "1180:0008,1190:0000,"
    "1320:0020,1330:0000,"
    "1360:0004,1370:0000,"
    "1440:0080,1450:0000,"
    "1470:0004,1480:0000,"
    "1500:0080,1510:0000,"
    "1530:0004,1540:0000,"
    "1560:0080,1570:0000,"
    "1590:0004,1600:0000,"
    "1640:0004,1650:0000,"
    "1760:0004,1770:0000,"
    "1860:0008,1870:0000,"
    "1910:0020,1920:0000,"
    "1960:0004,1970:0000,"
    "2080:0004,2090:0000,"
    "2220:0004,2230:0000,"
    "2360:0004,2370:0000"
)

# Phase 2: Load BCD 0% -> Park Map -> Pause -> Options -> lower Sound twice & Music once -> B ->
# Save Game -> Slot 0 -> Up (YES to overwrite) -> A -> OKAY.
OVERWRITE_SCRIPT = (
    "350:0008,360:0000,"
    "520:0008,530:0000,"
    "820:0008,830:0000,"
    "900:0004,910:0000,"
    "970:0020,980:0000,"
    "1010:0004,1020:0000,"
    "1120:0004,1130:0000,"
    "1240:0004,1250:0000,"
    "1340:0008,1350:0000,"
    "1390:0020,1400:0000,"
    "1430:0020,1440:0000,"
    "1480:0004,1490:0000,"
    "1560:0040,1570:0000,"
    "1600:0040,1610:0000,"
    "1650:0020,1660:0000,"
    "1700:0040,1710:0000,"
    "1760:0002,1770:0000,"
    "1820:0010,1830:0000,"
    "1880:0004,1890:0000,"
    "2000:0004,2010:0000,"
    "2080:0010,2090:0000,"
    "2130:0004,2140:0000,"
    "2280:0004,2290:0000"
)

# Phase 3: Fresh process loads updated BCD 0% and opens Options (read-only on VMU).
RELOAD_SCRIPT = (
    "350:0008,360:0000,"
    "520:0008,530:0000,"
    "820:0008,830:0000,"
    "900:0004,910:0000,"
    "970:0020,980:0000,"
    "1010:0004,1020:0000,"
    "1120:0004,1130:0000,"
    "1240:0004,1250:0000,"
    "1340:0008,1350:0000,"
    "1390:0020,1400:0000,"
    "1430:0020,1440:0000,"
    "1480:0004,1490:0000"
)

BACKUP = re.compile(r"^backup: drive (\d) (\w+)(?: (\S+) (\d+) blocks)? -> ([0-9a-f]{8})$", re.MULTILINE)
FRAME = re.compile(
    r"^maple: frame (\d+) to (\w\w) command (\w\w) words (\d+)(?: (\w{8}))?(?: (\w{8}))? -> (\w\w|none)",
    re.MULTILINE,
)


def expected_boot_hash() -> str:
    builds = json.loads(KNOWN_FILES.read_text(encoding="utf-8"))["builds"]
    return next(b["boot_file"]["sha256"] for b in builds if b["id"] == "dreamcast-us")


def verify_inputs(boot_path: Path, tracks_path: Path) -> bytes:
    if not boot_path.is_file():
        raise ValueError(f"boot executable not found: {boot_path}")
    if not (tracks_path / "disc.toc").is_file():
        raise ValueError(f"tracks folder missing disc.toc: {tracks_path}")
    boot = boot_path.read_bytes()
    actual = hashlib.sha256(boot).hexdigest()
    expected = expected_boot_hash()
    if actual != expected:
        raise ValueError(f"unexpected boot SHA-256 {actual}, expected US V1.001 {expected}")
    return boot


def text_at(boot: bytes, address: int) -> str:
    data = boot[address - BASE:address - BASE + 64]
    return data.split(b"\0", 1)[0].decode("ascii")


def vms_crc16(data: bytes) -> int:
    """Standard Dreamcast VMS CRC-16 (polynomial 0x1021, init 0, over header+icon+payload with CRC zeroed)."""
    crc = 0
    for byte in data:
        crc ^= byte << 8
        for _ in range(8):
            if crc & 0x8000:
                crc = ((crc << 1) ^ 0x1021) & 0xFFFF
            else:
                crc = (crc << 1) & 0xFFFF
    return crc


def run(runner: Path | str, boot: Path, tracks: Path, units: Path, cycles: int, script: str, **extra: str) -> str:
    """Run one headless child in a fresh temporary working directory after resolving relative paths."""
    runner_arg: Path | str = runner
    if isinstance(runner, Path):
        if runner.is_file() or runner.parent != Path("."):
            runner_arg = runner.resolve(strict=True)
    else:
        p = Path(runner)
        if p.is_file() or p.parent != Path("."):
            runner_arg = p.resolve(strict=True)
    boot = Path(boot).resolve(strict=True)
    tracks = Path(tracks).resolve(strict=True)
    units = Path(units).resolve(strict=True)

    env = {k: v for k, v in os.environ.items() if not k.upper().startswith("KR_")}
    env.update(
        KR_DISC=str(tracks),
        KR_CYCLES=str(cycles),
        KR_TIMEOUT="300",
        KR_MAPLE_SCRIPT=script,
        KR_MAPLE_MEMORY=str(units),
        KR_LOG_MAPLE="1",
        KR_LOG_BACKUP="1",
        **extra,
    )
    with tempfile.TemporaryDirectory(prefix="omrt-saves-run-") as tmp:
        result = subprocess.run(
            [str(runner_arg), str(boot)],
            env=env,
            cwd=tmp,
            capture_output=True,
            text=True,
            errors="replace",
            timeout=360,
        )
    log = result.stdout + result.stderr
    if result.returncode or "cycle target at virtual cycle" not in log:
        raise RuntimeError(f"runner exited with status {result.returncode}\n{log[-3000:]}")
    return log


def unit_requests(log: str) -> list[tuple[int, str, int, int, str]]:
    """Storage frames to port A socket 1: (frame, command, block, phase, reply)."""
    out = []
    for frame, to, command, _words, _fn, location, reply in FRAME.findall(log):
        if to != "01" or command not in ("0B", "0C", "0D") or not location:
            continue
        where = int(location, 16)
        out.append((int(frame), command, where & 0xFFFF, (where >> 16) & 0xFF, reply))
    return out


def storage_frames(log: str) -> list[str]:
    """Frames targeting any VMU's storage function (0x0A..0x0D)."""
    return [
        frame
        for frame, to, command, *_ in FRAME.findall(log)
        if (int(to, 16) & 0x3F) in (1, 2) and command in ("0A", "0B", "0C", "0D")
    ]


def operations(log: str) -> list[tuple[int, str, str | None, int | None, int]]:
    """Operations reported by Katana's native backup library (KR_LOG_BACKUP=1)."""
    return [
        (int(d), what, name or None, int(blocks) if blocks else None, int(result, 16))
        for d, what, name, blocks, result in BACKUP.findall(log)
    ]


def parse_slot(slot: bytes) -> dict:
    """Decode one 512-byte Magical Racing Tour save slot from WDWORLDQ_MRT's payload."""
    if len(slot) != 512:
        raise ValueError(f"slot must be 512 bytes, got {len(slot)}")
    active, slot_crc = struct.unpack_from("<HH", slot, 0)
    magic = struct.unpack_from("<I", slot, 0x18)[0]
    if not active:
        return dict(active=False)
    # the game's own check when it loads a save. The outer VMS CRC is
    # intentionally stale after an overwrite. This inner sum must still match.
    computed = sum(struct.unpack_from("<456b", slot, 4)) & 0xFFFF
    if computed != slot_crc:
        raise ValueError(f"invalid save slot checksum: stored {slot_crc:#06x}, expected {computed:#06x}")
    version, = struct.unpack_from("<I", slot, 4)
    if magic != SLOT_MAGIC or version != 9 or slot[0x0C:0x10] != slot[0x1C8:0x1CC]:
        raise ValueError("invalid active save slot magic, version or duplicated random token")
    sfx, music, voice, opt_flags = slot[0x10:0x14]
    char_id = slot[0x15]
    initials = slot[0x1C:0x20].split(b"\0", 1)[0].decode("ascii", errors="replace")
    # mc_cb_save writes 424 bytes from kt + 0x28c at slot + 0x20.
    # The words at both ends are global. Each track begins with flags.
    track_flags = [struct.unpack_from("<I", slot, 0x24 + i * 32)[0] for i in range(13)]

    def record(offset):
        name, minute, second, tenth = struct.unpack_from("<4sBBB", slot, offset)
        return dict(initials=name.split(b"\0", 1)[0].decode("ascii", errors="replace"),
                    time=f"{minute}:{second:02d}.{tenth}")

    best_times = []
    for i in range(13):
        base = 0x28 + i * 32
        best_times.append(dict(races=[record(base + j * 7) for j in range(3)],
                               lap=record(base + 21)))
    return dict(
        active=True,
        slot_crc=slot_crc,
        sfx=sfx,
        music=music,
        voice=voice,
        opt_flags=opt_flags,
        char_id=char_id,
        initials=initials,
        completion_percent=slot[0x14],
        unlocked_mask=struct.unpack_from("<I", slot, 0x20)[0],
        track_flags=track_flags,
        best_times=best_times,
        progress_flags=struct.unpack_from("<I", slot, 0x1C4)[0],
        progress_sha256=hashlib.sha256(slot[0x20:0x1C8]).hexdigest(),
    )


def read_unit(image: bytes, boot: bytes, *, verify_vms_crc: bool = True) -> dict:
    """Validate a 128 KiB VMU image and decode Magical Racing Tour's WDWORLDQ_MRT save file."""
    if len(image) != 256 * BLOCK or image[255 * BLOCK:255 * BLOCK + 16] != b"\x55" * 16:
        raise ValueError("the unit is not a formatted 128 KiB VMU image")
    root = image[255 * BLOCK:]
    fat_at, _fat_size, dir_at, dir_size = struct.unpack_from("<HHHH", root, 0x46)
    fat = struct.unpack_from("<256H", image, fat_at * BLOCK)
    entries = []
    for b in range(dir_at, dir_at - dir_size, -1):
        for i in range(BLOCK // 32):
            entry = image[b * BLOCK + 32 * i:b * BLOCK + 32 * (i + 1)]
            if any(entry):
                entries.append(entry)
    if len(entries) != 1:
        raise ValueError(f"{len(entries)} files on the unit, expected WDWORLDQ_MRT alone")
    entry = entries[0]
    kind, protect, first = entry[0], entry[1], struct.unpack_from("<H", entry, 2)[0]
    name = entry[4:16].split(b"\0", 1)[0].decode("ascii", errors="replace")
    size, header = struct.unpack_from("<HH", entry, 0x18)
    expected_name = text_at(boot, FILE_NAME_ADDR)
    if kind != 0x33 or protect or header or name != expected_name or size != 5:
        raise ValueError(f"unexpected directory entry: name={name!r} kind=0x{kind:02x} size={size}")

    chain, block = [], first
    while block != 0xFFFA and len(chain) <= 256:
        chain.append(block)
        block = fat[block]
    if len(chain) != size:
        raise ValueError(f"FAT chain has {len(chain)} blocks, directory says {size}")

    data = b"".join(image[b * BLOCK:(b + 1) * BLOCK] for b in chain)
    unit_text = data[0:16].split(b"\0", 1)[0].decode("ascii", errors="replace")
    console_text = data[16:48].split(b"\0", 1)[0].decode("ascii", errors="replace")
    app_id = data[48:64].split(b"\0", 1)[0].decode("ascii", errors="replace")
    if unit_text != text_at(boot, UNIT_TEXT_ADDR) or console_text != text_at(boot, CONSOLE_TEXT_ADDR):
        raise ValueError(f"unexpected VMS descriptions: {unit_text!r}, {console_text!r}")
    if app_id != expected_name:
        raise ValueError(f"unexpected VMS app ID: {app_id!r}")

    icons, anim_spd, eyecatch, stored_crc, payload_len = struct.unpack_from("<HHHHI", data, 64)
    if icons != 1 or eyecatch != 0 or payload_len != EXPECTED_PAYLOAD_LEN:
        raise ValueError(f"unexpected VMS header geometry: icons={icons} eyecatch={eyecatch} payload={payload_len}")
    crc_buf = bytearray(data[:VMS_HEADER_BYTES + payload_len])
    crc_buf[0x46] = 0
    crc_buf[0x47] = 0
    calc_crc = vms_crc16(bytes(crc_buf))
    if verify_vms_crc and calc_crc != stored_crc:
        raise ValueError(f"VMS CRC-16 mismatch: stored 0x{stored_crc:04x}, computed 0x{calc_crc:04x}")

    payload = data[VMS_HEADER_BYTES:VMS_HEADER_BYTES + payload_len]
    slots = [parse_slot(payload[i * 512:(i + 1) * 512]) for i in range(3)]
    stamp = entry[0x10:0x18].hex()
    return dict(
        name=name,
        blocks=chain,
        stamp=stamp,
        unit_text=unit_text,
        console_text=console_text,
        crc=stored_crc,
        calc_crc=calc_crc,
        slots=slots,
        data_sha256=hashlib.sha256(data).hexdigest(),
    )


def verify_write_bus(log: str, blocks: list[int], native: bool) -> str:
    if native:
        if storage_frames(log):
            raise ValueError(f"native backup build sent {len(storage_frames(log))} storage frames over Maple")
        ops = operations(log)
        if (0, "save", "WDWORLDQ_MRT", len(blocks), 0) not in ops:
            raise ValueError(f"native backup log missing successful save: {ops}")
        return "native backup, 0 bus storage frames"
    reqs = unit_requests(log)
    writes = [r for r in reqs if r[1] == "0C"]
    stored = [r[2] for r in reqs if r[1] == "0D" and r[4] == "07"]
    if any(r[4] != "07" for r in writes) or len(writes) != 4 * len(stored) or operations(log):
        raise ValueError(f"Maple block write sequence malformed: {len(writes)} writes, {len(stored)} commits")
    meta = [b for b in stored if b not in blocks]
    if sorted(set(stored) - set(meta)) != sorted(blocks):
        raise ValueError(f"committed blocks {stored} do not match file blocks {blocks}")
    return f"committed blocks {blocks[0]}..{blocks[-1]} + metadata {', '.join(map(str, meta))}"


def verify_native_reload(log: str, slot: dict) -> None:
    if storage_frames(log):
        raise ValueError("native reload sent storage frames over Maple")
    ops = operations(log)
    if not any(d == 0 and what == "load" and name == "WDWORLDQ_MRT" and result == 0
               for d, what, name, _, result in ops):
        raise ValueError(f"native reload missing successful load from A1: {ops}")
    if any(op[1] in ("save", "delete", "format") for op in ops):
        raise ValueError("native reload attempted a write")
    applied = {}
    for address, words in re.findall(rf"vec \d+ pc={LOADED} .* address=(\w+) words=([\w,]+)$", log, re.MULTILINE):
        applied[address] = [int(word, 16) for word in words.split(",")]             # the last time counts
    expected = {LOADED_OPTIONS: [slot[key] for key in ("music", "sfx", "voice")], LOADED_CHARACTER: [slot["char_id"]]}
    if any(applied.get(address, [])[:len(values)] != values for address, values in expected.items()):
        raise ValueError(f"reloaded game values do not match slot {expected}: {applied}")


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("runner", type=Path, help="patched kr_headless executable")
    parser.add_argument("boot", type=Path, help="US V1.001 1ST_READ.BIN")
    parser.add_argument("tracks", type=Path, help="directory produced by dcdisc.py tracks")
    parser.add_argument("--native", action="store_true",
                        help="runner uses Katana's native backup library (no storage frames over Maple)")
    args = parser.parse_args()
    try:
        boot = verify_inputs(args.boot, args.tracks)
        ref = json.loads(REFERENCE.read_text(encoding="utf-8"))
        with tempfile.TemporaryDirectory(prefix="omrt-saves-") as tmp:
            units = Path(tmp)

            # 1. Fresh VMU: create WDWORLDQ_MRT with Amanda Sparkle (char_id=2), initials "bcd".
            log1 = run(args.runner, args.boot, args.tracks, units, CREATE_CYCLES, CREATE_SCRIPT)
            if f"memory unit in port A, socket 1: {units}/A1.bin (new)" not in log1:
                raise ValueError("runner did not create a new A1.bin memory unit")
            img1 = (units / "A1.bin").read_bytes()
            save1 = read_unit(img1, boot)
            how1 = verify_write_bus(log1, save1["blocks"], args.native)
            s0 = save1["slots"][0]
            if not s0["active"] or s0["initials"] != "bcd" or s0["char_id"] != 2:
                raise ValueError(f"unexpected slot 0 after create: {s0}")
            if save1["slots"][1]["active"] or save1["slots"][2]["active"]:
                raise ValueError("expected slots 1 and 2 to remain empty")
            u1_sha = hashlib.sha256(img1).hexdigest()
            if args.native:
                # The native load timing changes the random token and checksums.
                # Check options and progress independently of that token.

                if (s0["sfx"], s0["music"], s0["voice"], s0["opt_flags"]) != (100, 60, 80, 0x0F):
                    raise ValueError(f"unexpected native create options: {s0}")
                if s0["track_flags"] != [0] * 6 + [3] + [0] * 6:
                    raise ValueError(f"unexpected native create track_flags: {s0['track_flags']}")
                if (s0["completion_percent"], s0["unlocked_mask"], s0["progress_flags"]) != (0, 0x80, 0x4021):
                    raise ValueError("unexpected initial native Adventure progress")
                if any(t["time"] != "99:59.9" for entry in s0["best_times"]
                       for t in entry["races"] + [entry["lap"]]):
                    raise ValueError("expected all native Best Times entries to be unused")
            elif (save1["data_sha256"], u1_sha) != (ref["create_file_sha256"], ref["create_unit_sha256"]):
                raise ValueError(
                    f"create digest mismatch: file={save1['data_sha256']} unit={u1_sha}"
                )
            print(
                f"[1/3 create] {save1['name']} ({len(save1['blocks'])} blocks {save1['blocks'][0]}..{save1['blocks'][-1]}, "
                f"CRC 0x{save1['crc']:04x}, {how1}): slot0={s0['initials'].upper()} char={s0['char_id']} "
                f"opts=({s0['sfx']},{s0['music']},{s0['voice']}) sha256={u1_sha[:16]}..."
            )

            # 2. Second fresh process: load BCD 0%, lower Sound/Music in Options, overwrite Slot 0.
            # Retail WDWORLDQ_MRT only computes the outer VMS header CRC when creating the file;
            # in-place slot overwrites update the 512-byte slot's own checksum at +0x0002 instead.
            log2 = run(args.runner, args.boot, args.tracks, units, OVERWRITE_CYCLES, OVERWRITE_SCRIPT)
            img2 = (units / "A1.bin").read_bytes()
            if img2 == img1:
                raise ValueError("overwrite run did not modify A1.bin")
            save2 = read_unit(img2, boot, verify_vms_crc=False)
            how2 = verify_write_bus(log2, save2["blocks"], args.native)
            s0_2 = save2["slots"][0]
            if not s0_2["active"] or s0_2["initials"] != "bcd" or s0_2["char_id"] != 2:
                raise ValueError(f"slot 0 identity corrupted on overwrite: {s0_2}")
            if (s0_2["sfx"], s0_2["music"]) == (s0["sfx"], s0["music"]):
                raise ValueError(f"options did not change on overwrite: {s0_2}")
            if s0_2["slot_crc"] == s0["slot_crc"]:
                raise ValueError("slot 0 internal checksum did not update on overwrite")
            u2_sha = hashlib.sha256(img2).hexdigest()
            if args.native:
                # Native backup finishes the Phase 2 reload ~30 virtual frames faster than Maple
                # DMA, so the in-game save clock / directory timestamp lands 1 virtual second
                # earlier (00:00:35 vs 00:00:36). Verify all slot fields and layout explicitly.
                if (s0_2["sfx"], s0_2["music"], s0_2["voice"], s0_2["opt_flags"]) != (70, 47, 80, 0x0F):
                    raise ValueError(f"unexpected native overwrite options: {s0_2}")
                if (s0_2["completion_percent"], s0_2["progress_sha256"]) != (
                    s0["completion_percent"], s0["progress_sha256"]
                ):
                    raise ValueError("Adventure progress changed on options-only overwrite")
            elif (save2["data_sha256"], u2_sha) != (ref["overwrite_file_sha256"], ref["overwrite_unit_sha256"]):
                raise ValueError(
                    f"overwrite digest mismatch: file={save2['data_sha256']} unit={u2_sha}"
                )
            print(
                f"[2/3 overwrite] {save2['name']} (slot0_crc 0x{s0['slot_crc']:04x}->0x{s0_2['slot_crc']:04x}, "
                f"{how2}): opts=({s0_2['sfx']},{s0_2['music']},{s0_2['voice']}) sha256={u2_sha[:16]}..."
            )

            # 3. Third fresh process: read-only Load Game of updated save; A1.bin must not change.
            log3 = run(args.runner, args.boot, args.tracks, units, RELOAD_CYCLES, RELOAD_SCRIPT, KR_WATCH=LOADED,
                       KR_WATCH_VEC=f"{LOADED}:{LOADED_OPTIONS},{LOADED}:{LOADED_CHARACTER}")
            if args.native:
                verify_native_reload(log3, s0_2)
                print(f"      applied options=({s0_2['sfx']},{s0_2['music']},{s0_2['voice']}) "
                      f"character={s0_2['char_id']}")
            else:
                reqs3 = unit_requests(log3)
                reads3 = {r[2] for r in reqs3 if r[1] == "0B"}
                if not set(save2["blocks"]) <= reads3 or any(r[1] != "0B" for r in reqs3):
                    raise ValueError(f"read-only reload had unexpected bus traffic: {reqs3}")
            if (units / "A1.bin").read_bytes() != img2:
                raise ValueError("read-only reload modified A1.bin")
            print(
                f"[3/3 reload] read-only load of blocks {save2['blocks'][0]}..{save2['blocks'][-1]}, "
                f"A1.bin unchanged ({u2_sha[:16]}...)"
            )
    except (OSError, ValueError, RuntimeError, subprocess.TimeoutExpired) as exc:
        print(f"save check failed: {exc}", file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
