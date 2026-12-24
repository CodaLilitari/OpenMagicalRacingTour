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
    unset=(
        0x8C07A5C0,  # DRAW_GetSkyColor writes 3 RGB bytes to a 4-byte stack word and returns all 4 bytes
    ),
    unread={
        0x8C06FCC0: (),  # DRAW_TerrainChunks (void, indirect call via gameTracker+0x17E9C at 0x8C083976)
        0x8C070040: (),  # DRAW_BSPFrustumCull (void, indirect call via gameTracker+0x17EA0 at 0x8C083B1A)
    },
    leftovers=(
        # Shinobi 16 KiB interrupt stack (sp loaded by IRQ handler in 0x8C049460..);
        # interrupted C routines leave different saved scratch registers below the
        # returned IRQ stack pointer.
        (0x8C2245E4, 0x8C2285E4),
        # Shinobi task scheduler (0x8C053950, invoked via 0x8C04ABD6 on interrupt) calls
        # setjmp(0x8C2418DC) without touching r8, mach, macl, fr0..fr15, or fpul, leaving
        # the interrupted routine's scratch/callee registers in BSS after returning.
        (0x8C2418FC, 0x8C241900),   # jmp_buf + 0x20: r8
        (0x8C241920, 0x8C241928),   # jmp_buf + 0x44: mach, macl
        (0x8C24192C, 0x8C241970),   # jmp_buf + 0x50: fr0..fr15, fpul
        # Dead saved macl pushed by recompiled 0x8C05D720 (sts.l macl,@-r15 at 0x8C05D72E):
        # syRtcDateToCount (0x8C0E34C8) clobbers macl with minutes*60 without saving it;
        # PORT(8c06bdc0) preserves macl across its inner 0x8C09FB80 call whereas original
        # 0x8C06BDC0 did not save macl, exposing a 60-unit diff when RTC rolls a minute.
        (0x8CFFFFA0, 0x8CFFFFA4),
    ),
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
