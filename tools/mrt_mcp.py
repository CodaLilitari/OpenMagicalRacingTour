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


TOOLS = [
    tool("race_state", "Read frame, render count and player-one telemetry in this private offline session."),
    tool("race_step", "Hold the selected buttons and advance 1 to 7200 emulated frames. Omitted pads release all buttons.",
         {"frames": {"type": "integer", "minimum": 1, "maximum": 7200}, "p1": PAD, "p2": PAD}, ["frames"]),
    tool("race_screen", "Return this offline player's current image as a PNG and its telemetry. No input."),
    tool("race_reset", "Discard this session and start again on the same disc. No persistent VMU."),
]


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


class Bridge:
    def __init__(self, factory, allow_images=False):
        self.factory = factory
        self.stack = contextlib.ExitStack()
        self.player = None
        self.stage = "new"
        self.tools = {t["name"]: t for t in TOOLS if allow_images or t["name"] != "race_screen"}

    def close(self):
        self.player = None
        self.stack.close()

    def call(self, name, args):
        props = self.tools[name]["inputSchema"]
        if (not isinstance(args, dict) or set(args) - props["properties"].keys()
                or set(props["required"]) - args.keys()):
            raise ValueError("Check the argument names and required fields")
        if name == "race_step":
            step = (checked(args["frames"], 1, 7200), buttons(args.get("p1", [])), buttons(args.get("p2", [])))
        if name == "race_reset":
            self.close()
        if self.player is None:
            self.player = self.stack.enter_context(self.factory())
        images = []
        if name == "race_step":
            state = self.player.step(*step)
        elif name == "race_screen":
            state, path = self.player.shot()
            images.append({"type": "image", "mimeType": "image/png", "data": screen(path)})
        else:
            state = self.player.state()
        return {"content": [{"type": "text", "text": json.dumps(state, separators=(",", ":"))}, *images]}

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
                      "serverInfo": {"name": "omrt-practice", "version": "0.1.0"}}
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


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--player", type=Path, required=True)
    parser.add_argument("--disc", type=Path, required=True)
    parser.add_argument("--scratch", type=Path, required=True)
    parser.add_argument("--textures", type=Path)
    parser.add_argument("--coach", action="store_true")
    parser.add_argument("--allow-images", action="store_true", help="Permit this client to receive local game images")
    a = parser.parse_args()
    serve(Bridge(lambda: Driver(a.player, a.disc, a.scratch, coach=a.coach, pack=a.textures),
                 a.allow_images), sys.stdin.buffer, sys.stdout)
