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
    # Shinobi interrupt entry (0x8C049134 / 0x8C0492E8) saves interrupted scratch registers, SP, and
    # the full context frame on its 16 KB interrupt stack (0x8C2245E4..0x8C2285E4 from syThrdInitPool).
    leftovers=(
        (0x8C049160, 0x8C049164),   # VBR+0x600 stub saved r0
        (0x8C049468, 0x8C04946C),   # interrupt handler saved task SP
        (0x8C049478, 0x8C04947C),   # interrupt handler saved r0
        (0x8C2245E4, 0x8C2285E4),   # 16 KB Shinobi interrupt stack
        (0x8C2418DC, 0x8C241ADC),   # Shinobi bu coroutine setjmp buffer (saves scratch FP regs)
        (0x8CFFFF80, 0x8CFFFF84),   # dead macl spilled by 0x8C084500 prologue before mid-frame BeginFrame
        (0x8CFFFF8C, 0x8CFFFF90),   # 4-byte uninitialized padding at r14+40 of 0x8C05D160's 44-byte frame (40-byte surface desc)
    ),
    # SoundFileRead (0x8C0D2D20) reads a trailing partial GD-ROM sector via gdFsRead into a 2080-byte
    # buffer on its own stack; check.c ignores event/HLE writes inside [low, stack), so SoundFileRead
    # and its callers that load non-sector-aligned files via Audio64 are verified by `runs` & `rewind`.
    waits=(
        0x8C0D2D20, 0x8C0D3100, 0x8C0D3200, 0x8C0D35C0, 0x8C0D3A20,
        0x8C0D4500, 0x8C0D4640, 0x8C0D47C0, 0x8C0D4840, 0x8C0D4D20, 0x8C0D4F60, 0x8C0D54A0,
        0x8C0D57E0, 0x8C0D5A20,
    ),
    # 0x8C0C86E0 (chunky_launch_secondary) copies uninitialized 2-byte local s_28 (r14+4) to inst+0x62.
    unset=(0x8C0C86E0,),
    # Void Magic callbacks dispatched via function pointers in 0x8C0CBE00/CC340/CC3A0/CC540 (callers ignore r0).
    unread={
        0x8C0CC620: (), 0x8C0CC6A0: (), 0x8C0CCAC0: (), 0x8C0CCB40: (),
        0x8C0CCEE0: (), 0x8C0CCF00: (), 0x8C0CD100: (), 0x8C0CD140: (),
        0x8C0CD820: (), 0x8C0CDD20: (), 0x8C0CDF20: (), 0x8C0CE260: (),
        0x8C0CE320: (), 0x8C0CE360: (), 0x8C0CE400: (), 0x8C0CE440: (),
        0x8C0CE840: (), 0x8C0CE8C0: (), 0x8C0CEAA0: (),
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
