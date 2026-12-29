"""Offline interface to a private US V1.001 desktop player. No networking or live VMU."""
from __future__ import annotations

import json
import os
from pathlib import Path
import subprocess
import tempfile
import threading

import build_dc as bd

BUTTONS = {"a": 4, "b": 2, "start": 8, "up": 16, "down": 32, "left": 64, "right": 128,
           "x": 1024, "y": 512, "lt": 65536, "rt": 131072}


def mask(buttons):
    if not isinstance(buttons, list) or not all(isinstance(b, str) and b in BUTTONS for b in buttons):
        raise ValueError("Expected a list of button names")
    value = 0
    for b in buttons:
        value |= BUTTONS[b]
    return value


def checked(value, low, high):
    if type(value) is not int or not low <= value <= high:
        raise ValueError(f"Expected an integer in {low}..{high}")
    return value


def launch_args(player, disc, scale=1, msaa=0, wide=False, pack=None, classic=False,
                clear_picture=False, sound_check=False, hd_sound=False, sound_pack=None, hd_movies=False):
    player = Path(player).resolve(strict=True)
    disc = Path(disc).resolve(strict=True)
    if not player.is_file() or not (disc.is_file() and disc.suffix.lower() in (".gdi", ".chd")
                                    or (disc / "disc.toc").is_file()):
        raise ValueError("Use a local player and GDI, CHD or exported tracks")
    if type(msaa) is not int or msaa not in (0, 2, 4, 8):
        raise ValueError("Unsupported MSAA level")
    args = [str(player), str(disc), "--agent-stdio", "--scale", str(checked(scale, 1, 8)),
            "--unthrottled", "--no-vsync"]
    if msaa:
        args += ["--msaa", str(msaa)]
    if wide:
        args += ["--wide"]
    if pack:
        folder = Path(pack).resolve(strict=True)
        if not folder.is_dir():
            raise ValueError("Expected a texture folder")
        args += ["--textures", str(folder), "--wait-for-textures"]
    if clear_picture:
        args += ["--clear-picture"]
    if hd_movies:
        args += ["--hd-movies"]
    if sound_check or hd_sound or sound_pack:
        args += ["--sound-check"]
    if hd_sound or sound_pack:
        args += ["--hd-sound"]
    if sound_pack:
        bank = Path(sound_pack).resolve(strict=True)
        if not bank.is_file() or bank.suffix.lower() != ".omra":
            raise ValueError("Expected a local .omra sound bank")
        args += ["--sound-pack", str(bank)]
    if classic:
        args += ["--classic"]
    return args


class Driver:
    """The child owns a fresh directory. All waits, even a blocked pipe, are bounded."""

    def __init__(self, player, disc, scratch, *, card=False, coach=False, timeout=180, original_sight=False, **options):
        self.args = launch_args(player, disc, **options)
        self.parent = bd.external_folder(scratch)
        self.card, self.coach = card, coach
        # In 16:9 the camera looks further to the sides, and that changes a race. Recordings need the original.
        self.original_sight = original_sight
        self.timeout = checked(timeout, 1, 3600)
        self.child = None

    def __enter__(self):
        self.temp = tempfile.TemporaryDirectory(prefix="omrt-session-", dir=self.parent)
        self.folder = Path(self.temp.name)
        self.log = self.folder / "player.log"
        self.err = None
        try:
            env = {k: v for k, v in os.environ.items() if not k.upper().startswith(("KR_", "OMRT_"))}
            env.update(KR_PLAY_NO_BOXES="1", KR_LOG_FILES="1", SDL_AUDIODRIVER="dummy",
                       TEMP=str(self.folder), TMP=str(self.folder), TMPDIR=str(self.folder),
                       OMRT_COACH="1" if self.coach else "0", OMRT_SIGHT="original" if self.original_sight else "")
            if self.card:
                self.unit = self.folder / "card"
                self.unit.mkdir()
                env["KR_MAPLE_MEMORY"] = str(self.unit)
            self.err = self.log.open("wb")
            self.child = subprocess.Popen(
                self.args, cwd=self.folder, env=env, stdin=subprocess.PIPE, stdout=subprocess.PIPE,
                stderr=self.err, text=True, encoding="utf-8", creationflags=getattr(subprocess, "CREATE_NO_WINDOW", 0))
            return self
        except BaseException:
            if self.err:
                self.err.close()
            self.temp.cleanup()
            raise

    def _ask(self, request):
        child = self.child
        if child is None or child.poll() is not None:
            raise RuntimeError("Player is closed")
        timer = threading.Timer(self.timeout, child.kill)
        timer.daemon = True
        timer.start()
        try:
            child.stdin.write(request + "\n")
            child.stdin.flush()
            line = child.stdout.readline(32768)
            if not line or not line.endswith("\n"):
                raise RuntimeError(f"No complete player response within {self.timeout} seconds")
            reply = json.loads(line)
            if "error" in reply:
                raise ValueError(reply["error"])
            if (not isinstance(reply, dict) or not isinstance(reply.get("game"), dict)
                    or type(reply.get("frame")) is not int or type(reply.get("renders")) is not int):
                raise ValueError("Malformed player response")
            return reply
        finally:
            timer.cancel()

    def state(self):
        return self._ask("state")

    def step(self, frames, p1=0, p2=0):
        return self._ask(f"step {checked(frames, 1, 7200)} {checked(p1, 0, 262143)} {checked(p2, 0, 262143)}")

    def sight(self):
        """What the camera leaves out of the picture now, and why. Needs a player from v0.3.0 on."""
        state = self._ask("ask sight")
        if not isinstance(state["game"].get("views"), list):
            raise ValueError("This player cannot tell what its camera leaves out")
        return {"frame": state["frame"], "sight": state["game"]}

    def sound(self):
        """Read cumulative offline meters without exposing any audio or paths."""
        if "--sound-check" not in self.args:
            raise ValueError("Enable the offline sound check first")
        state = self._ask("sound")
        result = state.get("sound")
        names = {"hz", "frames", "active", "clipped", "peak", "bank_starts", "stream_pages"}
        if (not isinstance(result, dict) or set(result) != names or
                any(type(n) is not int or n < 0 for n in result.values()) or
                result["hz"] not in (44100, 48000) or result["peak"] > 32768):
            raise ValueError("Malformed sound meters")
        return {"frame": state["frame"], "sound": result}

    def shot(self, *, presented=None):
        # The raw probe retains the reference raster even with post-processing.
        if presented is None:
            presented = "--clear-picture" in self.args
        frame = self.folder / "frame.ppm"
        frame.unlink(missing_ok=True)
        state = self._ask("picture" if presented else "shot")
        if not frame.is_file() or frame.is_symlink() or frame.stat().st_size > 80_000_000:
            raise ValueError("No fresh picture available")
        return state, frame

    def finish(self):
        child, self.child = self.child, None
        if child is None:
            raise RuntimeError("Player is closed")
        try:
            if child.poll() is None:
                child.stdin.write("quit\n")
                child.stdin.flush()
                child.wait(timeout=30)
            if child.returncode:
                raise RuntimeError(f"Player exited with code {child.returncode}")
        finally:
            if child.poll() is None:
                child.kill()
                child.wait(timeout=10)
            child.stdin.close()
            child.stdout.close()
            self.err.close()
        return self.log.read_text(encoding="utf8", errors="replace")

    def __exit__(self, kind, exc, tb):
        try:
            if self.child is not None:
                try:
                    self.finish()
                except (OSError, RuntimeError, subprocess.SubprocessError):
                    if exc is None:
                        raise
        finally:
            self.temp.cleanup()
