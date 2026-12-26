#!/usr/bin/env python3
"""Run and verify deterministic Dreamcast reference cases for OpenMagicalRacingTour.

One command repeats all scripted reference cases against a local kr_headless build
(and optionally kr_play for GPU vs CPU parity), checks behavioral invariants,
summaries, audio digests, CPU previews, control-response divergence, and save-state
determinism, and prints a pass/fail table.

Example:
    python3 tools/check_cases.py \\
        --runner ../work/builds/kr-headless-*/kr_headless \\
        --boot   ../work/boot/1ST_READ.BIN \\
        --disc   ../work/tracks \\
        --play   ../work/builds/kr-headless-*/kr_play
"""

from __future__ import annotations

import argparse
from array import array
from bisect import bisect_right
from dataclasses import dataclass
import hashlib
import importlib.util
import json
import os
from pathlib import Path
import re
import shutil
import subprocess
import sys
import tempfile
import time
import wave

from disc_inputs import AUDIO_TRACK_SECTORS, DATA_TRACK_SHA256, EXPECTED_TOC


ROOT = Path(__file__).resolve().parents[1]
DATA_DIR = ROOT / "data"
SUMMARY_REF = DATA_DIR / "summary-sha256-us-v1.001.json"
PREVIEW_REF = DATA_DIR / "preview-us-v1.001.json"
WAITS_REF = DATA_DIR / "script-waits-us-v1.001.json"
RESPONSE_REF = DATA_DIR / "response-us-v1.001.json"
KNOWN_FILES = DATA_DIR / "known-files.json"
PREVIEW_TOOL = ROOT / "katana-recomp" / "tools" / "preview.py"

FRAME_CYCLES = 200_000_000 // 60  # KR_FRAME_CYCLES in katana-recomp runtime

# Verified ISO9660 file FAD ranges (LBA + 150, sector count) on US V1.001 HD area.
DISC_FILES = {
    "VLOGO.SFD": (338012, 14190),
    "VINTRO.SFD": (383694, 24194),
    "MAIN01.DDC": (298165, 256),
    "SELECT1.DDC": (303735, 176),
    "SELECT2.DDC": (304373, 8),
    "THUNDER1.DDC": (308216, 467),
    "BLIZZ01.DDC": (287655, 451),
    "PRACE3.DDC": (301387, 459),
    "HAUNTM01.DDC": (294794, 574),
    "CTX1.DDC": (290320, 379),
    "CARIB1.DDC": (288828, 570),
}

# Key SH-4 game functions in 1ST_READ.BIN (0x8C010000 base), used for watches and @<addr> waits.
WAIT_ROLES = {
    "8c082960": "Gameloop / Main Street start (after VLOGO.SFD)",
    "8c0b7160": "Title screen (PRESS START BUTTON)",
    "8c0b6c00": "Main Menu",
    "8c0b5fe0": "Options Menu",
    "8c0b6a40": "New Game / Load Game submenu",
    "8c0b6c80": "VS Players submenu",
    "8c0b8340": "No Memory Card prompt",
    "8c05c6c0": "Sofdec movie player (VLOGO.SFD / VINTRO.SFD)",
    "8c0b1f20": "Character Select (SELECT1) init",
    "8c0b3020": "Enter Initials init",
    "8c0b4500": "Adventure Blueprint (STATUS 0%)",
    "8c0b3ee0": "Walt Disney World Park Map (SELECT2)",
    "8c0ad8a0": "Racer init on loaded track",
    "8c0adec0": "Active race countdown / HUD update",
}

WATCH_FUNCTIONS = (
    "8c05c6c0",  # Sofdec movie player (VLOGO.SFD / VINTRO.SFD)
    "8c082960",  # Gameloop / Main Street entry
    "8c084ac0",  # Level loader (%s.ddc)
    "8c0b7160",  # Title screen
    "8c0b6c00",  # Main Menu
    "8c0b5fe0",  # Options Menu
    "8c0b6a40",  # New Game submenu
    "8c0b6c80",  # VS Players submenu
    "8c0b8340",  # No Memory Card prompt
    "8c0b1f20",  # Character Select init
    "8c0b3020",  # Enter Initials init
    "8c0b4500",  # Adventure Blueprint
    "8c0b3ee0",  # Park Map active
    "8c0ad8a0",  # Racer init
    "8c0adec0",  # Race countdown / HUD
    "8c0a7f60",  # Player racer physics update (racer\racer.c)
)
WATCH_STR = ",".join(WATCH_FUNCTIONS)

# Startup PRNG seed function in 1ST_READ.BIN: srand(r4) called once by main (0x8c05da80).
SEED_FUNCTION = "8c084f80"
BASELINE_SEED = "00000000"

# Physics state vector probes for control-response verification:
# R4 in 0x8c0a7f60 points to the player Racer struct (0x8c198800 on baseline).
# r4+0x50 holds fixed-point motion/position words; r4+0x5c holds orientation/normal words.
RESPONSE_VEC_ENTRY = "8c0a7f60"
RESPONSE_VECTORS = f"{RESPONSE_VEC_ENTRY}:r4+00000050,{RESPONSE_VEC_ENTRY}:r4+0000005c"
RESPONSE_CASES = ("response_neutral", "response_accel", "response_steer")
RESPONSE_PAIRS = (
    ("response_neutral", "response_accel"),
    ("response_neutral", "response_steer"),
    ("response_accel", "response_steer"),
)
RESPONSE_INPUT_FRAME = 2600
RESPONSE_REQUESTS = (1171, 1172, 1173, 1174, 1175, 1176, 1177, 1178, 1180, 1185, 1190, 1200)

# Save-state round-trip check during active Blizzard Beach acceleration.
STATE_TEST_CASE = "response_accel"
STATE_TEST_WINDOW = (2550, 2750)

# GPU vs CPU parity settings (matching OpenDemolition's check_play.py thresholds).
GPU_TOLERANCE = 8       # per RGB channel, out of 255
GPU_REQUIRED = 0.98     # minimum share of pixels within GPU_TOLERANCE

# Reusable fixed-frame menu prefixes (Dreamcast Maple active-high masks):
# 0002=B, 0004=A, 0008=Start, 0010=Up, 0020=Down, 0040=Left, 0080=Right.
_FAST_TO_TITLE = "350:0008,360:0000,500:0008,510:0000"
_FAST_TO_MENU = _FAST_TO_TITLE + ",900:0008,910:0000"
_TT_TO_MAP = (
    _FAST_TO_MENU
    + ",1000:0020,1010:0000,1060:0004,1070:0000,1160:0004,1170:0000,1260:0004,1270:0000"
    + ",1500:0004,1510:0000"
    + ",1600:0004,1610:0000,1650:0004,1660:0000,1700:0004,1710:0000,1750:0004,1760:0000"
)
_TT_BLIZZ_START = _TT_TO_MAP + ",2050:0004,2060:0000"


@dataclass(frozen=True)
class CaseSpec:
    name: str
    suite: str
    description: str
    cycles: int
    script: str
    ports: int
    expected_cdda: tuple[tuple[str, str], ...]
    full_files: tuple[str, ...]
    partial_files: tuple[str, ...]
    required_watches: tuple[str, ...]
    wait_chain: tuple[str, ...]
    preview_requests: tuple[int | None, ...]  # None means the final render_requests count
    min_yuv: int = 50
    watch_vec: bool = False
    split_screen_pair: bool = False


CASES: dict[str, CaseSpec] = {
    spec.name: spec
    for spec in (
        CaseSpec(
            name="boot_title",
            suite="boot",
            description="Natural boot through VLOGO.SFD and Main Street flythrough to Title screen",
            cycles=22_334_000_000,
            script="",
            ports=1,
            expected_cdda=(("play", "18"),),
            full_files=("MAIN01.DDC",),
            partial_files=("VLOGO.SFD",),
            required_watches=("8c05c6c0", "8c082960", "8c084ac0", "8c0b7160"),
            wait_chain=(),
            preview_requests=(400, 3500, None),
            min_yuv=1500,
        ),
        CaseSpec(
            name="menus_options",
            suite="boot",
            description="Fast-skip to Main Menu, enter Options, navigate, and return to Main Menu",
            cycles=4_500_000_000,
            script=_FAST_TO_MENU + ",1000:0020,1010:0000,1040:0020,1050:0000,1080:0004,1090:0000,1200:0020,1210:0000,1260:0002,1270:0000",
            ports=1,
            expected_cdda=(("play", "18"),),
            full_files=("MAIN01.DDC",),
            partial_files=("VLOGO.SFD",),
            required_watches=("8c05c6c0", "8c082960", "8c0b7160", "8c0b6c00", "8c0b5fe0"),
            wait_chain=("8c082960", "8c0b7160", "8c0b6c00", "8c0b5fe0"),
            preview_requests=(520, None),
        ),
        CaseSpec(
            name="menus_demo",
            suite="boot",
            description="Fast-skip to Title screen and idle into automatic Demo Mode race (ctx1)",
            cycles=12_000_000_000,
            script=_FAST_TO_TITLE,
            ports=1,
            expected_cdda=(("play", "18"), ("pause", "18"), ("play", "6")),
            full_files=("MAIN01.DDC", "CTX1.DDC"),
            partial_files=("VLOGO.SFD",),
            required_watches=("8c05c6c0", "8c082960", "8c0b7160", "8c0ad8a0"),
            wait_chain=("8c082960",),
            preview_requests=(None,),
        ),
        CaseSpec(
            name="adventure_start",
            suite="tracks",
            description="Adventure New Game -> VINTRO.SFD -> Chip -> AAA -> Blueprint -> Park Map -> Big Thunder Mountain",
            cycles=11_200_000_000,
            script=(
                _FAST_TO_MENU
                + ",1000:0004,1010:0000,1100:0004,1110:0000,1200:0004,1210:0000"
                + ",1400:0008,1410:0000"
                + ",1650:0004,1660:0000"
                + ",1750:0004,1760:0000,1800:0004,1810:0000,1850:0004,1860:0000,1900:0004,1910:0000"
                + ",2050:0004,2060:0000"
                + ",2300:0004,2310:0000"
                + ",2750:0004,3300:0000"
            ),
            ports=1,
            expected_cdda=(("play", "18"), ("pause", "18"), ("play", "15")),
            full_files=("MAIN01.DDC", "SELECT1.DDC", "SELECT2.DDC", "THUNDER1.DDC"),
            partial_files=("VLOGO.SFD", "VINTRO.SFD"),
            required_watches=(
                "8c05c6c0", "8c082960", "8c0b7160", "8c0b6c00", "8c0b6a40",
                "8c0b8340", "8c0b1f20", "8c0b3020", "8c0b4500", "8c0b3ee0",
                "8c0ad8a0", "8c0adec0", "8c0a7f60",
            ),
            wait_chain=(
                "8c082960", "8c0b7160", "8c0b6c00", "8c0b6a40", "8c0b8340",
                "8c05c6c0", "8c0b1f20", "8c0b3020", "8c0b4500", "8c0b3ee0",
                "8c0adec0",
            ),
            preview_requests=(1000, None),
            min_yuv=140,
        ),
        CaseSpec(
            name="timetrial_blizzard",
            suite="tracks",
            description="Time Trial Blizzard Beach (blizz01) full Lap 1 drive across finish line into Lap 2/3",
            cycles=25_350_000_000,
            script=_TT_BLIZZ_START + ",2500:0004,3150:0044,3240:0004,7550:0000",
            ports=1,
            expected_cdda=(("play", "18"), ("pause", "18"), ("play", "5")),
            full_files=("MAIN01.DDC", "SELECT1.DDC", "SELECT2.DDC", "BLIZZ01.DDC"),
            partial_files=("VLOGO.SFD",),
            required_watches=(
                "8c05c6c0", "8c082960", "8c0b7160", "8c0b6c00", "8c0b6a40",
                "8c0b8340", "8c0b1f20", "8c0b3020", "8c0b3ee0", "8c0ad8a0",
                "8c0adec0", "8c0a7f60",
            ),
            wait_chain=(
                "8c082960", "8c0b7160", "8c0b6c00", "8c0b6a40", "8c0b8340",
                "8c0b1f20", "8c0b3020", "8c0b3ee0", "8c0adec0",
            ),
            preview_requests=(850, 1100, None),
        ),
        CaseSpec(
            name="timetrial_space",
            suite="tracks",
            description="Time Trial Space Mountain (prace3) via Park Map U,U,R,R + active driving",
            cycles=11_500_000_000,
            script=_TT_TO_MAP + ",1950:0010,1958:0000,1974:0010,1982:0000,1998:0080,2006:0000,2022:0080,2030:0000,2076:0004,2086:0000,2546:0004,3246:0000",
            ports=1,
            expected_cdda=(("play", "18"), ("pause", "18"), ("play", "12")),
            full_files=("MAIN01.DDC", "SELECT1.DDC", "SELECT2.DDC", "PRACE3.DDC"),
            partial_files=("VLOGO.SFD",),
            required_watches=(
                "8c082960", "8c0b7160", "8c0b6c00", "8c0b6a40", "8c0b8340",
                "8c0b1f20", "8c0b3020", "8c0b3ee0", "8c0ad8a0", "8c0adec0", "8c0a7f60",
            ),
            wait_chain=(
                "8c082960", "8c0b7160", "8c0b6c00", "8c0b6a40", "8c0b8340",
                "8c0b1f20", "8c0b3020", "8c0b3ee0", "8c0adec0",
            ),
            preview_requests=(None,),
        ),
        CaseSpec(
            name="timetrial_haunted",
            suite="tracks",
            description="Time Trial Haunted Mansion (hauntm01) via Park Map U,U + active driving",
            cycles=11_500_000_000,
            script=_TT_TO_MAP + ",1950:0010,1958:0000,1974:0010,1982:0000,2028:0004,2038:0000,2498:0004,3198:0000",
            ports=1,
            expected_cdda=(("play", "18"), ("pause", "18"), ("play", "7")),
            full_files=("MAIN01.DDC", "SELECT1.DDC", "SELECT2.DDC", "HAUNTM01.DDC"),
            partial_files=("VLOGO.SFD",),
            required_watches=(
                "8c082960", "8c0b7160", "8c0b6c00", "8c0b6a40", "8c0b8340",
                "8c0b1f20", "8c0b3020", "8c0b3ee0", "8c0ad8a0", "8c0adec0", "8c0a7f60",
            ),
            wait_chain=(
                "8c082960", "8c0b7160", "8c0b6c00", "8c0b6a40", "8c0b8340",
                "8c0b1f20", "8c0b3020", "8c0b3ee0", "8c0adec0",
            ),
            preview_requests=(None,),
        ),
        CaseSpec(
            name="timetrial_dinosaur",
            suite="tracks",
            description="Time Trial Dinosaur (ctx1) via Park Map L + active driving",
            cycles=11_500_000_000,
            script=_TT_TO_MAP + ",1950:0040,1958:0000,2004:0004,2014:0000,2474:0004,3174:0000",
            ports=1,
            expected_cdda=(("play", "18"), ("pause", "18"), ("play", "6")),
            full_files=("MAIN01.DDC", "SELECT1.DDC", "SELECT2.DDC", "CTX1.DDC"),
            partial_files=("VLOGO.SFD",),
            required_watches=(
                "8c082960", "8c0b7160", "8c0b6c00", "8c0b6a40", "8c0b8340",
                "8c0b1f20", "8c0b3020", "8c0b3ee0", "8c0ad8a0", "8c0adec0", "8c0a7f60",
            ),
            wait_chain=(
                "8c082960", "8c0b7160", "8c0b6c00", "8c0b6a40", "8c0b8340",
                "8c0b1f20", "8c0b3020", "8c0b3ee0", "8c0adec0",
            ),
            preview_requests=(None,),
        ),
        CaseSpec(
            name="timetrial_pirates",
            suite="tracks",
            description="Time Trial Pirates of the Caribbean (carib1) via Park Map U,L + active driving",
            cycles=10_800_000_000,
            script=_TT_TO_MAP + ",1950:0010,1958:0000,1974:0040,1982:0000,2028:0004,2038:0000,2498:0044,2540:0004,3150:0000",
            ports=1,
            expected_cdda=(("play", "18"), ("pause", "18"), ("play", "17")),
            full_files=("MAIN01.DDC", "SELECT1.DDC", "SELECT2.DDC", "CARIB1.DDC"),
            partial_files=("VLOGO.SFD",),
            required_watches=(
                "8c082960", "8c0b7160", "8c0b6c00", "8c0b6a40", "8c0b8340",
                "8c0b1f20", "8c0b3020", "8c0b3ee0", "8c0ad8a0", "8c0adec0", "8c0a7f60",
            ),
            wait_chain=(
                "8c082960", "8c0b7160", "8c0b6c00", "8c0b6a40", "8c0b8340",
                "8c0b1f20", "8c0b3020", "8c0b3ee0", "8c0adec0",
            ),
            preview_requests=(None,),
        ),
        CaseSpec(
            name="response_neutral",
            suite="response",
            description="Blizzard Beach control-response baseline (neutral coasting after start)",
            cycles=10_000_000_000,
            script=_TT_BLIZZ_START,
            ports=1,
            expected_cdda=(("play", "18"), ("pause", "18"), ("play", "5")),
            full_files=("MAIN01.DDC", "SELECT1.DDC", "SELECT2.DDC", "BLIZZ01.DDC"),
            partial_files=("VLOGO.SFD",),
            required_watches=(
                "8c082960", "8c0b7160", "8c0b6c00", "8c0b6a40", "8c0b8340",
                "8c0b1f20", "8c0b3020", "8c0b3ee0", "8c0ad8a0", "8c0adec0", "8c0a7f60",
            ),
            wait_chain=(
                "8c082960", "8c0b7160", "8c0b6c00", "8c0b6a40", "8c0b8340",
                "8c0b1f20", "8c0b3020", "8c0b3ee0",
            ),
            preview_requests=(None,),
            watch_vec=True,
        ),
        CaseSpec(
            name="response_accel",
            suite="response",
            description="Blizzard Beach control-response acceleration (A held frames 2600-2899)",
            cycles=10_000_000_000,
            script=_TT_BLIZZ_START + ",2600:0004,2900:0000",
            ports=1,
            expected_cdda=(("play", "18"), ("pause", "18"), ("play", "5")),
            full_files=("MAIN01.DDC", "SELECT1.DDC", "SELECT2.DDC", "BLIZZ01.DDC"),
            partial_files=("VLOGO.SFD",),
            required_watches=(
                "8c082960", "8c0b7160", "8c0b6c00", "8c0b6a40", "8c0b8340",
                "8c0b1f20", "8c0b3020", "8c0b3ee0", "8c0ad8a0", "8c0adec0", "8c0a7f60",
            ),
            wait_chain=(
                "8c082960", "8c0b7160", "8c0b6c00", "8c0b6a40", "8c0b8340",
                "8c0b1f20", "8c0b3020", "8c0b3ee0", "8c0adec0",
            ),
            preview_requests=(None,),
            watch_vec=True,
        ),
        CaseSpec(
            name="response_steer",
            suite="response",
            description="Blizzard Beach control-response steering (A+Right held frames 2600-2899)",
            cycles=10_000_000_000,
            script=_TT_BLIZZ_START + ",2600:0084,2900:0000",
            ports=1,
            expected_cdda=(("play", "18"), ("pause", "18"), ("play", "5")),
            full_files=("MAIN01.DDC", "SELECT1.DDC", "SELECT2.DDC", "BLIZZ01.DDC"),
            partial_files=("VLOGO.SFD",),
            required_watches=(
                "8c082960", "8c0b7160", "8c0b6c00", "8c0b6a40", "8c0b8340",
                "8c0b1f20", "8c0b3020", "8c0b3ee0", "8c0ad8a0", "8c0adec0", "8c0a7f60",
            ),
            wait_chain=(
                "8c082960", "8c0b7160", "8c0b6c00", "8c0b6a40", "8c0b8340",
                "8c0b1f20", "8c0b3020", "8c0b3ee0", "8c0adec0",
            ),
            preview_requests=(None,),
            watch_vec=True,
        ),
        CaseSpec(
            name="multiplayer_2p",
            suite="multiplayer",
            description="2-Player VS (KR_MAPLE_PORTS=2) -> Chip vs Otto von Stubb split-screen race",
            cycles=10_500_000_000,
            script=(
                "B5:0000," + _FAST_TO_MENU
                + ",1000:0020,1010:0000,1060:0004,1070:0000,1160:0004,1170:0000"
                + ",1500:0004,1510:0000"
                + ",B1600:0020,B1610:0000,B1680:0004,B1690:0000"
                + ",1950:0004,1960:0000"
                + ",2500:0004,B2500:0004,3100:0000,B3100:0000"
            ),
            ports=2,
            expected_cdda=(("play", "18"), ("pause", "18"), ("play", "5")),
            full_files=("MAIN01.DDC", "SELECT1.DDC", "SELECT2.DDC", "BLIZZ01.DDC"),
            partial_files=("VLOGO.SFD",),
            required_watches=(
                "8c082960", "8c0b7160", "8c0b6c00", "8c0b6c80",
                "8c0b1f20", "8c0b3ee0", "8c0ad8a0", "8c0adec0", "8c0a7f60",
            ),
            wait_chain=(
                "8c082960", "8c0b7160", "8c0b6c00", "8c0b6c80",
                "8c0b1f20", "8c0b3ee0", "8c0adec0",
            ),
            preview_requests=(None,),
            split_screen_pair=True,
        ),
    )
}

SUITES: dict[str, tuple[str, ...]] = {
    "all": tuple(CASES),
    "boot": tuple(k for k, v in CASES.items() if v.suite == "boot"),
    "tracks": tuple(k for k, v in CASES.items() if v.suite == "tracks"),
    "response": tuple(k for k, v in CASES.items() if v.suite == "response"),
    "multiplayer": tuple(k for k, v in CASES.items() if v.suite == "multiplayer"),
}

# Representative GPU parity targets covering menus, Adventure, Time Trial, and 2P split-screen.
GPU_PARITY_CASES = (
    ("menus_options", 520, False),
    ("adventure_start", None, False),
    ("response_accel", None, False),
    ("multiplayer_2p", None, True),
)


# ---------------------------------------------------------------------------
# Canonical JSON digest & strict JSON loading
# ---------------------------------------------------------------------------

def canonical_digest(value) -> str:
    encoded = json.dumps(value, sort_keys=True, separators=(",", ":"), allow_nan=False)
    return hashlib.sha256(encoded.encode("ascii")).hexdigest()


def unique_object(pairs):
    result = {}
    for key, value in pairs:
        if key in result:
            raise ValueError(f"duplicate JSON key: {key}")
        result[key] = value
    return result


def read_json_strict(path: Path):
    return json.loads(path.read_text(encoding="utf-8"), object_pairs_hook=unique_object)


def load_preview_tool():
    if not PREVIEW_TOOL.is_file():
        raise ValueError("missing katana-recomp/tools/preview.py; run git submodule update --init")
    spec = importlib.util.spec_from_file_location("katana_preview", PREVIEW_TOOL)
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


# ---------------------------------------------------------------------------
# Input verification
# ---------------------------------------------------------------------------

def sha256_file(path: Path) -> str:
    digest = hashlib.sha256()
    with path.open("rb") as source:
        for block in iter(lambda: source.read(1 << 20), b""):
            digest.update(block)
    return digest.hexdigest()


def verify_toc(path: Path) -> None:
    lines = path.read_text(encoding="ascii").split("\n")
    if any(len(line) > 500 or "\0" in line for line in lines):
        raise ValueError("invalid disc.toc line")
    records = [" ".join(line.split()) for line in lines if line.strip() and not line.startswith("#")]
    if records != EXPECTED_TOC:
        raise ValueError("disc.toc differs from the US V1.001 19-track layout")


def verify_inputs(boot: Path, disc: Path, known_path: Path = KNOWN_FILES) -> None:
    builds = read_json_strict(known_path)["builds"]
    dc = next(b for b in builds if b["id"] == "dreamcast-us")
    expected_boot = dc["boot_file"]["sha256"]
    actual_boot = sha256_file(boot)
    if actual_boot != expected_boot:
        raise ValueError(f"{boot.name} SHA-256 mismatch: got {actual_boot}, expected {expected_boot}")
    toc = disc / "disc.toc"
    if not toc.is_file():
        raise ValueError(f"missing disc.toc in {disc}")
    verify_toc(toc)
    for name, expected in DATA_TRACK_SHA256.items():
        track_path = disc / name
        if not track_path.is_file():
            raise ValueError(f"missing data track {name} in {disc}")
        actual = sha256_file(track_path)
        if actual != expected:
            raise ValueError(f"{name} SHA-256 mismatch: got {actual}, expected {expected}")


# ---------------------------------------------------------------------------
# Maple script parsing & @<addr> function-wait translation
# ---------------------------------------------------------------------------

_SCRIPT_ENTRY_RE = re.compile(r"^([ABCD])?(\d+):([0-9a-fA-F]{1,4})(?::([0-9a-fA-F]{8}))?$")


def parse_fixed_script(script: str) -> list[tuple[str, int, str, str | None]]:
    """Parse a fixed-frame KR_MAPLE_SCRIPT into (port, frame, mask_upper, analog) tuples."""
    if not script:
        return []
    entries = []
    last_frame_by_port: dict[str, int] = {}
    for raw in script.split(","):
        m = _SCRIPT_ENTRY_RE.fullmatch(raw)
        if not m:
            raise ValueError(f"malformed Maple script entry: {raw!r}")
        port = m.group(1) or "A"
        frame = int(m.group(2))
        mask = f"{int(m.group(3), 16):04X}"
        analog = m.group(4).lower() if m.group(4) else None
        if port in last_frame_by_port and frame <= last_frame_by_port[port]:
            raise ValueError(f"non-increasing frame {frame} for port {port} in script")
        last_frame_by_port[port] = frame
        entries.append((port, frame, mask, analog))
    return entries


def validate_wait_table(table: dict) -> None:
    """Validate structure and ordering of data/script-waits-us-v1.001.json."""
    if not isinstance(table, dict):
        raise ValueError("wait table must be a JSON object")
    for required in ("seed_function", "seed", "wait_roles", "cases"):
        if required not in table:
            raise ValueError(f"wait table missing key {required!r}")
    if not re.fullmatch(r"[0-9a-f]{8}", table["seed_function"]):
        raise ValueError("invalid seed_function address")
    if not re.fullmatch(r"[0-9a-f]{8}", table["seed"]):
        raise ValueError("invalid seed hex value")
    cases = table["cases"]
    if not isinstance(cases, dict) or set(cases) != set(CASES):
        raise ValueError("wait table cases do not match checker CASES")
    for name, chain in cases.items():
        spec = CASES[name]
        if not isinstance(chain, list) or len(chain) != len(spec.wait_chain):
            raise ValueError(f"wait table length mismatch for {name}")
        prev_frame = -1
        for item, expected_pc in zip(chain, spec.wait_chain):
            if (not isinstance(item, dict) or set(item) != {"wait", "frame"}
                    or item["wait"] != expected_pc
                    or type(item["frame"]) is not int or item["frame"] <= prev_frame):
                raise ValueError(f"malformed or non-increasing wait entry in {name}: {item!r}")
            prev_frame = item["frame"]


def build_following_script(case_name: str, wait_chain: list[dict]) -> tuple[str, list[tuple[int, str, int, str]]]:
    """Translate a case's fixed-frame script into a Katana @<addr> following script.

    Returns (script_text, plan) where plan entries are (part_idx, port, rel_frame, mask).
    A release (mask 0000) stays in the same wait part as the previous press on the same port.
    """
    spec = CASES[case_name]
    entries = parse_fixed_script(spec.script)
    if not entries:
        return "", []
    if len(wait_chain) != len(spec.wait_chain):
        raise ValueError(f"wait chain length mismatch for {case_name}")
    wait_addrs = [w["wait"] for w in wait_chain]
    wait_frames = [w["frame"] for w in wait_chain]
    if wait_addrs != list(spec.wait_chain):
        raise ValueError(f"wait addresses differ from spec for {case_name}")
    if any(a >= b for a, b in zip(wait_frames, wait_frames[1:])):
        raise ValueError(f"wait frames must strictly increase for {case_name}")

    plan: list[tuple[int, str, int, str, str | None]] = []
    last_press_part: dict[str, int] = {}
    used_parts = 0
    for port, frame, mask, analog in entries:
        part = sum(wf < frame for wf in wait_frames)
        if mask == "0000" and port in last_press_part:
            part = last_press_part[port]
        else:
            if mask != "0000":
                last_press_part[port] = part
        origin = wait_frames[part - 1] if part > 0 else 0
        rel_frame = frame - origin
        if rel_frame < 0:
            raise ValueError(f"negative relative frame for {case_name} port {port} frame {frame}")
        plan.append((part, port, rel_frame, mask, analog))
        used_parts = max(used_parts, part)

    if used_parts != len(wait_frames):
        raise ValueError(
            f"{case_name} wait chain has {len(wait_frames)} anchors but script only used {used_parts}"
        )

    tokens: list[str] = []
    ordered_plan: list[tuple[int, str, int, str]] = []
    for part in range(used_parts + 1):
        if part > 0:
            tokens.append(f"@{wait_addrs[part - 1]}")
        part_items = [(port, rel, mask, analog) for p, port, rel, mask, analog in plan if p == part]
        # Verify strictly increasing frames within each port in this part
        seen_port_frame: dict[str, int] = {}
        for port, rel, mask, analog in part_items:
            if port in seen_port_frame and rel <= seen_port_frame[port]:
                raise ValueError(f"non-increasing relative frame {rel} in part {part} port {port}")
            seen_port_frame[port] = rel
            prefix = "" if port == "A" else port
            tok = f"{prefix}{rel}:{mask}" + (f":{analog}" if analog else "")
            tokens.append(tok)
            ordered_plan.append((part, port, rel, mask))
    return ",".join(tokens), ordered_plan


def extract_wait_chain_from_log(case_name: str, log: str) -> list[dict]:
    """Extract baseline wait-anchor frames for a case from its fixed-frame trace log."""
    spec = CASES[case_name]
    watches = {}
    for m in re.finditer(
        r"watch ([0-9a-f]{8}) hits=(\d+) first=(\d+) last=(\d+) first_pr=([0-9a-f]{8}) last_pr=([0-9a-f]{8})",
        log,
    ):
        watches[m.group(1)] = (int(m.group(2)), int(m.group(3)), int(m.group(4)))

    chain = []
    for pc in spec.wait_chain:
        if pc not in watches or watches[pc][0] == 0:
            raise ValueError(f"wait function {pc} was never entered in {case_name}")
        hits, first_cyc, last_cyc = watches[pc]
        # For 8c05c6c0 (Sofdec movie player) in adventure_start, hit #1 is VLOGO.SFD
        # and hit #2 (last_cyc) is VINTRO.SFD after the No Memory Card prompt.
        if pc == "8c05c6c0" and case_name == "adventure_start":
            if hits < 2:
                raise ValueError("adventure_start did not enter VINTRO.SFD (second movie hit)")
            frame = last_cyc // FRAME_CYCLES
        else:
            frame = first_cyc // FRAME_CYCLES
        chain.append({"wait": pc, "frame": frame})
    return chain


# ---------------------------------------------------------------------------
# Trace parsing & behavioral checks
# ---------------------------------------------------------------------------

def trace_rows(log: str, prefix: str, pattern: str) -> list[re.Match]:
    lines = re.findall(r"^(?:katana-recomp: )?" + re.escape(prefix) + r"([^\n]*)", log, re.MULTILINE)
    rows = []
    for line in lines:
        match = re.fullmatch(pattern, line.removesuffix("\r"))
        if not match:
            raise ValueError(f"malformed {prefix.rstrip(' =')} record: {line!r}")
        rows.append(match)
    return rows


def summary_row(log: str, prefix: str, pattern: str) -> re.Match:
    rows = trace_rows(log, prefix, pattern)
    if len(rows) != 1:
        raise ValueError(f"expected one {prefix.rstrip(' =')} summary, found {len(rows)}")
    return rows[0]


def check_errors(log: str) -> None:
    failure = re.search(
        r"gdrom read failed(?:: fad [0-9]+ count [0-9]+)?|"
        r"unresolved jump(?: at [0-9a-f]{8} to [0-9a-f]{8})?|"
        r"ignoring KR_MAPLE_SCRIPT",
        log,
    )
    if failure:
        raise ValueError(failure.group(0))


def parse_geometry(log: str) -> dict:
    summary = summary_row(
        log,
        "ta polygons=",
        r"(\d+) sprites=(\d+) modifiers=(\d+) textured=(\d+) "
        r"vertices=(\d+) strips=(\d+) lists=(\d+),(\d+),(\d+),(\d+),(\d+)",
    )
    issues = summary_row(
        log,
        "ta orphans=",
        r"(\d+) invalid_lists=(\d+) partial=(\d+) reserved=(\d+) "
        r"nonfinite_xyz=(\d+) short_strips=(\d+) pending=([01])",
    )
    counts = list(map(int, summary.groups()))
    warnings = list(map(int, issues.groups()))
    if not counts[0] or not counts[4] or not any(counts[6:]):
        raise ValueError("expected polygon, vertex and nonempty list activity")
    if any(warnings[:-2]):
        raise ValueError(f"invalid TA parameter framing or nonfinite xyz: {issues.group(0)}")

    gnames = (
        "complete_strips", "short_one", "short_two", "interrupted_strips",
        "dropped_vertices", "open_vertices", "triangle_candidates",
        "nonfinite_triangles", "zero_area_xy", "polygon_vertices", "repeated_xy",
    )
    grow = summary_row(log, "ta geometry ", " ".join(n + r"=(\d+)" for n in gnames))
    g = dict(zip(gnames, map(int, grow.groups())))
    short = g["short_one"] + g["short_two"]
    if short != warnings[-2] or short + g["complete_strips"] != counts[5]:
        raise ValueError("inconsistent polygon strip counts")
    if g["nonfinite_triangles"] or not g["repeated_xy"] <= g["zero_area_xy"] <= g["triangle_candidates"]:
        raise ValueError("invalid triangle diagnostics")

    tnames = ("slots", "secondary", "bases", "high", "linear", "stride", "mip", "vq", "invalid_dual")
    trow = summary_row(
        log,
        "ta textures ",
        " ".join(n + r"=(\d+)" for n in tnames) + r" formats=" + ",".join([r"(\d+)"] * 8),
    )
    tvals = list(map(int, trow.groups()))
    textures = dict(zip(tnames, tvals))
    textures["formats"] = tvals[len(tnames):]
    if sum(textures["formats"]) != textures["slots"]:
        raise ValueError("inconsistent texture format totals")

    prow = summary_row(
        log,
        "ta probe ",
        r"sampled=(\d+) differing=(\d+) unsupported=(\d+) unavailable=(\d+)",
    )
    sampled, differing, unsupported, unavailable = map(int, prow.groups())
    if sampled + unsupported + unavailable != textures["slots"] or differing > sampled:
        raise ValueError("inconsistent texture probe counts")
    probes = dict(sampled=sampled, differing=differing, unsupported=unsupported, unavailable=unavailable)

    return dict(
        polygons=counts[0],
        sprites=counts[1],
        modifiers=counts[2],
        textured=counts[3],
        vertices=counts[4],
        strips=counts[5],
        lists=counts[6:],
        short_strips=short,
        pending=warnings[-1],
        textures=textures,
        probes=probes,
        **g,
    )


def parse_store_queues(log: str) -> dict:
    if summary_row(log, "sq untracked=", r"\d+").group(0) != "0":
        raise ValueError("untracked store-queue writes present")
    rows = trace_rows(
        log,
        "sq pc=",
        r"([0-9a-f]{8}) low=([0-9a-f]{8}) high=([0-9a-f]{8}) q0=(\d+) q1=(\d+)",
    )
    if not rows:
        raise ValueError("empty store-queue trace")
    windows: dict[str, dict] = {}
    seen = set()
    for row in rows:
        pc, low, high, q0, q1 = row.groups()
        start, end = int(low, 16), int(high, 16)
        base = start & 0xFF800000
        key = (pc, base)
        if (key in seen or start > end or (start | end) & 31
                or end - base >= 0x800000 or pc == "00000000" or not (int(q0) + int(q1))):
            raise ValueError(f"invalid store-queue record for pc={pc}")
        seen.add(key)
        win = windows.setdefault(f"{base:08x}", dict(low=low, high=high, q0=0, q1=0, sites=0))
        win["low"] = min(win["low"], low)
        win["high"] = max(win["high"], high)
        win["q0"] += int(q0)
        win["q1"] += int(q1)
        win["sites"] += 1
    return dict(windows=windows, instructions=len({pc for pc, _ in seen}))


def parse_audio(log: str) -> dict:
    row = summary_row(log, "audio ", r"frames=(\d+) peak=(\d+) fnv64=([0-9a-f]{16})")
    frames, peak, fnv64 = int(row.group(1)), int(row.group(2)), row.group(3)
    if frames <= 0:
        raise ValueError("audio mixer produced zero frames")
    if not 0 < peak <= 32768:
        raise ValueError("audio mixer produced silence or an invalid peak")
    return dict(frames=frames, peak=peak, fnv64=fnv64)


def check_audio_tail(path: Path, frames: int) -> dict:
    """Measure the last three seconds, long after the common movie intro.

    These cases all end with a stereo track playing. A nonzero peak anywhere
    in the recording also accepts a working logo followed by a silent race.
    """
    rate = 44100
    window = 3 * rate
    with wave.open(str(path), "rb") as stream:
        if (stream.getframerate(), stream.getnchannels(), stream.getsampwidth()) != (rate, 2, 2):
            raise ValueError("expected 44.1 kHz stereo PCM16 from the mixer")
        if stream.getnframes() != frames or frames < window:
            raise ValueError("mixer WAV frame count disagrees with the summary or is too short")
        stream.setpos(frames - window)
        pcm = stream.readframes(window)
    if len(pcm) != window * 4:
        raise ValueError("truncated mixer tail")
    samples = array("h", pcm)
    if sys.byteorder != "little":
        samples.byteswap()
    # Require at least 1% of each channel above the quiet/noise floor.
    active = [sum(abs(s) >= 64 for s in samples[ch::2]) for ch in (0, 1)]
    if min(active) < window // 100:
        raise ValueError(f"silent or nearly silent audio at end of case (L/R active samples {active})")
    return dict(tail_sha256=hashlib.sha256(pcm).hexdigest(), tail_active=active)


def check_native_preview(fields: dict, rgb: bytes) -> None:
    width, height = fields["width"], fields["height"]
    if (width, height) != (640, 480) or len(rgb) != width * height * 3:
        raise ValueError("malformed native preview")
    # A stray pixel or solid clear color with valid geometry is not a scene.
    if fields["nonblack"] < 1024 or rgb == rgb[:3] * (width * height):
        raise ValueError("blank or uniform native preview")


def check_native_scene(case: str, decoded: list, race_frames: dict[str, str]) -> None:
    """Check the expected play area at the end of the race and split-screen cases."""
    if not decoded:
        raise ValueError("missing native previews")
    split = CASES[case].split_screen_pair
    if not split and not case.startswith(("timetrial_", "response_")):
        return
    if split and len(decoded) != 2:
        raise ValueError("missing a split-screen view")
    views = decoded if split else decoded[-1:]
    for index, (fields, rgb) in enumerate(views):
        if split:
            # The first request draws the bottom half, the next one draws the top.
            middle = len(rgb) // 2
            rgb = rgb[middle:] if index == 0 else rgb[:middle]
        # Each reference race view contains hundreds of triangles. Reject an
        # empty viewport, a flat background with a few stray pixels or a blit.
        sample = [rgb[i:i + 3] for i in range(0, len(rgb), 3 * 17)]
        if (fields["triangles"] < 32 or len(set(sample)) < 16
                or sample.count(bytes(3)) > 3 * len(sample) // 4):
            raise ValueError(f"empty or sparse race view {index + 1}")
    if case.startswith("timetrial_"):
        signature = hashlib.sha256(decoded[-1][1]).hexdigest()
        previous = race_frames.setdefault(signature, case)
        if previous != case:
            raise ValueError(f"{previous} and {case} ended with identical race views")


def check_cdda(spec: CaseSpec, log: str) -> list[str]:
    events = []
    for line in log.splitlines():
        if not line.startswith("gdrom: cdda "):
            continue
        play = re.fullmatch(r"gdrom: cdda play tracks (\d+)-(\d+) repeat (\d+) sectors (\d+)", line)
        change = re.fullmatch(r"gdrom: cdda (pause|resume) track (\d+)", line)
        if play and play.group(1) == play.group(2) and play.group(4) == AUDIO_TRACK_SECTORS.get(play.group(1)):
            events.append(("play", play.group(1)))
        elif change:
            events.append((change.group(1), change.group(2)))
        else:
            raise ValueError(f"unexpected CDDA event: {line!r}")
    if tuple(events) != spec.expected_cdda:
        raise ValueError(f"CDDA events {events} != expected {list(spec.expected_cdda)}")
    return [f"{act} {trk}" for act, trk in events]


def sector_coverage(reads: list[tuple[int, int]], start_fad: int, sectors: int) -> int:
    covered = set()
    stop = start_fad + sectors
    for fad, count in reads:
        if fad < stop and fad + count > start_fad:
            covered.update(range(max(fad, start_fad), min(fad + count, stop)))
    return len(covered)


def parse_vec_samples(log: str) -> list[tuple[int, str, str]]:
    """Return sorted (cycle, vec0_words, vec1_words) tuples from KR_WATCH_VEC output."""
    v0 = re.findall(
        rf"vec 0 pc={RESPONSE_VEC_ENTRY} hit=(\d+) cycle=(\d+) pr=[0-9a-f]{{8}} "
        r"address=[0-9a-f]{8} words=([0-9a-f]{8},[0-9a-f]{8},[0-9a-f]{8})",
        log,
    )
    v1 = re.findall(
        rf"vec 1 pc={RESPONSE_VEC_ENTRY} hit=(\d+) cycle=(\d+) pr=[0-9a-f]{{8}} "
        r"address=[0-9a-f]{8} words=([0-9a-f]{8},[0-9a-f]{8},[0-9a-f]{8})",
        log,
    )
    if not v0 or len(v0) != len(v1):
        raise ValueError(f"incomplete KR_WATCH_VEC trace: v0={len(v0)}, v1={len(v1)}")
    samples = []
    for idx, (a, b) in enumerate(zip(v0, v1), 1):
        if a[0] != str(idx) or b[0] != str(idx) or a[1] != b[1]:
            raise ValueError(f"misaligned vec sample at hit {idx}")
        cyc = int(a[1])
        if samples and cyc <= samples[-1][0]:
            raise ValueError(f"non-increasing vec cycle at hit {idx}")
        samples.append((cyc, a[2], b[2]))
    return samples


def parse_observations(
    case_name: str,
    log: str,
    *,
    follow_plan: list[tuple[int, str, int, str]] | None = None,
    require_audio: bool = True,
    allow_no_yuv: bool = False,
    allow_no_sq: bool = False,
) -> dict:
    """Parse and validate all behavioral and trace observations for one case run."""
    spec = CASES[case_name]
    check_errors(log)

    stop = summary_row(
        log,
        "cycle target at virtual cycle ",
        r"(\d+) \(frame (\d+)\)(?:, pr [0-9a-f]{8} sr [0-9a-f]{8})?",
    )
    cycles, stop_frame = int(stop.group(1)), int(stop.group(2))
    if cycles < spec.cycles or stop_frame != cycles // FRAME_CYCLES:
        raise ValueError(f"inconsistent cycle stop: {cycles} / frame {stop_frame}")

    metrics = summary_row(log, "yuv_textures=", r"(\d+) ta_blocks=(\d+) render_requests=(\d+)")
    yuv, ta_blocks, render_requests = map(int, metrics.groups())
    if (not allow_no_yuv and yuv < spec.min_yuv) or ta_blocks <= 0 or render_requests <= 0:
        raise ValueError(
            f"insufficient activity: yuv={yuv} (min {spec.min_yuv}), "
            f"ta_blocks={ta_blocks}, render_requests={render_requests}"
        )

    watch_rows = trace_rows(
        log,
        "watch ",
        r"([0-9a-f]{8}) hits=(\d+) first=(\d+) last=(\d+) first_pr=([0-9a-f]{8}) last_pr=([0-9a-f]{8})",
    )
    hits: dict[str, int] = {}
    first_cycles: dict[str, int] = {}
    for row in watch_rows:
        pc, cnt_s, first_s, last_s, first_pr, last_pr = row.groups()
        cnt, first, last = int(cnt_s), int(first_s), int(last_s)
        if pc in hits:
            raise ValueError(f"duplicate watch {pc}")
        if (first > last or last > cycles
                or (cnt == 0 and (first or last or first_pr != "00000000" or last_pr != "00000000"))
                or (cnt == 1 and (first != last or first_pr != last_pr))):
            raise ValueError(f"inconsistent watch times for {pc}")
        hits[pc] = cnt
        first_cycles[pc] = first

    if set(hits) != set(WATCH_FUNCTIONS):
        raise ValueError("watch set in trace differs from requested WATCH_FUNCTIONS")
    for req_pc in spec.required_watches:
        if hits[req_pc] <= 0:
            raise ValueError(f"required watch {req_pc} was never hit in {case_name}")
    if case_name == "adventure_start" and hits["8c05c6c0"] < 2:
        raise ValueError("adventure_start expected at least 2 movie plays (VLOGO + VINTRO)")
    if case_name == "multiplayer_2p" and hits["8c0ad8a0"] < 2:
        raise ValueError("multiplayer_2p expected at least 2 racer inits (P1 + P2)")

    # Verify Maple script sampling (fixed-frame or @<addr> following mode).
    raw_presses = re.findall(
        r"Maple frame (\d+) sampled script entry (\d+) \(0x([0-9A-F]+)\)(?: on port ([ABCD]))?",
        log,
    )
    presses = [(int(f), int(idx), mask, port or "A") for f, idx, mask, port in raw_presses]

    if follow_plan is None:
        expected_entries = parse_fixed_script(spec.script)
        if len(presses) != len(expected_entries):
            raise ValueError(f"sampled {len(presses)} script entries, expected {len(expected_entries)}")
        for i, ((s_frame, s_idx, s_mask, s_port), (e_port, e_frame, e_mask, _)) in enumerate(
            zip(presses, expected_entries), 1
        ):
            if s_idx != i or s_mask != e_mask or s_port != e_port:
                raise ValueError(
                    f"script entry #{i} mismatch: got ({s_port},{s_mask}) expected ({e_port},{e_mask})"
                )
            if not (e_frame <= s_frame <= e_frame + 25):
                raise ValueError(
                    f"script entry #{i} sampled at frame {s_frame}, expected near {e_frame}"
                )
    else:
        begun = re.findall(r"Maple frame (\d+) reached script wait (\d+) \(([0-9a-f]{8})\)", log)
        used_parts = max((p for p, _, _, _ in follow_plan), default=0)
        expected_waits = [(str(i), spec.wait_chain[i - 1]) for i in range(1, used_parts + 1)]
        if [(n, pc) for _, n, pc in begun] != expected_waits:
            raise ValueError(f"script waits {begun} did not match expected {expected_waits}")
        origins = [0] + [int(f) for f, _, _ in begun]
        if len(presses) != len(follow_plan):
            raise ValueError(f"follow sampled {len(presses)} script entries, expected {len(follow_plan)}")
        for i, ((s_frame, s_idx, s_mask, s_port), (part, e_port, rel, e_mask)) in enumerate(
            zip(presses, follow_plan), 1
        ):
            target_frame = origins[part] + rel
            if s_idx != i or s_mask != e_mask or s_port != e_port:
                raise ValueError(f"follow entry #{i} mismatch: got ({s_port},{s_mask}) expected ({e_port},{e_mask})")
            if not (target_frame <= s_frame <= target_frame + 25):
                raise ValueError(f"follow entry #{i} sampled at frame {s_frame}, expected near {target_frame}")

    # Verify GD-ROM sector coverage for expected files (either via BIOS gdrom: or native files:).
    transfers = re.findall(r"gdrom: (dma|pio) fad (\d+) count (\d+)", log)
    transfers += [
        ("pio" if unaligned else "dma", fad, cnt)
        for fad, cnt, unaligned in re.findall(
            r"files: read fad (\d+) count (\d+) -> [0-9a-f]{8}( unaligned)?", log
        )
    ]
    reads = [(int(fad), int(cnt)) for _, fad, cnt in transfers]
    dma_reads = sum(kind == "dma" for kind, _, _ in transfers)
    for fname in spec.full_files:
        start, secs = DISC_FILES[fname]
        got = sector_coverage(reads, start, secs)
        if got != secs:
            raise ValueError(f"incomplete disc read for {fname}: {got}/{secs} sectors")
    if not allow_no_yuv:
        for fname in spec.partial_files:
            start, secs = DISC_FILES[fname]
            got = sector_coverage(reads, start, secs)
            if got < 100:
                raise ValueError(f"expected movie stream reads for {fname}, got {got} sectors")

    music = check_cdda(spec, log)
    ta = parse_geometry(log)
    if allow_no_sq:
        if summary_row(log, "sq untracked=", r"\d+").group(0) != "0":
            raise ValueError("untracked store-queue writes present")
        sq = dict(windows={}, instructions=0)
    else:
        sq = parse_store_queues(log)
    audio = parse_audio(log) if require_audio else None

    obs = dict(
        cycles=cycles,
        frame=stop_frame,
        yuv_textures=yuv,
        ta_blocks=ta_blocks,
        render_requests=render_requests,
        dma_reads=dma_reads,
        music=music,
        hits=hits,
        sampled_frames=[f for f, _, _, _ in presses],
        ta=ta,
        sq=sq,
    )
    if audio is not None:
        obs["audio"] = audio
    if spec.watch_vec:
        samples = parse_vec_samples(log)
        raw_bytes = "".join(f"{v0}|{v1};" for _, v0, v1 in samples).encode("ascii")
        obs["physics_vec"] = dict(
            samples=len(samples),
            sha256=hashlib.sha256(raw_bytes).hexdigest(),
            final_v0=samples[-1][1],
            final_v1=samples[-1][2],
        )
    return obs


# ---------------------------------------------------------------------------
# Subprocess execution helpers
# ---------------------------------------------------------------------------

def run_headless(
    case_name: str,
    runner: Path,
    boot: Path,
    disc: Path,
    timeout: int,
    *,
    preview_requests: list[int] | None = None,
    follow_table: dict | None = None,
    with_audio: bool = True,
    extra_env: dict[str, str] | None = None,
    allow_no_yuv: bool = False,
    allow_no_sq: bool = False,
) -> tuple[dict, str, bytes]:
    spec = CASES[case_name]
    script = spec.script
    follow_plan = None
    if follow_table is not None and script:
        script, follow_plan = build_following_script(case_name, follow_table["cases"][case_name])

    env = {k: v for k, v in os.environ.items() if not k.upper().startswith("KR_")}
    env.update(
        KR_DISC=str(disc),
        KR_TIMEOUT=str(timeout),
        KR_ABORT_ON_MENU="1",
        KR_CYCLES=str(spec.cycles),
        KR_WATCH=WATCH_STR,
        KR_LOG_GDROM="1",
        KR_LOG_FILES="1",
        KR_LOG_SQ="1",
        KR_TEX_PROBE="1",
    )
    if spec.ports > 1:
        env["KR_MAPLE_PORTS"] = str(spec.ports)
    if script:
        env["KR_MAPLE_SCRIPT"] = script
    if spec.watch_vec:
        env["KR_WATCH_VEC"] = RESPONSE_VECTORS
    if preview_requests:
        env["KR_PREVIEW_REQUEST"] = ",".join(map(str, preview_requests))
        env["KR_PREVIEW_RGB"] = "1"
    if extra_env:
        env.update(extra_env)

    with tempfile.TemporaryDirectory(prefix="omrt-case-") as tmp:
        if with_audio:
            env["KR_AUDIO"] = str(Path(tmp) / "mix.wav")
        res = subprocess.run(
            [str(runner), str(boot)],
            env=env,
            cwd=tmp,
            stdout=subprocess.PIPE,
            stderr=subprocess.PIPE,
            timeout=timeout + 20,
        )
        log = res.stderr.decode("utf-8", errors="replace")
        if res.returncode != 0:
            check_errors(log)
            tail = [l for l in log.splitlines() if l.startswith("katana-recomp:") and "watch " not in l][-5:]
            raise ValueError(f"kr_headless exited {res.returncode}: {' | '.join(tail)}")
        obs = parse_observations(
            case_name,
            log,
            follow_plan=follow_plan,
            require_audio=with_audio,
            allow_no_yuv=allow_no_yuv,
            allow_no_sq=allow_no_sq,
        )
        if with_audio:
            obs["audio"].update(check_audio_tail(Path(env["KR_AUDIO"]), obs["audio"]["frames"]))
    return obs, log, res.stdout


def resolve_preview_requests(spec: CaseSpec, total_requests: int) -> list[int]:
    resolved: list[int] = []
    for req in spec.preview_requests:
        if req is None:
            if spec.split_screen_pair:
                # Pair the bottom half (total-1) and top half (total) of the final 2P frame.
                resolved.extend([total_requests - 1, total_requests])
            else:
                resolved.append(total_requests)
        else:
            resolved.append(req)
    return sorted(set(resolved))


# ---------------------------------------------------------------------------
# Control response comparison (neutral vs accel vs steer)
# ---------------------------------------------------------------------------

def changed_pixels(a: bytes, b: bytes) -> int:
    if len(a) != len(b) or len(a) % 3:
        raise ValueError("incompatible RGB buffers")
    if a == b:
        return 0
    return sum(a[i:i + 3] != b[i:i + 3] for i in range(0, len(a), 3))


def build_response_rows(
    batches: dict[str, list[tuple[dict, bytes]]],
    vec_traces: dict[str, list[tuple[int, str, str]]],
    requests: tuple[int, ...] = RESPONSE_REQUESTS,
) -> list[dict]:
    rows = []
    for i, req in enumerate(requests):
        cases_info = {}
        images = {}
        for cname in RESPONSE_CASES:
            fields, rgb = batches[cname][i]
            if fields["request"] != req or (fields["width"], fields["height"]) != (640, 480):
                raise ValueError(f"unexpected response capture for {cname} req {req}")
            cyc = fields["cycle"]
            points = vec_traces[cname]
            visit = bisect_right([p[0] for p in points], cyc)
            if visit == 0:
                raise ValueError(f"req {req} precedes first physics sample in {cname}")
            cases_info[cname] = dict(
                cycle=cyc,
                frame=cyc // FRAME_CYCLES,
                visit=visit,
                vec0=points[visit - 1][1],
                vec1=points[visit - 1][2],
                rgb_sha256=fields["rgb_sha256"],
            )
            images[cname] = rgb

        pairs = {}
        for left, right in RESPONSE_PAIRS:
            li, ri = cases_info[left], cases_info[right]
            pairs[f"{left}_vs_{right}"] = dict(
                pixels=changed_pixels(images[left], images[right]),
                vec0_differs=li["vec0"] != ri["vec0"],
                vec1_differs=li["vec1"] != ri["vec1"],
            )
        rows.append(dict(request=req, cases=cases_info, pairs=pairs))
    return rows


def verify_response_behavior(rows: list[dict]) -> None:
    """Assert shared identical prefix before frame 2600 and strong divergence after."""
    pre = [r for r in rows if r["cases"]["response_neutral"]["frame"] < RESPONSE_INPUT_FRAME]
    post = [r for r in rows if r["cases"]["response_neutral"]["frame"] >= RESPONSE_INPUT_FRAME + 15]
    if not pre or not post:
        raise ValueError("response window must span both before and after the control input")
    for r in pre:
        for pair, info in r["pairs"].items():
            if info["pixels"] != 0 or info["vec0_differs"] or info["vec1_differs"]:
                raise ValueError(f"unexpected divergence before input at req {r['request']} ({pair})")
    final = post[-1]
    for pair, info in final["pairs"].items():
        if info["pixels"] < 10_000:
            raise ValueError(f"insufficient visual response at req {final['request']} ({pair}): {info['pixels']} px")
        if not (info["vec0_differs"] or info["vec1_differs"]):
            raise ValueError(f"physics vectors did not diverge at req {final['request']} ({pair})")


def compare_response_reference(rows: list[dict], ref: dict) -> list[str]:
    errors = []
    if set(ref) != {str(r["request"]) for r in rows}:
        return ["response reference request set differs from checker"]
    for row in rows:
        key = str(row["request"])
        expected = ref[key]
        actual_digest = canonical_digest(row)
        if actual_digest != expected["digest_sha256"]:
            errors.append(
                f"response req {key} digest mismatch: got {actual_digest[:12]}, "
                f"expected {expected['digest_sha256'][:12]}"
            )
    return errors


# ---------------------------------------------------------------------------
# Save-state round-trip test (KR_STATE_TEST)
# ---------------------------------------------------------------------------

def parse_state_test_log(log: str, save_sp: int, stop_sp: int) -> None:
    m = re.search(
        rf"state: test: safe points (\d+) to {stop_sp} the same after loading the snapshot of (\d+)",
        log,
    )
    if not m or m.group(1) != m.group(2):
        raise ValueError(
            f"missing expected save-state verification line for safe points {save_sp}..{stop_sp}"
        )
    actual_sp = int(m.group(1))
    if not (save_sp <= actual_sp <= save_sp + 10 and actual_sp < stop_sp):
        raise ValueError(
            f"save-state snapshot taken at unexpected safe point {actual_sp} (expected {save_sp}..{save_sp + 10})"
        )


def run_state_test(
    runner: Path,
    boot: Path,
    disc: Path,
    timeout: int,
    *,
    follow_table: dict | None = None,
) -> float:
    spec = CASES[STATE_TEST_CASE]
    save_sp, stop_sp = STATE_TEST_WINDOW
    script = spec.script
    if follow_table is not None and script:
        script, _ = build_following_script(STATE_TEST_CASE, follow_table["cases"][STATE_TEST_CASE])
    env = {k: v for k, v in os.environ.items() if not k.upper().startswith("KR_")}
    env.update(
        KR_DISC=str(disc),
        KR_TIMEOUT=str(timeout),
        KR_ABORT_ON_MENU="1",
        KR_CYCLES=str(spec.cycles),
        KR_MAPLE_SCRIPT=script,
        KR_STATE_TEST=f"{save_sp}:{stop_sp}",
    )
    t0 = time.monotonic()
    with tempfile.TemporaryDirectory(prefix="omrt-state-") as tmp:
        res = subprocess.run(
            [str(runner), str(boot)],
            env=env,
            cwd=tmp,
            stdout=subprocess.PIPE,
            stderr=subprocess.PIPE,
            timeout=timeout + 30,
        )
    dt = time.monotonic() - t0
    log = res.stderr.decode("utf-8", errors="replace")
    if res.returncode != 0:
        tail = " | ".join(log.splitlines()[-4:])
        raise ValueError(f"KR_STATE_TEST exited {res.returncode}: {tail}")
    parse_state_test_log(log, save_sp, stop_sp)
    return dt


# ---------------------------------------------------------------------------
# GPU (kr_play --shot) vs CPU preview parity
# ---------------------------------------------------------------------------

def read_ppm(path: Path) -> tuple[int, int, bytes]:
    magic, size, maxval, pixels = path.read_bytes().split(b"\n", 3)
    width, height = map(int, size.split())
    if magic != b"P6" or maxval != b"255" or len(pixels) != width * height * 3:
        raise ValueError(f"malformed P6 PPM image: {path.name}")
    return width, height, pixels


def compare_rgb(expected: bytes, actual: bytes, tolerance: int = GPU_TOLERANCE) -> tuple[float, float, int]:
    """Return (identical_share, within_tolerance_share, pixels_beyond_tolerance)."""
    if len(expected) != len(actual) or len(expected) % 3:
        raise ValueError("incompatible RGB lengths")
    identical = close = 0
    for i in range(0, len(expected), 3):
        d = max(
            abs(expected[i] - actual[i]),
            abs(expected[i + 1] - actual[i + 1]),
            abs(expected[i + 2] - actual[i + 2]),
        )
        identical += d == 0
        close += d <= tolerance
    total = len(expected) // 3
    return identical / total, close / total, total - close


def composite_split_screen(bottom_rgb: bytes, top_rgb: bytes, width: int = 640, height: int = 480) -> bytes:
    """Combine a 2P split-screen render pair (top half from top_rgb, bottom half from bottom_rgb)."""
    expected_len = width * height * 3
    if len(bottom_rgb) != expected_len or len(top_rgb) != expected_len:
        raise ValueError("unexpected split-screen RGB dimensions")
    half = (height // 2) * width * 3
    return top_rgb[:half] + bottom_rgb[half:]


def gpu_display_wrapper(prefer_xvfb: bool = True) -> tuple[list[str], bool]:
    """Return (cmd_prefix, clear_wayland). Prefers xvfb-run on Linux to avoid desktop popups."""
    if os.name == "nt" or sys.platform == "darwin":
        return [], False
    if prefer_xvfb and shutil.which("xvfb-run"):
        return ["xvfb-run", "-a", "-s", "-screen 0 1280x960x24"], True
    if os.environ.get("DISPLAY") or os.environ.get("WAYLAND_DISPLAY"):
        return [], False
    if shutil.which("xvfb-run"):
        return ["xvfb-run", "-a", "-s", "-screen 0 1280x960x24"], True
    raise ValueError("no display and no xvfb-run installed")


def resolve_concrete_script(case_name: str, log: str, follow_table: dict) -> str:
    """Resolve an @<addr> following script to concrete frame numbers for kr_play (no KR_TRACE)."""
    _, follow_plan = build_following_script(case_name, follow_table["cases"][case_name])
    begun = re.findall(r"Maple frame (\d+) reached script wait (\d+) \(([0-9a-f]{8})\)", log)
    origins = [0] + [int(f) for f, _, _ in begun]
    return ",".join(
        f"{'' if port == 'A' else port}{origins[part] + rel}:{mask.lower()}"
        for part, port, rel, mask in follow_plan
    )


def capture_gpu_shot(
    play: Path,
    boot: Path,
    disc: Path,
    case_name: str,
    request: int,
    timeout: int,
    wrapper: list[str],
    clear_wayland: bool,
    *,
    script_override: str | None = None,
) -> tuple[int, int, bytes]:
    spec = CASES[case_name]
    env = {k: v for k, v in os.environ.items() if not k.upper().startswith("KR_")}
    if os.name == "nt":
        env["KR_SHOT_HIDDEN"] = "1"
        env["KR_PLAY_NO_BOXES"] = "1"
    if clear_wayland:
        env.pop("WAYLAND_DISPLAY", None)
    script = script_override if script_override is not None else spec.script
    if script:
        env["KR_MAPLE_SCRIPT"] = script
    if spec.ports > 1:
        env["KR_MAPLE_PORTS"] = str(spec.ports)
    with tempfile.TemporaryDirectory(prefix="omrt-play-") as tmp:
        ppm = Path(tmp) / "shot.ppm"
        cmd = [
            *wrapper,
            str(play),
            str(boot),
            "--disc", str(disc),
            "--scale", "1",
            "--unthrottled",
            "--mute",
            "--shot", f"{request}={ppm}",
        ]
        res = subprocess.run(cmd, cwd=tmp, env=env, capture_output=True, text=True, timeout=timeout)
        if res.returncode != 0 or not ppm.is_file():
            tail = " | ".join(res.stderr.splitlines()[-3:])
            raise ValueError(f"kr_play exited {res.returncode} for {case_name} req {request}: {tail}")
        return read_ppm(ppm)


# ---------------------------------------------------------------------------
# Pinned reference comparison helpers
# ---------------------------------------------------------------------------

def summary_pin_record(obs: dict) -> dict:
    return dict(
        cycles=obs["cycles"],
        frame=obs["frame"],
        render_requests=obs["render_requests"],
        yuv_textures=obs["yuv_textures"],
        polygons=obs["ta"]["polygons"],
        audio_frames=obs["audio"]["frames"],
        audio_peak=obs["audio"]["peak"],
        audio_fnv64=obs["audio"]["fnv64"],
        summary_sha256=canonical_digest(obs),
    )


def preview_pin_record(fields: dict) -> dict:
    return dict(
        request=fields["request"],
        cycle=fields["cycle"],
        frame=fields["cycle"] // FRAME_CYCLES,
        width=fields["width"],
        height=fields["height"],
        triangles=fields["triangles"],
        nonblack=fields["nonblack"],
        rgb_fnv64=fields["rgb_fnv64"],
        rgb_sha256=fields["rgb_sha256"],
        metadata_sha256=canonical_digest(fields),
    )


def compare_summary_pin(case_name: str, obs: dict, ref_entry: dict) -> list[str]:
    actual = summary_pin_record(obs)
    diffs = []
    for key in ("cycles", "frame", "render_requests", "yuv_textures", "polygons",
                "audio_frames", "audio_peak", "audio_fnv64", "summary_sha256"):
        if actual[key] != ref_entry.get(key):
            diffs.append(f"{key}: got {actual[key]}, expected {ref_entry.get(key)}")
    return diffs


def compare_preview_pins(case_name: str, decoded_frames: list[tuple[dict, bytes]], ref_list: list[dict]) -> list[str]:
    if len(decoded_frames) != len(ref_list):
        return [f"preview count mismatch: got {len(decoded_frames)}, expected {len(ref_list)}"]
    diffs = []
    for (fields, _), expected in zip(decoded_frames, ref_list):
        actual = preview_pin_record(fields)
        for key in ("request", "width", "height", "rgb_fnv64", "rgb_sha256", "metadata_sha256"):
            if actual[key] != expected.get(key):
                diffs.append(f"req {actual['request']} {key}: got {actual[key]}, expected {expected.get(key)}")
    return diffs


# ---------------------------------------------------------------------------
# Main runner
# ---------------------------------------------------------------------------

def print_table(rows: list[tuple[str, str, str, str]]) -> None:
    headers = ("Check", "Status", "Time", "Details")
    widths = [max(len(h), *(len(r[i]) for r in rows)) for i, h in enumerate(headers)]
    sep = "  "
    print(sep.join(h.ljust(w) for h, w in zip(headers, widths)))
    print(sep.join("-" * w for w in widths))
    for row in rows:
        print(sep.join(val.ljust(w) for val, w in zip(row, widths)))


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(
        description=__doc__,
        formatter_class=argparse.RawDescriptionHelpFormatter,
    )
    parser.add_argument("--runner", required=True, type=Path, help="path to kr_headless executable")
    parser.add_argument("--boot", required=True, type=Path, help="path to US V1.001 1ST_READ.BIN")
    parser.add_argument("--disc", required=True, type=Path, help="path to extracted tracks folder (with disc.toc)")
    parser.add_argument("--play", type=Path, help="optional path to kr_play executable for GPU vs CPU parity")
    pick = parser.add_mutually_exclusive_group()
    pick.add_argument("--suite", choices=tuple(SUITES), default="all", help="case suite to run (default: all)")
    pick.add_argument("--case", choices=tuple(CASES), help="run a single named case")
    parser.add_argument("--follow", action="store_true", help="use @<addr> function-wait scripts from data/script-waits-us-v1.001.json")
    parser.add_argument("--native", action="store_true", help="verify behavioral invariants for native-library builds (no exact baseline cycle pin)")
    parser.add_argument("--no-response", action="store_true", help="skip multi-frame neutral/accel/steer response comparison")
    parser.add_argument("--no-state-test", action="store_true", help="skip KR_STATE_TEST save-state round-trip check")
    parser.add_argument("--no-gpu", action="store_true", help="skip GPU vs CPU parity check even if --play is set")
    parser.add_argument("--update", action="store_true", help="refresh pinned JSON reference files in data/ (requires --suite all without --follow)")
    parser.add_argument("--timeout", type=int, default=180, help="per-case headless timeout in seconds (default: 180)")
    parser.add_argument("--play-timeout", type=int, default=300, help="per-case kr_play timeout in seconds (default: 300)")
    parser.add_argument("--json", action="store_true", help="emit machine-readable JSON summary at the end")
    args = parser.parse_args(argv)

    if args.timeout < 1 or args.play_timeout < 1:
        parser.error("timeouts must be positive")
    if args.update and args.native:
        parser.error("--native cannot be combined with --update of the baseline")
    if args.update and (args.no_response or args.no_state_test):
        parser.error("--update requires the response and state checks")
    if args.update and (args.case or args.suite != "all" or args.follow):
        parser.error("--update requires --suite all without --case or --follow")

    runner = args.runner.resolve(strict=True)
    boot = args.boot.resolve(strict=True)
    disc = args.disc.resolve(strict=True)
    play = args.play.resolve(strict=True) if args.play else None

    provenance = {}
    if args.update:
        from build_dc import baseline_metadata
        try:
            provenance = baseline_metadata(runner, boot)
        except (ValueError, OSError, subprocess.SubprocessError) as exc:
            parser.error(str(exc))
    tool = load_preview_tool()
    verify_inputs(boot, disc)

    summary_ref = read_json_strict(SUMMARY_REF) if (not args.update and SUMMARY_REF.is_file()) else None
    preview_ref = read_json_strict(PREVIEW_REF) if (not args.update and PREVIEW_REF.is_file()) else None
    response_ref = read_json_strict(RESPONSE_REF) if (not args.update and RESPONSE_REF.is_file()) else None
    waits_ref = read_json_strict(WAITS_REF) if WAITS_REF.is_file() else None
    if args.follow:
        if waits_ref is None:
            raise ValueError(f"missing wait table {WAITS_REF}")
        validate_wait_table(waits_ref)

    selected = [args.case] if args.case else list(SUITES[args.suite])
    table_rows: list[tuple[str, str, str, str]] = []
    failures: list[str] = []

    new_summaries: dict[str, dict] = {}
    new_previews: dict[str, list[dict]] = {}
    new_waits: dict[str, list[dict]] = {}
    cpu_frames_cache: dict[tuple[str, int], bytes] = {}
    final_req_cache: dict[str, int] = {}
    resolved_scripts: dict[str, str] = {}

    t_all = time.monotonic()

    # 1. Execute every selected reference case (summary + audio + CPU previews + watches).
    audio_tails: dict[str, str] = {}
    race_frames: dict[str, str] = {}
    for case_name in selected:
        spec = CASES[case_name]
        t0 = time.monotonic()
        try:
            # Determine preview request numbers: from pinned preview_ref, or quick discovery when updating/native.
            if not args.update and not args.native and preview_ref and case_name in preview_ref["cases"]:
                req_nums = [entry["request"] for entry in preview_ref["cases"][case_name]]
            else:
                obs_probe, _, _ = run_headless(
                    case_name, runner, boot, disc, args.timeout,
                    preview_requests=None, follow_table=waits_ref if args.follow else None,
                    with_audio=False, allow_no_yuv=args.native, allow_no_sq=args.native,
                )
                req_nums = resolve_preview_requests(spec, obs_probe["render_requests"])

            obs, log, payload = run_headless(
                case_name, runner, boot, disc, args.timeout,
                preview_requests=req_nums,
                follow_table=waits_ref if args.follow else None,
                with_audio=True, allow_no_yuv=args.native, allow_no_sq=args.native,
            )
            decoded = tool.decode_many(log, payload, req_nums)
            final_req_cache[case_name] = obs["render_requests"]
            if args.follow and spec.script:
                resolved_scripts[case_name] = resolve_concrete_script(case_name, log, waits_ref)
            for fields, rgb in decoded:
                cpu_frames_cache[(case_name, fields["request"])] = rgb

            if args.update:
                new_summaries[case_name] = summary_pin_record(obs)
                new_previews[case_name] = [preview_pin_record(f) for f, _ in decoded]
                new_waits[case_name] = extract_wait_chain_from_log(case_name, log)
                # Validate generated wait script immediately!
                build_following_script(case_name, new_waits[case_name])
                status = "UPDATED"
                detail = (
                    f"f={obs['frame']} rr={obs['render_requests']} "
                    f"audio={obs['audio']['fnv64']} px={len(decoded)}"
                )
            elif args.native:
                errs = []
                track = spec.expected_cdda[-1][1]
                signature = obs["audio"]["tail_sha256"]
                previous = audio_tails.setdefault(signature, track)
                if previous != track:
                    errs.append(f"tracks {previous} and {track} have identical final audio")
                if len(decoded) != len(req_nums) or not decoded:
                    errs.append("missing native previews")
                for fields, rgb in decoded:
                    try:
                        check_native_preview(fields, rgb)
                    except ValueError as exc:
                        errs.append(f"req {fields['request']} {exc}")
                if not errs:
                    try:
                        check_native_scene(case_name, decoded, race_frames)
                    except ValueError as exc:
                        errs.append(str(exc))
                if errs:
                    status = "FAIL"
                    detail = "; ".join(errs[:2])
                    failures.append(f"{case_name}: {'; '.join(errs)}")
                else:
                    status = "PASS"
                    detail = (
                        f"native f={obs['frame']} rr={obs['render_requests']} "
                        f"tail={signature[:12]} active={obs['audio']['tail_active']} "
                        f"audio={obs['audio']['fnv64']} previews={len(decoded)}/{len(decoded)}"
                    )
            else:
                errs = []
                if summary_ref is None or case_name not in summary_ref["cases"]:
                    errs.append("missing summary pin")
                else:
                    errs.extend(compare_summary_pin(case_name, obs, summary_ref["cases"][case_name]))
                if preview_ref is None or case_name not in preview_ref["cases"]:
                    errs.append("missing preview pin")
                else:
                    errs.extend(compare_preview_pins(case_name, decoded, preview_ref["cases"][case_name]))
                if errs:
                    status = "FAIL"
                    detail = "; ".join(errs[:2])
                    failures.append(f"{case_name}: {'; '.join(errs)}")
                else:
                    status = "PASS"
                    detail = (
                        f"f={obs['frame']} rr={obs['render_requests']} "
                        f"audio={obs['audio']['fnv64']} previews={len(decoded)}/{len(decoded)}"
                    )
        except Exception as exc:
            status = "FAIL"
            detail = str(exc)
            failures.append(f"{case_name}: {exc}")
        dt = time.monotonic() - t0
        table_rows.append((case_name, status, f"{dt:5.1f}s", detail))

    # 2. Multi-frame control response check (neutral vs accel vs steer).
    run_resp = (
        not args.no_response
        and all(c in selected for c in RESPONSE_CASES)
    )
    new_response: dict[str, dict] | None = None
    if run_resp:
        t0 = time.monotonic()
        try:
            batches = {}
            vec_traces = {}
            resp_reqs = list(RESPONSE_REQUESTS)
            if args.native:
                # Native builds may reach the input frame on a slightly different render request.
                # Sample around the end of the run (before and after the 300-frame control input).
                total_rr = min(
                    (final_req_cache[c] for c in RESPONSE_CASES if c in final_req_cache),
                    default=0,
                )
                if total_rr and total_rr > 460:
                    resp_reqs = sorted({
                        max(1, total_rr - 450), max(1, total_rr - 320),
                        max(1, total_rr - 240), max(1, total_rr - 180),
                        max(1, total_rr - 120), max(1, total_rr - 60),
                        total_rr,
                    })
            for cname in RESPONSE_CASES:
                _, log, payload = run_headless(
                    cname, runner, boot, disc, args.timeout,
                    preview_requests=resp_reqs,
                    follow_table=waits_ref if args.follow else None,
                    with_audio=False, allow_no_yuv=args.native, allow_no_sq=args.native,
                )
                batches[cname] = tool.decode_many(log, payload, resp_reqs)
                vec_traces[cname] = parse_vec_samples(log)
            rows = build_response_rows(batches, vec_traces, tuple(resp_reqs))
            if not args.native:
                verify_response_behavior(rows)
            else:
                # Native runs use @<addr> waits so input frame shifts; verify pre-input identity
                # (first sample) and strong post-input divergence (final sample).
                first_pairs = rows[0]["pairs"]
                last_pairs_chk = rows[-1]["pairs"]
                for pair, info in first_pairs.items():
                    if info["pixels"] != 0 or info["vec0_differs"] or info["vec1_differs"]:
                        raise ValueError(f"native response diverged early at req {rows[0]['request']} ({pair})")
                for pair, info in last_pairs_chk.items():
                    if info["pixels"] < 10_000 or not (info["vec0_differs"] or info["vec1_differs"]):
                        raise ValueError(f"insufficient native response divergence at req {rows[-1]['request']} ({pair})")
            last_pairs = rows[-1]["pairs"]
            if args.update:
                new_response = {
                    str(r["request"]): dict(
                        frame=r["cases"]["response_neutral"]["frame"],
                        pixels_n_a=r["pairs"]["response_neutral_vs_response_accel"]["pixels"],
                        pixels_n_s=r["pairs"]["response_neutral_vs_response_steer"]["pixels"],
                        pixels_a_s=r["pairs"]["response_accel_vs_response_steer"]["pixels"],
                        digest_sha256=canonical_digest(r),
                    )
                    for r in rows
                }
                status = "UPDATED"
                detail = (
                    f"{len(rows)} reqs; final px N/A={last_pairs['response_neutral_vs_response_accel']['pixels']} "
                    f"A/S={last_pairs['response_accel_vs_response_steer']['pixels']}"
                )
            elif args.native:
                status = "PASS"
                detail = (
                    f"native {len(rows)} reqs; pre=0px; post N/A={last_pairs['response_neutral_vs_response_accel']['pixels']} "
                    f"A/S={last_pairs['response_accel_vs_response_steer']['pixels']}"
                )
            else:
                errs = []
                if response_ref is None:
                    errs.append("missing response reference JSON")
                else:
                    errs.extend(compare_response_reference(rows, response_ref["requests"]))
                if errs:
                    status = "FAIL"
                    detail = "; ".join(errs[:2])
                    failures.append(f"response_check: {'; '.join(errs)}")
                else:
                    status = "PASS"
                    detail = (
                        f"{len(rows)} reqs; pre=0px; post N/A={last_pairs['response_neutral_vs_response_accel']['pixels']} "
                        f"A/S={last_pairs['response_accel_vs_response_steer']['pixels']}"
                    )
        except Exception as exc:
            status = "FAIL"
            detail = str(exc)
            failures.append(f"response_check: {exc}")
        table_rows.append(("response_check", status, f"{time.monotonic() - t0:5.1f}s", detail))

    # 3. Save-state round-trip check (KR_STATE_TEST).
    if not args.no_state_test and (STATE_TEST_CASE in selected):
        try:
            dt = run_state_test(
                runner, boot, disc, args.timeout,
                follow_table=waits_ref if args.follow else None,
            )
            save_sp, stop_sp = STATE_TEST_WINDOW
            table_rows.append((
                "state_roundtrip",
                "PASS",
                f"{dt:5.1f}s",
                f"{STATE_TEST_CASE} safe points {save_sp}..{stop_sp} exact match",
            ))
        except Exception as exc:
            failures.append(f"state_roundtrip: {exc}")
            table_rows.append(("state_roundtrip", "FAIL", "  0.0s", str(exc)))

    # 4. GPU (kr_play --shot) vs CPU preview parity check.
    if play and not args.no_gpu:
        wrapper, clear_wayland = gpu_display_wrapper(prefer_xvfb=True)
        for cname, fixed_req, is_split in GPU_PARITY_CASES:
            if cname not in selected:
                continue
            t0 = time.monotonic()
            try:
                req = fixed_req if fixed_req is not None else final_req_cache.get(cname)
                if req is None:
                    raise ValueError(f"missing CPU frame cache for {cname}")
                if is_split:
                    bot_rgb = cpu_frames_cache.get((cname, req - 1))
                    top_rgb = cpu_frames_cache.get((cname, req))
                    if bot_rgb is None or top_rgb is None:
                        raise ValueError(f"missing split-screen CPU frame pair ({req - 1}, {req}) for {cname}")
                    cpu_rgb = composite_split_screen(bot_rgb, top_rgb)
                else:
                    cpu_rgb = cpu_frames_cache.get((cname, req))
                    if cpu_rgb is None:
                        raise ValueError(f"missing CPU frame {req} for {cname}")
                w, h, gpu_rgb = capture_gpu_shot(
                    play, boot, disc, cname, req, args.play_timeout, wrapper, clear_wayland,
                    script_override=resolved_scripts.get(cname),
                )
                if (w, h) != (640, 480):
                    raise ValueError(f"unexpected GPU dimensions {w}x{h}")
                identical, close, beyond = compare_rgb(cpu_rgb, gpu_rgb)
                ok = close >= GPU_REQUIRED
                if not ok:
                    failures.append(
                        f"gpu:{cname} req={req}: {close:.4%} within {GPU_TOLERANCE}/255 (< {GPU_REQUIRED:.0%})"
                    )
                table_rows.append((
                    f"gpu:{cname}",
                    "PASS" if ok else "FAIL",
                    f"{time.monotonic() - t0:5.1f}s",
                    f"req={req} within_{GPU_TOLERANCE}={close:.4%} identical={identical:.4%} beyond={beyond}",
                ))
            except Exception as exc:
                failures.append(f"gpu:{cname}: {exc}")
                table_rows.append((f"gpu:{cname}", "FAIL", f"{time.monotonic() - t0:5.1f}s", str(exc)))

    # 5. Write refreshed pin files when --update succeeded with zero errors.
    if args.update:
        if failures:
            print_table(table_rows)
            print(f"\nRefusing to update references due to {len(failures)} failure(s).", file=sys.stderr)
            return 1
        if baseline_metadata(runner, boot) != provenance:
            parser.error("runner or toolkit changed during baseline refresh")
        meta = dict(
            build_id="dreamcast-us",
            product="T36804N V1.001",
            **provenance,
        )
        SUMMARY_REF.write_text(
            json.dumps(dict(**meta, cases=new_summaries), indent=2) + "\n",
            encoding="utf-8",
        )
        PREVIEW_REF.write_text(
            json.dumps(dict(**meta, cases=new_previews), indent=2) + "\n",
            encoding="utf-8",
        )
        WAITS_REF.write_text(
            json.dumps(
                dict(
                    **meta,
                    seed_function=SEED_FUNCTION,
                    seed=BASELINE_SEED,
                    wait_roles=WAIT_ROLES,
                    cases=new_waits,
                ),
                indent=2,
            ) + "\n",
            encoding="utf-8",
        )
        if new_response is not None:
            RESPONSE_REF.write_text(
                json.dumps(
                    dict(
                        **meta,
                        input_frame=RESPONSE_INPUT_FRAME,
                        cases=list(RESPONSE_CASES),
                        requests=new_response,
                    ),
                    indent=2,
                ) + "\n",
                encoding="utf-8",
            )

    total_dt = time.monotonic() - t_all
    if args.json:
        print(json.dumps(
            dict(
                passed=not failures,
                elapsed_s=round(total_dt, 2),
                rows=[dict(check=a, status=b, elapsed=c.strip(), details=d) for a, b, c, d in table_rows],
                failures=failures,
            ),
            indent=2,
        ))
    else:
        print_table(table_rows)
        verdict = "ALL CHECKS PASSED" if not failures else f"{len(failures)} CHECK(S) FAILED"
        print(f"\n{verdict} in {total_dt:.1f}s ({len(table_rows)} checks).")
        if failures:
            for msg in failures:
                print(f"  FAIL: {msg}", file=sys.stderr)
    return 0 if not failures else 1


if __name__ == "__main__":
    sys.exit(main())
