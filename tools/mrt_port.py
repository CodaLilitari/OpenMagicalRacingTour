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
    unset=(
        # 0x8C0A4160 copies 4-halfword SVectors from stack locals after 0x8C09EE60 writes only x/y/z,
        # carrying uninitialized .pad halfwords into g_196B04[racer].pad (0x8C196B0E / 0x8C196B26).
        0x8C0A4160,
        # 0x8C0A5FC0 copies a 4-halfword SVector from its stack after 0x8C09EE60 writes only x/y/z,
        # carrying uninitialized .pad into g_1980F8[cam]+0x5A.
        0x8C0A5FC0,
    ),
    unread={
        0x8C06FCC0: (),  # DRAW_TerrainChunks (void, indirect call via gameTracker+0x17E9C at 0x8C083976)
        0x8C070040: (),  # DRAW_BSPFrustumCull (void, indirect call via gameTracker+0x17EA0 at 0x8C083B1A)
    },
    leftovers=(
        # Shinobi interrupt stack (0x8C0420AC -> 0x8C047A0C: base 0x8C2245E4, 0x1000 longwords = 16 KB):
        # holds saved registers/SPC of whatever an interrupt interrupted (docs/port.md).
        (0x8C2245E4, 0x8C2285E4),
        # Shinobi buInit task scheduler 0 (0x8C2418D8, f_8c053628/648/6de):
        # f_8c053648 runs setjmp(0x8C2419DC) capturing caller's SP/r11..r8/mach/macl/fr*;
        # f_8c0536de creates 8 VMU drive tasks (jmp_buf at 0x8C241B00 + i*0x124) by running
        # setjmp into a 0x98-byte stack buffer and memcpy'ing 0x100 bytes (overrunning 0x68 bytes
        # into its own saved frame and caller stack).
        (0x8C2419DC, 0x8C2419E0), (0x8C2419F0, 0x8C241A00),
        (0x8C241A20, 0x8C241A28), (0x8C241A2C, 0x8C241A70),
        *(
            (jbuf + low, jbuf + high)
            for jbuf in range(0x8C241B00, 0x8C241B00 + 8 * 0x124, 0x124)
            for low, high in ((0x18, 0x34), (0x44, 0x4C), (0x50, 0x94), (0x98, 0x100))
        ),
        # Temporary cross-band (removable once Band 4's 0x8C091820 merges, matches #43/#46):
        # Recompiled 0x8C091820 (PIPE3D_InvertTransform) copies an uninitialized 4-byte
        # VECTOR.pad from its own stack frame into 0x8C1A95D4 when called from 0x8C0BCFA0.
        (0x8C1A95D4, 0x8C1A95D8),
    ),
    unread={
        # Band 6 void menu draw/item callbacks (called only via function pointers in menu_run / menu_dispatch_item)
        0x8C0B5540: (), 0x8C0B5AA0: (), 0x8C0B5B40: (), 0x8C0B5BE0: (),
        0x8C0B5C20: (), 0x8C0B5CC0: (), 0x8C0B5D00: (), 0x8C0B5E40: (),
        0x8C0B5FE0: (), 0x8C0B61E0: (), 0x8C0B6240: (), 0x8C0B62C0: (),
        0x8C0B6340: (), 0x8C0B63C0: (), 0x8C0B6440: (), 0x8C0B64C0: (),
        0x8C0B6540: (), 0x8C0B65C0: (), 0x8C0B6640: (),
        0x8C0B66C0: (), 0x8C0B6A40: (), 0x8C0B6C00: (), 0x8C0B6C80: (),
        0x8C0B6CE0: (), 0x8C0B6D40: (), 0x8C0B6DA0: (), 0x8C0B6F00: (),
        0x8C0B6F40: (), 0x8C0B6FA0: (), 0x8C0B7000: (), 0x8C0B7160: (),
        0x8C0B7200: (), 0x8C0B7280: (), 0x8C0B7300: (), 0x8C0B7380: (),
        0x8C0B7400: (), 0x8C0B7480: (), 0x8C0B7500: (), 0x8C0B7580: (),
        0x8C0B7600: (), 0x8C0B7680: (), 0x8C0B7A60: (), 0x8C0B7B00: (),
        0x8C0B7C80: (), 0x8C0B7E60: (), 0x8C0B7F00: (), 0x8C0B8060: (),
        0x8C0B80E0: (), 0x8C0B81C0: (), 0x8C0B8200: (), 0x8C0B8960: (),
        0x8C0B8B80: (), 0x8C0B8CA0: (), 0x8C0B8D20: (), 0x8C0B8D80: (),
        # Band 6 void memcard UI / describe callbacks (called only via function pointers)
        0x8C0B91E0: (), 0x8C0B98A0: (), 0x8C0B9980: (), 0x8C0B99E0: (),
        0x8C0B9A80: (), 0x8C0B9AE0: (), 0x8C0B9B20: (), 0x8C0B9B80: (),
        0x8C0B9BE0: (), 0x8C0B9C60: (), 0x8C0B9CE0: (), 0x8C0B9E80: (),
        0x8C0B9EC0: (), 0x8C0BA600: (),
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
