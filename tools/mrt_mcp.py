#!/usr/bin/env python3
"""Local MCP stdio bridge for practice. The command line fixes all paths for the session."""
from __future__ import annotations

import argparse
import base64
import contextlib
import json
from pathlib import Path
import re
import subprocess
import sys

import mrt_formats
from race_driver import BUTTONS, Driver, checked, mask

PROTOCOL = "2025-11-25"
PAD = {"type": "array", "items": {"type": "string", "enum": sorted(BUTTONS)},
       "maxItems": len(BUTTONS), "uniqueItems": True}
LIMIT = 65536


def tool(name, description, properties=None, required=None):
    return {"name": name, "description": description,
            "inputSchema": {"type": "object", "properties": properties or {}, "required": required or [],
                            "additionalProperties": False}}


STEP = {"frames": {"type": "integer", "minimum": 1, "maximum": 7200}, "p1": PAD, "p2": PAD}
SEQUENCE = {"type": "array", "minItems": 1, "maxItems": 128,
            "items": {"type": "object", "properties": STEP, "required": ["frames"], "additionalProperties": False}}

TOOLS = [
    tool("race_state", "Read frame, render count and player-one telemetry in this private offline session."),
    tool("race_step", "Hold the selected buttons for 1 to 7200 frames. Omitted pads release all buttons.",
         STEP, ["frames"]),
    tool("race_sequence", "Run up to 128 consecutive input steps (7200 frames total). Return the final state.",
         {"steps": SEQUENCE}, ["steps"]),
    tool("race_screen", "Return this offline player's current PNG and telemetry. Set presented to false "
         "for the unfiltered render or true for the displayed game picture.",
         {"presented": {"type": "boolean"}}),
    tool("race_sight", "Read what the camera leaves out of the picture right now and why: ground blocks, objects, "
         "distant scenery and lights, counted by reason (behind, far, left, right, above, below, switched off)."),
    tool("race_reset", "Discard this session and start again on the same disc. No persistent VMU."),
]

RECORDING_TOOLS = [
    tool("race_recordings", "List the local recordings and their numbered checkpoint counts. Does not start a player."),
    tool("race_checkpoint", "Restart at boot and replay to a numbered image check. Continue driving from there. "
         "Returns state, comparison counts and observation digest. The first checkpoint is 1.",
         {"recording": {"type": "string", "pattern": "^[a-z0-9_-]{1,32}$"},
          "checkpoint": {"type": "integer", "minimum": 1, "maximum": 500}}, ["recording", "checkpoint"]),
]


def recordings(folder):
    """Read a bounded set once. Tool arguments never select filesystem paths."""
    from replay import read_route

    root = folder.resolve(strict=True)
    if not root.is_dir():
        raise ValueError("Choose a directory of recording JSON files")
    found = {}
    total = 0
    for path in root.glob("*.json"):
        if path.is_symlink() or path.resolve() != path or not path.is_file():
            raise ValueError("Use local recording files")
        total += path.stat().st_size
        if len(found) >= 100 or total > 8 * 1024 * 1024:
            raise ValueError("Use up to 100 recordings totalling at most 8 MiB")
        route = read_route(path)
        if route["name"] != path.stem or route["name"] in found:
            raise ValueError("Each recording needs a unique filename matching its name")
        found[route["name"]] = route
    if not found:
        raise ValueError("No JSON recordings in this folder")
    return found


def checkpoint_count(route):
    return sum(len(event) == 4 for event in route["events"])


def content(state, *extra):
    return {"content": [{"type": "text", "text": json.dumps(state, separators=(",", ":"))}, *extra]}


def screen(path):
    # The player writes binary P6 with a fixed header. Leave the first pixel untouched.
    data = path.read_bytes()
    match = re.match(rb"P6\n([0-9]{1,4}) ([0-9]{1,4})\n255\n", data)
    if not match:
        raise ValueError("Expected a P6 picture")
    w, h = map(int, match.groups())
    rgb = data[match.end():]
    if not 1 <= w <= 2048 or not 1 <= h <= 1024 or len(rgb) != 3 * w * h:
        raise ValueError("Invalid picture dimensions")
    rgba = bytearray(b"\xff") * (4 * w * h)
    for i in range(3):
        rgba[i::4] = rgb[i::3]
    return base64.b64encode(mrt_formats.png(w, h, bytes(rgba))).decode("ascii")


def buttons(values):
    bits = mask(values)
    if len(set(values)) != len(values):
        raise ValueError("Repeated button")
    return bits


def sequence(steps):
    if not isinstance(steps, list) or not 1 <= len(steps) <= 128:
        raise ValueError("Use 1 to 128 steps")
    commands = []
    for step in steps:
        if not isinstance(step, dict) or "frames" not in step or step.keys() - STEP.keys():
            raise ValueError("Each step needs frames and optionally p1 and p2")
        commands.append((checked(step["frames"], 1, 7200), buttons(step.get("p1", [])), buttons(step.get("p2", []))))
    if sum(cmd[0] for cmd in commands) > 7200:
        raise ValueError("Use at most 7200 frames in one sequence")
    return commands


class Bridge:
    def __init__(self, factory, allow_images=False, routes=None, *, sound_check=False):
        self.factory = factory
        self.stack = contextlib.ExitStack()
        self.player = None
        self.stage = "new"
        self.routes = routes or {}
        self.tools = {t["name"]: t for t in TOOLS if allow_images or t["name"] != "race_screen"}
        if sound_check:
            self.tools["race_audio"] = tool("race_audio", "Read cumulative offline audio levels and match counts. "
                                            "No input, recording or audio playback.")
        if self.routes:
            self.tools.update({t["name"]: t for t in RECORDING_TOOLS})

    def close(self):
        self.player = None
        self.stack.close()

    def checkpoint(self, name, index):
        from replay import drive

        if not isinstance(name, str) or name not in self.routes:
            raise ValueError("Choose a name from race_recordings")
        route = self.routes[name]
        checked(index, 1, checkpoint_count(route))
        self.close()
        self.player = self.stack.enter_context(self.factory(card=bool(route["card"]), recorded=True))
        try:
            state, result = drive(self.player, route, checkpoint=index)
        except Exception:
            self.close()
            raise
        return content({**state, "checkpoint": index, "recording": result})

    def call(self, name, args):
        props = self.tools[name]["inputSchema"]
        if (not isinstance(args, dict) or set(args) - props["properties"].keys()
                or set(props["required"]) - args.keys()):
            raise ValueError("Check the argument names and required fields")
        if name == "race_recordings":
            return content({"recordings": [
                {"name": n, "level": r["level"], "frames": r["summary"][0],
                 "checkpoints": checkpoint_count(r), "temporary_card": bool(r["card"])}
                for n, r in sorted(self.routes.items())]})
        if name == "race_checkpoint":
            return self.checkpoint(args["recording"], args["checkpoint"])
        if name in ("race_step", "race_sequence"):
            commands = sequence([args] if name == "race_step" else args["steps"])
        if name == "race_screen" and "presented" in args and type(args["presented"]) is not bool:
            raise ValueError("presented must be true or false")
        if name == "race_reset":
            self.close()
        if self.player is None:
            self.player = self.stack.enter_context(self.factory())
        if name in ("race_step", "race_sequence"):
            for command in commands:
                state = self.player.step(*command)
            return content(state)
        if name == "race_screen":
            state, path = self.player.shot(**args)
            return content(state, {"type": "image", "mimeType": "image/png", "data": screen(path)})
        if name == "race_audio":
            return content(self.player.sound())
        if name == "race_sight":
            return content(self.player.sight())
        return content(self.player.state())

    def dispatch(self, message):
        if not isinstance(message, dict):
            return error(None, -32600, "Expected one request")
        tag, method, params = message.get("id"), message.get("method"), message.get("params", {})
        if message.get("jsonrpc") != "2.0" or not isinstance(method, str):
            return error(None, -32600, "Invalid JSON-RPC request")
        if "id" not in message:
            if self.stage == "waiting" and method == "notifications/initialized":
                self.stage = "ready"
            return None
        if type(tag) not in (str, int):
            return error(None, -32600, "Invalid request ID")
        if not isinstance(params, dict):
            return error(tag, -32602, "Expected an object")
        if method == "ping":
            result = {}
        elif method == "initialize" and self.stage == "new":
            if not all(isinstance(params.get(k), t) for k, t in
                       (("protocolVersion", str), ("capabilities", dict), ("clientInfo", dict))):
                return error(tag, -32602, "Expected protocol version, capabilities and client info")
            self.stage = "waiting"
            result = {"protocolVersion": PROTOCOL, "capabilities": {"tools": {"listChanged": False}},
                      "serverInfo": {"name": "omrt-practice", "version": "0.3.0"}}
        elif self.stage != "ready":
            return error(tag, -32002, "Finish initialization first")
        elif method == "tools/list":
            result = {"tools": list(self.tools.values())}
        elif method == "tools/call":
            name = params.get("name")
            if not isinstance(name, str) or name not in self.tools:
                return error(tag, -32602, "Unknown tool")
            try:
                result = self.call(name, params.get("arguments", {}))
            except (ValueError, OSError, RuntimeError, subprocess.SubprocessError) as exc:
                result = {"content": [{"type": "text", "text": str(exc)}], "isError": True}
        else:
            return error(tag, -32601, "Method not found")
        return {"jsonrpc": "2.0", "id": tag, "result": result}


def error(tag, code, text):
    return {"jsonrpc": "2.0", "id": tag, "error": {"code": code, "message": text}}


def serve(bridge, stdin, stdout):
    try:
        while line := stdin.readline(LIMIT + 1):
            if len(line) > LIMIT:
                while line and not line.endswith(b"\n"):
                    line = stdin.readline(LIMIT + 1)
                reply = error(None, -32600, "Message too long")
            else:
                try:
                    reply = bridge.dispatch(json.loads(line.decode("utf8")))
                except (ValueError, RecursionError):
                    reply = error(None, -32700, "Invalid JSON")
            if reply is not None:
                print(json.dumps(reply, separators=(",", ":")), file=stdout, flush=True)
    finally:
        bridge.close()


def command_line():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--player", type=Path, required=True)
    parser.add_argument("--disc", type=Path, required=True)
    parser.add_argument("--scratch", type=Path, required=True)
    parser.add_argument("--textures", type=Path)
    parser.add_argument("--wide", action="store_true", help="Run in 16:9")
    parser.add_argument("--scale", type=int, choices=(1, 2), default=1, help="Internal resolution, 1x or 2x")
    parser.add_argument("--msaa", type=int, choices=(0, 2, 4, 8), default=0)
    parser.add_argument("--clear-picture", action="store_true", help="Capture the final filtered picture")
    parser.add_argument("--sound-check", action="store_true", help="Expose offline mixer counts and peak level")
    parser.add_argument("--hd-movies", action="store_true")
    parser.add_argument("--hd-sound", action="store_true", help="Run the enhanced mixer offline")
    parser.add_argument("--sound-pack", type=Path, help="Local .omra bank. Never sent to the client")
    parser.add_argument("--coach", action="store_true")
    parser.add_argument("--allow-images", action="store_true", help="Permit this client to receive local game images")
    parser.add_argument("--recordings", type=Path, help="Enable named checkpoints from an external recording folder")
    return parser


def player_options(a):
    return dict(coach=a.coach, pack=a.textures, wide=a.wide, scale=a.scale, msaa=a.msaa,
                clear_picture=a.clear_picture, sound_check=a.sound_check, hd_movies=a.hd_movies,
                hd_sound=a.hd_sound, sound_pack=a.sound_pack)


if __name__ == "__main__":
    parser = command_line()
    a = parser.parse_args()
    try:
        routes = recordings(a.recordings) if a.recordings else {}
    except (KeyError, ValueError, OSError, RecursionError) as exc:
        parser.error(str(exc))

    def player(card=False, recorded=False):
        return Driver(a.player, a.disc, a.scratch, card=card, original_sight=recorded, **player_options(a))

    audio = a.sound_check or a.hd_sound or bool(a.sound_pack)
    serve(Bridge(player, a.allow_images, routes, sound_check=audio), sys.stdin.buffer, sys.stdout)
