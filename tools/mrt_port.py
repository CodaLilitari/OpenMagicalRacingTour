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
    # Shinobi interrupt & backup-task leftover memory (registers/stacks captured on interrupt or task switch):
    # - 0x8C049194..0x8C049198, 0x8C049478..0x8C04947C: interrupted r0 scratch slots (f_8c049168, f_8c0492e8)
    # - 0x8C049468..0x8C04946C: interrupted r15 saved on IRQ stack switch (f_8c0492e8)
    # - 0x8C2245E4..0x8C2285E4: 16 KB interrupt stack (f_8c0420ac -> f_8c047a0c -> f_8c048f94)
    # - 0x8C231D64..0x8C239D64: 8 x 4 KB backup/VMU task stacks (f_8c04a5c8)
    # - 0x8C2418DC: backup scheduler setjmp buffer (f_8c053950 -> f_8c0e4918): caller r15, r8..r0, mach/macl, fr0..fr15, fpul
    # - 0x8C2419DC + 0..8 * 0x124: template + 8 VMU task setjmp buffers (f_8c053648, f_8c0536de -> f_8c0e4918):
    #   r10..r0, mach/macl (+0x18..+0x4C), fr0..fr15/fpul (+0x50..+0x94), and trailing stack copy (+0x98..+0x100)
    leftovers=(
        (0x8C049194, 0x8C049198),
        (0x8C049468, 0x8C04946C),
        (0x8C049478, 0x8C04947C),
        (0x8C2245E4, 0x8C2285E4),
        (0x8C231D64, 0x8C239D64),
        (0x8C2418DC, 0x8C2418E0),
        (0x8C2418FC, 0x8C241928),
        (0x8C24192C, 0x8C241970),
        *(
            (jmp + low, jmp + high)
            for jmp in range(0x8C2419DC, 0x8C2419DC + 9 * 0x124, 0x124)
            for low, high in ((0x18, 0x4C), (0x50, 0x94), (0x98, 0x100))
        ),
    ),
    waits=(
        # GLUE_Process -> glue_draw_screen -> glue_draw_element -> lvlselct (0x8C0B3EE0) ->
        # amStreamOpen (0x8C0E2478) synchronously waits on gdFsRead (0x8C04FAE6) DMA into a
        # 2 KB stack buffer, which check.c's call-by-call event replay skips as stack memory;
        # verified end-to-end by runs and rewind across all 13 reference cases.
        0x8C0AFB60,
        0x8C0AFEA0,
        0x8C0AFF80,
    ),
    unset=(
        # 0x8C0A4160 copies 4-halfword SVectors from stack locals after 0x8C09EE60 writes only x/y/z,
        # carrying uninitialized .pad halfwords into g_196B04[racer].pad (0x8C196B0E / 0x8C196B26).
        0x8C0A4160,
        # 0x8C0A5FC0 copies a 4-halfword SVector from its stack after 0x8C09EE60 writes only x/y/z,
        # carrying uninitialized .pad into g_1980F8[cam]+0x5A.
        0x8C0A5FC0,
    ),
    unread={
        0x8C0AC880: (),  # racer post-draw callback (void(*)(...) via inst->0xFC)
        0x8C0AD4C0: (),  # racer exhaust particle FX callback (void(*)(fx, pool) via 0x8C0817E0)
        0x8C0AD800: (),  # racer skidmark fade FX callback (void(*)(fx, pool) via 0x8C0817E0)
        0x8C0AF9C0: (),  # CKamui global dtor thunk (void(*)(void) via __do_global_dtors)
        0x8C0AFA00: (),  # CKamui_global_ctor thunk (void(*)(void) via __do_global_ctors)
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
