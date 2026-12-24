#!/usr/bin/env python3
"""Profile the library boundary at run time across gameplay, save, and multiplayer scenarios.

The static boundary table in data/library-boundary-us-v1.001.tsv cannot follow function
pointers, handle vtables, or tail-jump dispatchers. Running a Katana trace build with
KR_BOUNDARY set to the game's code range records every library call, argument sample,
stub target, callback into game code, and direct hardware access.

    python3 -B tools/profile_boundary.py PATH_TO_RUNNER \
        ../work/boot/1ST_READ.BIN ../work/tracks ../work/profile

The runner must be a Katana trace build of the Dreamcast US V1.001 1ST_READ.BIN with the
patches in patches/katana-recomp applied (specifically 0002 for syThrd preemptive thread
switches during CRI Sofdec playback). The output directory must be new or empty and
outside any Git checkout: it receives one log per case, a vmu/ folder for memory-unit
cases, and the merged boundary-profile.tsv.
"""

import argparse
from concurrent.futures import ThreadPoolExecutor
import hashlib
import json
import os
from pathlib import Path
import re
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[1]
GAME = "8c05c6a0:8c0dad20"          # verified GCC game code range; libraries lie on both sides
KNOWN = ROOT / "data/known-files.json"
MERGE = ROOT / "katana-recomp/tools/boundary_profile.py"
NAMES = ROOT / "symbols/mrt_dc_us_v1.001.csv"
STATIC = ROOT / "data/library-boundary-us-v1.001.tsv"

# Each case: (virtual_cycles, maple_script, ports, uses_vmu)
# Button bits (active-high Maple masks): 0002=B, 0004=A, 0008=Start, 0010=Up, 0020=Down,
# 0040=Left, 0080=Right, 0200=Y, 0400=X. Port B entries use the 'B' prefix.
CASES = {
    "boot-demo": (
        30_000_000_000,
        "",
        1,
        False,
    ),
    "menus-options": (
        5_700_000_000,
        (
            "350:0008,361:0000,500:0008,510:0000,820:0008,830:0000,"
            "890:0020,900:0000,930:0020,940:0000,980:0004,990:0000,"
            "1060:0040,1070:0000,1100:0080,1110:0000,1140:0020,1150:0000,"
            "1180:0040,1190:0000,1220:0020,1230:0000,1260:0040,1270:0000,"
            "1300:0020,1310:0000,1340:0080,1350:0000,1380:0040,1390:0000,"
            "1420:0020,1430:0000,1460:0020,1470:0000,1510:0004,1520:0000"
        ),
        1,
        False,
    ),
    "adventure-btm": (
        15_000_000_000,
        (
            "350:0008,361:0000,500:0008,510:0000,820:0008,830:0000,"
            "900:0004,910:0000,980:0004,990:0000,1060:0004,1070:0000,"
            "1350:0008,1361:0000,1500:0004,1510:0000,1580:0004,1590:0000,"
            "1620:0004,1630:0000,1660:0004,1670:0000,1710:0004,1720:0000,"
            "1830:0004,1840:0000,1970:0004,1980:0000,"
            "2300:0004,2600:0044,2700:0004,2900:0084,3000:0004,"
            "3200:0204,3230:0004,3400:0404,3430:0004,3600:0002,3650:0004,"
            "3800:0008,3810:0000,3900:0008,3910:0000,4000:0004,4400:0000"
        ),
        1,
        False,
    ),
    "timetrial-blizzard": (
        16_700_000_000,
        (
            "350:0008,361:0000,500:0008,510:0000,820:0008,830:0000,"
            "890:0020,900:0000,950:0004,960:0000,1040:0004,1050:0000,"
            "1130:0004,1140:0000,1260:0004,1270:0000,1340:0004,1350:0000,"
            "1380:0004,1390:0000,1420:0004,1430:0000,1470:0004,1480:0000,"
            "1600:0004,1610:0000,1950:0004,2250:0084,2380:0004,2600:0044,"
            "2720:0004,3000:0004,3400:0084,3700:0044,4000:0004,"
            "4200:0008,4210:0000,4300:0008,4310:0000,4400:0004,4900:0000"
        ),
        1,
        False,
    ),
    "vmu-save": (
        10_000_000_000,
        (
            "350:0008,361:0000,500:0008,510:0000,820:0008,830:0000,"
            "900:0004,910:0000,980:0004,990:0000,1150:0008,1161:0000,"
            "1350:0004,1360:0000,1430:0004,1440:0000,1470:0004,1480:0000,"
            "1510:0004,1520:0000,1560:0004,1570:0000,1680:0004,1690:0000,"
            "1850:0008,1860:0000,1910:0020,1920:0000,1960:0004,1970:0000,"
            "2050:0004,2060:0000,2180:0004,2190:0000,2350:0004,2360:0000,"
            "2500:0004,2510:0000,2620:0004,2630:0000,2750:0004,2760:0000"
        ),
        1,
        True,
    ),
    "vmu-load": (
        8_000_000_000,
        (
            "350:0008,361:0000,500:0008,510:0000,820:0008,830:0000,"
            "900:0004,910:0000,970:0020,980:0000,1020:0004,1030:0000,"
            "1140:0004,1150:0000,1260:0004,1270:0000,1400:0004,1410:0000,"
            "1600:0004,1610:0000,1950:0004,2300:0000"
        ),
        1,
        True,
    ),
    "vs-2player": (
        11_000_000_000,
        (
            "350:0008,361:0000,500:0008,510:0000,820:0008,830:0000,"
            "890:0020,900:0000,950:0004,960:0000,1040:0004,1050:0000,"
            "1220:0004,1230:0000,1250:0080,1260:0000,1310:0004,1320:0000,"
            "1380:0004,1390:0000,1450:0004,1460:0000,B1450:0004,B1460:0000,"
            "1550:0004,1560:0000,1650:0004,1660:0000,1800:0004,1810:0000,"
            "2000:0004,B2000:0004,2300:0044,B2300:0084,"
            "2600:0004,B2600:0004,3100:0000,B3100:0000"
        ),
        2,
        False,
    ),
}


def outside_checkout(path: Path) -> Path:
    resolved = path.resolve()
    for parent in (resolved, *resolved.parents):
        if parent == ROOT or (parent / ".git").exists():
            raise ValueError(f"choose an output directory outside Git checkouts ({parent})")
    return resolved


def expected_boot_sha256() -> str:
    builds = json.loads(KNOWN.read_text(encoding="utf-8"))["builds"]
    for build in builds:
        if build["id"] == "dreamcast-us":
            return build["boot_file"]["sha256"].lower()
    raise ValueError(f"dreamcast-us entry not found in {KNOWN}")


def verify_inputs(boot: Path, tracks: Path) -> None:
    if not boot.is_file():
        raise ValueError(f"boot executable not found: {boot}")
    digest = hashlib.sha256(boot.read_bytes()).hexdigest().lower()
    want = expected_boot_sha256()
    if digest != want:
        raise ValueError(f"{boot}: SHA-256 {digest} does not match dreamcast-us ({want})")
    if not (tracks / "disc.toc").is_file():
        raise ValueError(f"disc.toc not found inside tracks directory: {tracks}")


def environment(case: str, tracks: Path, vmu_dir: Path, timeout: int) -> dict:
    cycles, script, ports, uses_vmu = CASES[case]
    env = {k: v for k, v in os.environ.items() if not k.upper().startswith("KR_")}
    env.update(
        KR_DISC=str(tracks),
        KR_TIMEOUT=str(timeout),
        KR_ABORT_ON_MENU="1",
        KR_CYCLES=str(cycles),
        KR_BOUNDARY=GAME,
    )
    if script:
        env["KR_MAPLE_SCRIPT"] = script
    if ports > 1:
        env["KR_MAPLE_PORTS"] = str(ports)
    if uses_vmu:
        env["KR_MAPLE_MEMORY"] = str(vmu_dir)
    return env


def run_case(case: str, runner: Path, boot: Path, tracks: Path, out: Path, vmu_dir: Path, timeout: int) -> Path:
    log = out / f"{case}.log"
    with tempfile.TemporaryDirectory(prefix="mrt-profile-") as tmp:
        result = subprocess.run(
            [str(runner), str(boot)],
            env=environment(case, tracks, vmu_dir, timeout),
            cwd=tmp,
            timeout=timeout + 15,
            stdout=subprocess.PIPE,
            stderr=subprocess.STDOUT,
        )
    log.write_bytes(result.stdout)
    if result.returncode:
        raise ValueError(f"{case}: the runner stopped with status {result.returncode}; see {log}")
    text = result.stdout.decode("utf-8", errors="replace")
    match = re.search(r"katana-recomp: boundary range=\S+ .*?unfinished=(\d+)", text)
    if not match:
        raise ValueError(f"{case}: no boundary profile in the log. Is the runner a trace build of katana-recomp?")
    unfinished = int(match.group(1))
    if unfinished:
        print(
            f"profile_boundary: warning: {case} reported unfinished={unfinished} interrupts; "
            f"apply patches/katana-recomp/0002-boundary-profile-resume-across-thread-switch.patch",
            file=sys.stderr,
        )
    return log


def main() -> int:
    parser = argparse.ArgumentParser(description="Profile the game's library boundary across scripted Dreamcast runs.")
    parser.add_argument("runner", type=Path, help="local Katana trace executable built from 1ST_READ.BIN")
    parser.add_argument("boot", type=Path, help="local US V1.001 1ST_READ.BIN")
    parser.add_argument("tracks", type=Path, help="track directory produced by dcdisc.py tracks")
    parser.add_argument("out", type=Path, help="new or empty directory outside any Git checkout")
    parser.add_argument("--case", action="append", choices=list(CASES), help="profile only this case (repeatable)")
    parser.add_argument("--timeout", type=int, default=240, help="seconds per case (default 240)")
    parser.add_argument("--jobs", type=int, default=2, help="independent cases to run in parallel (default 2)")
    args = parser.parse_args()
    try:
        if args.timeout < 1 or args.jobs < 1:
            raise ValueError("--timeout and --jobs must be positive")
        out = outside_checkout(args.out)
        out.mkdir(parents=True, exist_ok=True)
        if any(out.iterdir()):
            raise ValueError(f"{out} is not empty")
        verify_inputs(args.boot, args.tracks)
        runner = args.runner.resolve(strict=True)
        boot = args.boot.resolve()
        tracks = args.tracks.resolve()
        cases = args.case or list(CASES)

        vmu_dir = out / "vmu"
        if any(CASES[c][3] for c in cases):
            vmu_dir.mkdir()

        # vmu-load reads the save created by vmu-save, so keep those two sequential if both run.
        logs_by_case = {}
        serial = [c for c in ("vmu-save", "vmu-load") if c in cases]
        parallel = [c for c in cases if c not in serial]

        def run_serial() -> None:
            for case in serial:
                logs_by_case[case] = run_case(case, runner, boot, tracks, out, vmu_dir, args.timeout)

        with ThreadPoolExecutor(max_workers=args.jobs) as pool:
            futures = {}
            if serial:
                futures["__serial__"] = pool.submit(run_serial)
            for case in parallel:
                futures[case] = pool.submit(run_case, case, runner, boot, tracks, out, vmu_dir, args.timeout)
            for key, future in futures.items():
                res = future.result()
                if key != "__serial__":
                    logs_by_case[key] = res

        logs = [logs_by_case[c] for c in cases]
        merged = out / "boundary-profile.tsv"
        command = [
            sys.executable, "-I", "-B", str(MERGE),
            *map(str, logs),
            "--names", str(NAMES),
            "--static", str(STATIC),
            "--tsv", str(merged),
        ]
        summary = subprocess.run(command, capture_output=True, text=True, timeout=120)
        if summary.returncode:
            raise ValueError(summary.stderr.strip() or "boundary_profile.py merge failed")
    except (OSError, ValueError, subprocess.TimeoutExpired) as exc:
        print(f"profile_boundary: {exc}", file=sys.stderr)
        return 1

    print(f"{len(cases)} case(s): {', '.join(cases)}")
    print(summary.stdout, end="")
    print(f"Wrote {merged}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
