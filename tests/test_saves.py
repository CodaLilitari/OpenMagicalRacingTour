"""Unit tests for tools/check_saves.py (VMU filesystem, VMS CRC-16, slot layout, and bus logs)."""

import os
from pathlib import Path
import struct
import sys
import tempfile
import unittest
from unittest.mock import patch

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tools"))

import check_saves  # noqa: E402

BLOCK = check_saves.BLOCK


def fake_boot() -> bytes:
    """Synthetic buffer containing only the three VMU strings at their US V1.001 offsets."""
    boot = bytearray(0x00100000)
    for address, text in (
        (check_saves.FILE_NAME_ADDR, b"WDWORLDQ_MRT"),
        (check_saves.UNIT_TEXT_ADDR, b"WDworldquest:MRT"),
        (check_saves.CONSOLE_TEXT_ADDR, b"Walt Disney World Quest:MRT     "),
    ):
        off = address - check_saves.BASE
        boot[off:off + len(text) + 1] = text + b"\0"
    return bytes(boot)


def make_slot(initials=b"bcd", char_id=2, sfx=100, music=60, voice=80, active=True) -> bytes:
    slot = bytearray(512)
    if not active:
        return bytes(slot)
    struct.pack_into("<H", slot, 0, 1)
    struct.pack_into("<I", slot, 4, 9)
    slot[0x10:0x14] = bytes([sfx, music, voice, 0x0F])
    slot[0x15] = char_id
    struct.pack_into("<I", slot, 0x18, check_saves.SLOT_MAGIC)
    slot[0x1C:0x1C + len(initials)] = initials
    struct.pack_into("<I", slot, 0x20, 1 << 7)
    struct.pack_into("<I", slot, 0x24 + 6 * 32, 3)  # Initial status at index 6.
    struct.pack_into("<I", slot, 0x1C4, 0x4021)
    checksum = sum(b if b < 128 else b - 256 for b in slot[4:460]) & 0xffff
    struct.pack_into("<H", slot, 2, checksum)
    return bytes(slot)


def make_unit(
    blocks=(199, 198, 197, 196, 195),
    size=None,
    name=b"WDWORLDQ_MRT",
    kind=0x33,
    extra=False,
    bad_crc=False,
) -> bytes:
    """Build a synthetic formatted 128 KiB VMU image with one 5-block WDWORLDQ_MRT file."""
    image = bytearray(256 * BLOCK)
    root = 255 * BLOCK
    image[root:root + 16] = b"\x55" * 16
    struct.pack_into("<12H", image, root + 0x40, 255, 0, 255, 254, 1, 253, 13, 0, 200, 31, 0, 0)
    fat = [0xFFFC] * 256
    for b in range(242, 254):
        fat[b] = b - 1
    fat[241] = fat[254] = fat[255] = 0xFFFA
    for here, after in zip(blocks, blocks[1:]):
        fat[here] = after
    fat[blocks[-1]] = 0xFFFA
    struct.pack_into("<256H", image, 254 * BLOCK, *fat)

    entry = bytearray(32)
    entry[0] = kind
    struct.pack_into("<H", entry, 2, blocks[0])
    entry[4:4 + len(name)] = name
    entry[0x10:0x18] = bytes.fromhex("2000010100003505")
    struct.pack_into("<HH", entry, 0x18, len(blocks) if size is None else size, 0)
    image[253 * BLOCK:253 * BLOCK + 32] = entry
    if extra:
        image[253 * BLOCK + 32:253 * BLOCK + 64] = entry

    file_data = bytearray(len(blocks) * BLOCK)
    file_data[0:16] = b"WDworldquest:MRT"
    file_data[16:48] = b"Walt Disney World Quest:MRT     "
    file_data[48:60] = b"WDWORLDQ_MRT"
    struct.pack_into("<HHHHI", file_data, 64, 1, 1, 0, 0, check_saves.EXPECTED_PAYLOAD_LEN)
    file_data[check_saves.VMS_HEADER_BYTES:check_saves.VMS_HEADER_BYTES + 512] = make_slot()
    crc = check_saves.vms_crc16(bytes(file_data[:check_saves.VMS_HEADER_BYTES + check_saves.EXPECTED_PAYLOAD_LEN]))
    if bad_crc:
        crc ^= 1
    struct.pack_into("<H", file_data, 0x46, crc)

    for idx, blk in enumerate(blocks):
        image[blk * BLOCK:(blk + 1) * BLOCK] = file_data[idx * BLOCK:(idx + 1) * BLOCK]
    return bytes(image)


class RunnerPaths(unittest.TestCase):
    def test_relative_inputs_survive_chdir(self):
        with tempfile.TemporaryDirectory() as tmp:
            previous = Path.cwd()
            try:
                os.chdir(tmp)
                tracks = Path("disc files")
                tracks.mkdir()
                (tracks / "marker").write_text("ok", encoding="ascii")
                units = Path("vmu dir")
                units.mkdir()
                boot = Path("probe.py")
                boot.write_text(
                    "import os, pathlib\n"
                    "disc = pathlib.Path(os.environ['KR_DISC'])\n"
                    "print('cycle target at virtual cycle', (disc / 'marker').read_text())\n",
                    encoding="ascii",
                )
                log = check_saves.run(Path(sys.executable), boot, tracks, units, 1, "")
                self.assertIn("cycle target at virtual cycle ok", log)
                exe = Path(sys.executable)
                # Keep the native process environment intact, including empty variables on Windows.
                expanded = dict(os.environ, PATH=str(exe.parent) + os.pathsep + os.environ["PATH"])
                with patch.object(os, "environ", expanded):
                    log = check_saves.run(exe.name, boot, tracks, units, 1, "")
                self.assertIn("cycle target at virtual cycle ok", log)
            finally:
                os.chdir(previous)


class ReadUnit(unittest.TestCase):
    def test_valid_save_unit(self):
        save = check_saves.read_unit(make_unit(), fake_boot())
        self.assertEqual(save["name"], "WDWORLDQ_MRT")
        self.assertEqual(save["blocks"], [199, 198, 197, 196, 195])
        self.assertEqual(save["unit_text"], "WDworldquest:MRT")
        self.assertEqual(save["console_text"], "Walt Disney World Quest:MRT     ")
        s0 = save["slots"][0]
        self.assertTrue(s0["active"])
        self.assertEqual(s0["initials"], "bcd")
        self.assertEqual(s0["char_id"], 2)
        self.assertEqual((s0["sfx"], s0["music"], s0["voice"]), (100, 60, 80))
        self.assertEqual(s0["unlocked_mask"], 1 << 7)
        self.assertEqual(s0["track_flags"], [0] * 6 + [3] + [0] * 6)
        self.assertEqual(s0["progress_flags"], 0x4021)
        self.assertFalse(save["slots"][1]["active"])
        self.assertFalse(save["slots"][2]["active"])

    def test_earned_times_and_track_flags_are_separate(self):
        slot = bytearray(make_slot())
        slot[0x14] = 5
        slot[0x104:0x108] = bytes([1, 0, 0, 8])
        slot[0x108:0x10F] = b"aaa\0\x04\x21\x09"
        slot[0x11D:0x124] = b"aaa\0\x01\x16\x07"
        slot[0x1BD:0x1C4] = b"xyz\0\x63\x3b\x09"
        struct.pack_into("<H", slot, 2, sum(struct.unpack_from("<456b", slot, 4)) & 0xffff)
        result = check_saves.parse_slot(slot)
        self.assertEqual(result["completion_percent"], 5)
        self.assertEqual(result["track_flags"][7], 0x08000001)
        self.assertEqual(result["best_times"][7]["races"][0], {"initials": "aaa", "time": "4:33.9"})
        self.assertEqual(result["best_times"][7]["lap"]["time"], "1:22.7")
        self.assertEqual(result["best_times"][12]["lap"], {"initials": "xyz", "time": "99:59.9"})
        self.assertEqual(result["progress_flags"], 0x4021)
        self.assertNotEqual(result["progress_sha256"], check_saves.parse_slot(make_slot())["progress_sha256"])

    def test_slot_checksum_and_token(self):
        for offset in (2, 0x10, 459):
            slot = bytearray(make_slot())
            slot[offset] ^= 1
            with self.assertRaisesRegex(ValueError, "checksum"):
                check_saves.parse_slot(slot)
        slot = bytearray(make_slot())
        slot[0x1C8] = 1
        struct.pack_into("<H", slot, 2, sum(struct.unpack_from("<456b", slot, 4)) & 0xffff)
        with self.assertRaisesRegex(ValueError, "token"):
            check_saves.parse_slot(slot)
        slot = bytearray(make_slot())
        slot[460] = 255  # unused padding
        self.assertTrue(check_saves.parse_slot(slot)["active"])

    def test_reload_needs_correct_file_and_applied_game_values(self):
        load = "backup: drive 0 load WDWORLDQ_MRT 0 blocks -> 00000000\n"
        seen = "katana-recomp: vec {} pc=8c08d060 hit=1 cycle=5 pr=8c0b9084 address={} words={:08x},{:08x},{:08x}\n"
        applied = seen.format(0, "8c13b6a4", 47, 70, 80) + seen.format(1, "8c13ba28", 2, 0, 9)
        slot = check_saves.parse_slot(make_slot(sfx=70, music=47))
        check_saves.verify_native_reload(load + applied, slot)
        for bad in (load, load + applied.replace("0000002f", "0000003c"), load + applied.splitlines(True)[0], load.replace("0 load", "1 load") + applied,
                    load.replace("MRT", "BAD") + applied, load.replace("00000000", "00000001") + applied,
                    load + applied + load.replace("load", "save")):
            with self.assertRaises(ValueError):
                check_saves.verify_native_reload(bad, slot)

    def test_rejects_corrupt_or_wrong_units(self):
        boot = fake_boot()
        for bad in (
            make_unit()[:-1],
            b"\0" * (256 * BLOCK),
            make_unit(size=4),
            make_unit(name=b"OTHER_FILE  "),
            make_unit(kind=0xCC),
            make_unit(extra=True),
            make_unit(bad_crc=True),
        ):
            with self.assertRaises(ValueError):
                check_saves.read_unit(bad, boot)
        # In-place slot overwrite preserves the initial VMS header CRC while updating payload bytes.
        overwritten = check_saves.read_unit(make_unit(bad_crc=True), boot, verify_vms_crc=False)
        self.assertNotEqual(overwritten["crc"], overwritten["calc_crc"])


class Logs(unittest.TestCase):
    LOG = (
        "maple: frame 23 to 01 command 01 words 0 -> 05 from 01 words 28\n"
        "maple: frame 33 to 01 command 0A words 2 00000002 00000000 -> 08 from 01 words 7\n"
        "maple: frame 2112 to 01 command 0C words 34 00000002 000000C7 -> 07 from 01 words 0\n"
        "maple: frame 2113 to 01 command 0C words 34 00000002 000100C7 -> 07 from 01 words 0\n"
        "maple: frame 2114 to 01 command 0C words 34 00000002 000200C7 -> 07 from 01 words 0\n"
        "maple: frame 2115 to 01 command 0C words 34 00000002 000300C7 -> 07 from 01 words 0\n"
        "maple: frame 2116 to 01 command 0D words 2 00000002 000400C7 -> 07 from 01 words 0\n"
        "maple: frame 2406 to 01 command 0B words 2 00000002 000000C7 -> 08 from 01 words 130\n"
    )

    def test_unit_requests_and_storage_frames(self):
        reqs = check_saves.unit_requests(self.LOG)
        self.assertEqual(len(reqs), 6)
        self.assertEqual(reqs[0], (2112, "0C", 199, 0, "07"))
        self.assertEqual(reqs[4], (2116, "0D", 199, 4, "07"))
        self.assertEqual(reqs[5], (2406, "0B", 199, 0, "08"))
        # Device Info (01) does not count as storage; Get Media Info (0A) does.
        self.assertEqual(check_saves.storage_frames(self.LOG), ["33", "2112", "2113", "2114", "2115", "2116", "2406"])

    def test_native_operations_parser(self):
        log = (
            "backup: drive 0 size -> 0000000f\n"
            "backup: drive 0 mount -> 00000000\n"
            "backup: drive 0 save WDWORLDQ_MRT 5 blocks -> 00000000\n"
            "backup: drive 0 load WDWORLDQ_MRT 0 blocks -> 00000000\n"
        )
        self.assertEqual(
            check_saves.operations(log),
            [
                (0, "size", None, None, 15),
                (0, "mount", None, None, 0),
                (0, "save", "WDWORLDQ_MRT", 5, 0),
                (0, "load", "WDWORLDQ_MRT", 0, 0),
            ],
        )


if __name__ == "__main__":
    unittest.main()
