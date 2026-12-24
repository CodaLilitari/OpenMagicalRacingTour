#!/usr/bin/env python3
"""The port's tools, set up for OpenMagicalRacingTour: python3 -B tools/mrt_port.py (katana-recomp/docs/port.md)."""

from __future__ import annotations

from pathlib import Path
import sys

ROOT = Path(__file__).resolve().parents[1]
BOOT_SHA256 = "ed5bc9d0a2a1914a77cb90a989642ce383808f8639362fc29d63a2a24073e6db"


def _toolkit_tools(argv: list[str]) -> Path:
    """Use a patched toolkit inside --work for runtime build commands (check/runs/rewind)."""
    if argv and argv[0] in ("check", "runs", "rewind"):
        for i, arg in enumerate(argv):
            if arg == "--work" and i + 1 < len(argv):
                work = Path(argv[i + 1]).resolve()
                sys.path[:0] = [str(ROOT / "tools")]
                import build_dc

                work.mkdir(parents=True, exist_ok=True)
                return build_dc.patched_toolkit(work) / "tools"
            if arg.startswith("--work="):
                work = Path(arg.split("=", 1)[1]).resolve()
                sys.path[:0] = [str(ROOT / "tools")]
                import build_dc

                work.mkdir(parents=True, exist_ok=True)
                return build_dc.patched_toolkit(work) / "tools"
    return ROOT / "katana-recomp" / "tools"


sys.path[:0] = [str(ROOT / "tools"), str(_toolkit_tools(sys.argv[1:]))]
import port  # noqa: E402  (Katana's)


def cases() -> dict[str, tuple[int, dict[str, str]]]:
    """The deterministic reference runs from tools/check_cases.py."""
    import check_cases

    out: dict[str, tuple[int, dict[str, str]]] = {}
    for name, spec in check_cases.CASES.items():
        env: dict[str, str] = {}
        if spec.script:
            env["KR_MAPLE_SCRIPT"] = spec.script
        if spec.ports > 1:
            env["KR_MAPLE_PORTS"] = str(spec.ports)
        out[name] = (spec.cycles, env)
    return out


GAME = port.Game(
    name="OpenMagicalRacingTour",
    root=ROOT,
    script="tools/mrt_port.py",
    boot_sha256=BOOT_SHA256,
    code=(0x8C05C6A0, 0x8C0DAD20),
    table="native/port-us-v1.001.csv",
    revision=("port/mrt_port_revision.h", "MRT_PORT_REVISION"),
    routines="symbols/mrt_dc_us_v1.001-routines.csv",
    names=("symbols/mrt_dc_us_v1.001.csv",),
    replaced=tuple(
        f"native/{name}-us-v1.001.csv"
        for name in ("backup", "files", "maple", "sound", "movies", "graphics", "console")
    ),
    cases=cases,
    frame=0x8C0AF1C0,  # CKamui::BeginFrame, entered once per rendered frame
    # Routines that synchronously call GLUE_Process (0x8C0AFB60) -> amStreamOpen -> gdFsRead DMA
    # into a 2 KB stack buffer and span CKamui::BeginFrame frame boundaries (runs reports C waits
    # in 8c084500 on timetrial_haunted & multiplayer_2p); verified end-to-end by runs & rewind.
    waits=(
        0x8C084040,  # GAMELOOP_DisplayFrame (calls GLUE_Process 0x8C0AFB60)
        0x8C084500,  # GAMELOOP_Process (calls GAMELOOP_DisplayFrame 0x8C084040)
    ),
    # Uninitialized stack-padding words leaked by still-recompiled callees in other bands,
    # plus Shinobi coroutine setjmp saved-register buffer (0x8C2418DC..0x8C241ADC):
    # - 0x8C196B0C, 0x8C196B24, 0x8C196B84, 0x8C196F2C: route[r].racer[k].pos.pad at
    #   0x8C196B04 + r*352 + k*24 + 8 (upper 16 bits): Band 5 0x8C0A4160 copies uninitialized
    #   stack SVector.pad (s_86.h / s_7E.h); temporary until Band 5 merges 0x8C0A4160 with UNSET_ROOM.
    # - 0x8C1A95D4: unused 4th word (VECTOR.pad) of GTE translation vector (0x8C1A95C8..D4),
    #   never read anywhere; Band 4 0x8C091820 copies uninitialized stack word s_10 into it
    #   (temporary until Band 4 merges 0x8C091820 with UNSET_ROOM).
    # - 0x8C2418DC..0x8C241ADC: Shinobi coroutine setjmp saved register slots (matching Band 1/4/5/7).
    leftovers=(
        (0x8C196B0C, 0x8C196B10),
        (0x8C196B24, 0x8C196B28),
        (0x8C196B84, 0x8C196B88),
        (0x8C196F2C, 0x8C196F30),
        (0x8C1A95D4, 0x8C1A95D8),
        (0x8C2418DC, 0x8C241ADC),
    ),
    # Void FX callbacks dispatched through function pointers in 0x8C07F840 (FX_ProcessList)
    # and 0x8C07F340 (FX_InitQuad dispatch) where callers never read r0.
    unread={
        0x8C0804C0: (),
        0x8C080B60: (),
        0x8C0819A0: (),
        0x8C081B60: (),
        0x8C081CE0: (),
        0x8C081D40: (),
        0x8C081DA0: (),
        0x8C081E60: (),
        0x8C081EE0: (),
        0x8C082560: (),
    },
)


def _ensure_routines_hash() -> None:
    """Keep the '# SHA-256:' header required by tests/test_repo.py on symbols/*.csv."""
    path = GAME.path(GAME.routines)
    if not path.is_file():
        return
    text = path.read_text(encoding="utf-8")
    header = f"# SHA-256: {BOOT_SHA256}\n"
    if header not in text.splitlines()[:4]:
        path.write_text(header + text, encoding="utf-8")


if __name__ == "__main__":
    rc = port.main(GAME)
    if rc == 0 and len(sys.argv) > 1 and sys.argv[1] == "map":
        _ensure_routines_hash()
    sys.exit(rc)
