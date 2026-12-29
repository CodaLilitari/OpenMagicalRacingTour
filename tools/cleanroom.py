#!/usr/bin/env python3
"""Compare the new C in cleanroom/ with the original program, in runs of the real game.

    python3 -B tools/cleanroom.py table                          write the list of routines, after a change
    python3 -B tools/cleanroom.py check BOOT DISC --work D       every call of a routine, one by one
    python3 -B tools/cleanroom.py runs BOOT DISC --work D --define KR_FRAME_CLOCK      whole runs (SIGHT_ZERO=1)

These are the toolkit's own tools (katana-recomp/docs/port.md), set up for this game. `read` and `list` show the
original's code: whoever uses them can describe a routine or check one, but must not write its new C
(cleanroom/README.md)."""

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
    script="tools/cleanroom.py",
    boot_sha256=BOOT_SHA256,
    code=(0x8C05C6A0, 0x8C0DAD20),
    port="cleanroom",
    table="cleanroom/routines-us-v1.001.csv",
    revision=("cleanroom/revision.h", "OMRT_REVISION"),
    routines="symbols/mrt_dc_us_v1.001-routines.csv",
    names=("symbols/mrt_dc_us_v1.001.csv",),
    replaced=tuple(
        f"native/{name}-us-v1.001.csv"
        for name in ("backup", "files", "maple", "sound", "movies", "graphics", "console")
    ),
    checker="tests/sight_check.c",
    cases=cases,
    frame=0x8C0AF1C0,  # entered once per rendered frame
    # Places that `runs` leaves out, because they hold what is left over from whatever ran last:
    leftovers=(
        # The original's working room for its camera. sight.c does not use it. 8C1A8134 and the 28 bytes from 8C1A8170 on
        # are not among these, since other routines read them on purpose (cleanroom/sight.md, section 5).
        (0x8C1A812C, 0x8C1A8134), (0x8C1A8138, 0x8C1A8148), (0x8C1A814C, 0x8C1A8170), (0x8C1A818C, 0x8C1A81E4),
        (0x8C1A89A0, 0x8C1A89B4), (0x8C1A89F8, 0x8C1A8A00), (0x8C1A8C90, 0x8C1A8C9C), (0x8C1A957C, 0x8C1A9588),
        # Registers that the operating system puts away when an interrupt or another task comes, and their stacks
        (0x8C049160, 0x8C049164), (0x8C049194, 0x8C049198), (0x8C049468, 0x8C04946C), (0x8C049478, 0x8C04947C),
        (0x8C2245E4, 0x8C2285E4), (0x8C231D64, 0x8C239D64), (0x8C2418DC, 0x8C241ADC),
        *(
            (jmp + low, jmp + high)
            for jmp in range(0x8C2419DC, 0x8C2419DC + 9 * 0x124, 0x124)
            for low, high in ((0x18, 0x4C), (0x50, 0x94), (0x98, 0x100))
        ),
    ),
    # Called through pointers in the game record. Nobody reads a result.
    unread={0x8C06FCC0: (), 0x8C070040: ()},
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
