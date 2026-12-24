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
    # Shinobi 1.43 interrupt/coroutine register save areas (disassembly-verified):
    # - 0x8C049468..0x8C04946C, 0x8C049478..0x8C04947C: saved interrupted r15/r0 in IRQ stub 0x8C0492E8
    # - 0x8C2245E4..0x8C2285E4: 16 KiB interrupt stack (syThrdInitPool via 0x8C0420AC)
    # - 0x8C2418DC..0x8C241ADC: Shinobi bu coroutine scheduler setjmp buffers (0x8C053648, slot 0)
    # - 0x8C241AE8 + t*0x124 (t=0..7): 8 bu VMU coroutine task jmp_bufs copied by 0x8C0536DE via
    #   setjmp (0x8C0E4918, 0x98 B) + memcpy(task+0x18, buf, 0x100): caller/scratch regs (+0x34..+0x64),
    #   unused FP regs/fpul (+0x68..+0xAC), and 0x68 B stack over-read past jmp_buf (+0xB0..+0x118).
    leftovers=(
        (0x8C049468, 0x8C04946C),
        (0x8C049478, 0x8C04947C),
        (0x8C2245E4, 0x8C2285E4),
        (0x8C2418DC, 0x8C241ADC),
        *(
            (task + low, task + high)
            for task in range(0x8C241AE8, 0x8C241AE8 + 8 * 0x124, 0x124)
            for low, high in ((0x34, 0x64), (0x68, 0xAC), (0xB0, 0x118))
        ),
    ),
    # 0x8C05CD80 (MOVIE_VblankCallback): calls sdSysServer -> syG2DmaStart (0xA05F7818), where
    # kr_dev.c:g2_sound_dma re-enters wrapped kr_write32_slow for AICA RAM; verified end-to-end by runs/rewind.
    # 0x8C05DA80 (main): top-level game loop that runs across all frames; verified end-to-end by runs/rewind.
    waits=(0x8C05CD80, 0x8C05DA80),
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
