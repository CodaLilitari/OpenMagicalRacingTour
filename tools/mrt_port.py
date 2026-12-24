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
    """The deterministic reference runs from tools/check_cases.py and tools/check_saves.py."""
    import check_cases
    import check_saves

    out: dict[str, tuple[int, dict[str, str]]] = {}
    for name, spec in check_cases.CASES.items():
        env: dict[str, str] = {}
        if spec.script:
            env["KR_MAPLE_SCRIPT"] = spec.script
        if spec.ports > 1:
            env["KR_MAPLE_PORTS"] = str(spec.ports)
        out[name] = (spec.cycles, env)
    out["save_create"] = (
        check_saves.CREATE_CYCLES,
        {"KR_MAPLE_SCRIPT": check_saves.CREATE_SCRIPT, "KR_MAPLE_MEMORY": ""},
    )
    out["save_overwrite"] = (
        check_saves.OVERWRITE_CYCLES,
        {"KR_MAPLE_SCRIPT": check_saves.OVERWRITE_SCRIPT, "KR_MAPLE_MEMORY": "save_create"},
    )
    out["save_reload"] = (
        check_saves.RELOAD_CYCLES,
        {"KR_MAPLE_SCRIPT": check_saves.RELOAD_SCRIPT, "KR_MAPLE_MEMORY": "save_overwrite"},
    )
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
    # Permanent Shinobi 1.43 interrupt/coroutine register save areas (all disassembly-verified):
    # - 0x8C049160..0x8C049164, 0x8C049194..0x8C049198, 0x8C049478..0x8C04947C: IRQ r0 scratch slots
    # - 0x8C049468..0x8C04946C: interrupted r15 saved on IRQ stack switch (f_8c0492e8)
    # - 0x8C2245E4..0x8C2285E4: 16 KiB interrupt stack (syThrdInitPool via 0x8C0420AC)
    # - 0x8C231D64..0x8C239D64: 8 x 4 KiB backup/VMU task stacks (f_8c04a5c8)
    # - 0x8C2418DC..0x8C241ADC: Shinobi bu coroutine scheduler setjmp buffers (0x8C053648, slot 0)
    # - 0x8C2419DC + 0..8 * 0x124: template + 8 VMU task setjmp buffers (f_8c053648, f_8c0536de -> f_8c0e4918):
    #   r10..r0, mach/macl (+0x18..+0x4C), fr0..fr15/fpul (+0x50..+0x94), and trailing stack copy (+0x98..+0x100)
    leftovers=(
        (0x8C049160, 0x8C049164),
        (0x8C049194, 0x8C049198),
        (0x8C049468, 0x8C04946C),
        (0x8C049478, 0x8C04947C),
        (0x8C2245E4, 0x8C2285E4),
        (0x8C231D64, 0x8C239D64),
        (0x8C2418DC, 0x8C241ADC),
        *(
            (jmp + low, jmp + high)
            for jmp in range(0x8C2419DC, 0x8C2419DC + 9 * 0x124, 0x124)
            for low, high in ((0x18, 0x4C), (0x50, 0x94), (0x98, 0x100))
        ),
    ),
    waits=(
        # Band 1: MOVIE_VblankCallback (-> g2_sound_dma), boot_step_frame (-> GAMELOOP_Process), main
        0x8C05CD80,
        0x8C05D720,
        0x8C05DA80,
        # Band 3: GAMELOOP_DisplayFrame / GAMELOOP_Process (-> GLUE_Process -> amStreamOpen -> gdFsRead into stack)
        0x8C084040,
        0x8C084500,
        # Band 5: GLUE_Process -> lvlselct -> amStreamOpen synchronous gdFsRead into stack buffer
        0x8C0AFB60,
        0x8C0AFEA0,
        0x8C0AFF80,
        # Band 6: trophy_room_update -> VOICE_Play -> amStreamOpen synchronous gdFsRead into 2 KB stack buffer
        0x8C0B4500,
        # Band 7: SoundFileRead synchronous partial-sector gdFsRead into 2080B stack buffer
        0x8C0D2D20, 0x8C0D3100, 0x8C0D3200, 0x8C0D35C0, 0x8C0D3A20,
        0x8C0D4500, 0x8C0D4640, 0x8C0D47C0, 0x8C0D4840, 0x8C0D4D20,
        0x8C0D4F60, 0x8C0D54A0, 0x8C0D57E0, 0x8C0D5A20,
    ),
    unset=(
        # Band 2: DRAW_GetSkyColor writes 3 RGB bytes to a 4-byte stack word and returns all 4 bytes
        0x8C07A5C0,
        # Band 4: PIPE3D_InvertTransform copies uninitialized stack VECTOR.pad (+12) into unused 0x8C1A95D4
        0x8C091820,
        # Band 5: 0x8C0A4160 & 0x8C0A5FC0 copy 4-halfword SVectors from stack after 0x8C09EE60 writes only x/y/z
        0x8C0A4160,
        0x8C0A5FC0,
        # Band 7: chunky_launch_secondary copies uninitialized 2-byte local s_28 (r14+4) to inst+0x62
        0x8C0C86E0,
    ),
    unread={
        # Band 1: void syChainAddHandler VBLANK callback
        0x8C05D020: (),
        # Band 2: void terrain/BSP callbacks dispatched via gameTracker+0x17E9C/+0x17EA0
        0x8C06FCC0: (), 0x8C070040: (),
        # Band 3: void FX callbacks dispatched through function pointers (0x8C07F840 / 0x8C07F340)
        0x8C0804C0: (), 0x8C080B60: (), 0x8C0819A0: (), 0x8C081B60: (),
        0x8C081CE0: (), 0x8C081D40: (), 0x8C081DA0: (), 0x8C081E60: (),
        0x8C081EE0: (), 0x8C082560: (),
        # Band 4: void HUD coin-count draw callback (called through function pointer / GLUE)
        0x8C08BB60: (),
        # Band 5: void racer FX callbacks and CKamui global dtor/ctor thunks
        0x8C0AC880: (), 0x8C0AD4C0: (), 0x8C0AD800: (), 0x8C0AF9C0: (), 0x8C0AFA00: (),
        # Band 6: void menu draw/item callbacks (called only via function pointers in menu_run / menu_dispatch_item)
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
        0x8C0B80E0: (), 0x8C0B81C0: (), 0x8C0B8200: (), 0x8C0B8260: (), 0x8C0B8960: (),
        0x8C0B8B80: (), 0x8C0B8CA0: (), 0x8C0B8D20: (), 0x8C0B8D80: (),
        # Band 6: void memcard UI / describe callbacks (called only via function pointers)
        0x8C0B91E0: (), 0x8C0B98A0: (), 0x8C0B9980: (), 0x8C0B99E0: (),
        0x8C0B9A80: (), 0x8C0B9AE0: (), 0x8C0B9B20: (), 0x8C0B9B80: (),
        0x8C0B9BE0: (), 0x8C0B9C60: (), 0x8C0B9CE0: (), 0x8C0B9E80: (),
        0x8C0B9EC0: (), 0x8C0BA600: (),
        # Band 7: void Magic weapon callbacks and FX_ProcessList callbacks (callers ignore r0)
        0x8C0CC620: (), 0x8C0CC6A0: (), 0x8C0CCAC0: (), 0x8C0CCB40: (),
        0x8C0CCEE0: (), 0x8C0CCF00: (), 0x8C0CD100: (), 0x8C0CD140: (),
        0x8C0CD820: (), 0x8C0CDD20: (), 0x8C0CDF20: (), 0x8C0CE260: (),
        0x8C0CE320: (), 0x8C0CE360: (), 0x8C0CE400: (), 0x8C0CE440: (),
        0x8C0CE840: (), 0x8C0CE8C0: (), 0x8C0CEAA0: (),
        0x8C0D0D20: (), 0x8C0D9520: (),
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
