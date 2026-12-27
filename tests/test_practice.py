"""Inputs for the optional practice features, with no game files or drivers."""
from dataclasses import replace
import base64
import io
import json
from pathlib import Path
import sys
import tempfile
import unittest
from unittest import mock
import zipfile

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tools"))
import build_dc as bd
import mrt_mcp as mcp
import portable
import race_driver
import replay
import setup_player as setup
from win_textures import detail_class


class Scratch(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.base = Path(temp.name).resolve()


class Profiles(Scratch):
    def test_detail_relies_on_used_dimensions_and_correspondence(self):
        def grade(used, match="terrain", err=12):
            return detail_class((64, 64), used, (128, 128), match, err)
        self.assertEqual(grade((64, 64)), "same")
        self.assertEqual(grade((128, 64)), "detail")
        self.assertEqual(grade((64, 128), "obj:wall"), "detail")
        self.assertEqual(grade((128, 128), "terrain_ani"), "detail")
        self.assertEqual(grade((128, 63)), "reduced-axis")
        self.assertEqual(grade((128, 129)), "unknown")
        self.assertEqual(grade((128, 64), "fallback"), "visual")
        self.assertEqual(grade((128, 64), err=12.01), "colour")
        self.assertEqual(grade((128, 64), err=float("nan")), "colour")

    def fake(self):
        base = self.base
        for name in ("disc.txt", setup.pkg.player_binary_name(), "SDL3.dll", *setup.pkg.PLAYER_BINDINGS.values(),
                     "textures/manifest.tsv", "saves/A1.bin"):
            path = base / name
            path.parent.mkdir(exist_ok=True)
            path.write_text("owned", encoding="utf8")
        setup._store(base, setup.Settings(), "detail", "test")
        return base

    def test_switch_profile_and_keep_card(self):
        root = self.fake()
        cfg = setup.Settings(players=3, msaa=4, coach=True, wide=True, textures="detail")
        setup.configure(root, cfg)
        self.assertEqual(setup.load(root)[1], cfg)
        self.assertIn("--textures", (root / "options.txt").read_text())
        with self.assertRaisesRegex(ValueError, "missing"):
            setup.configure(root, replace(cfg, textures="full"))
        self.assertEqual(setup.load(root)[1], cfg)
        setup.configure(root, setup.Settings())
        self.assertNotIn("\n--textures", (root / "options.txt").read_text())
        self.assertEqual((root / "saves/A1.bin").read_bytes(), b"owned")

    def test_keep_custom_settings_and_launcher(self):
        root = self.fake()
        script = "play.bat" if setup.pkg.WINDOWS else "play.sh"
        for name in (script, "options.txt", setup.pkg.player_binary_name()):
            path = root / name
            orig = path.read_bytes()
            path.write_bytes(b"user edits")
            with self.assertRaises(ValueError):
                setup.configure(root, setup.Settings(coach=True))
            self.assertEqual(path.read_bytes(), b"user edits")
            path.write_bytes(orig)

    def test_preflight_before_any_build(self):
        dest = self.base / "player"
        with self.assertRaises(FileNotFoundError):
            setup.configure(dest, setup.Settings())
        self.assertFalse(dest.exists())
        disc = self.base / "test.gdi"
        disc.touch()
        with self.assertRaisesRegex(ValueError, "Windows"):
            setup.create(disc, dest, setup.Settings(textures="detail"))
        with self.assertRaisesRegex(ValueError, "empty"):
            setup.create(disc, self.base, setup.Settings())
        for cfg in (setup.Settings(players=True), setup.Settings(textures="custom"),
                    setup.Settings(scale=9), setup.Settings(coach="false")):
            with self.assertRaises(ValueError):
                cfg.validate()

    def test_cached_download_uses_fixed_size_and_hash(self):
        path = self.base / "test.zip"
        with zipfile.ZipFile(path, "w") as z:
            z.writestr("tool/bin/app", b"test")
        spec = portable.Download("test/tool", "v1", path.name, path.stat().st_size, bd.file_hash(path), "tool")
        self.assertEqual(portable.obtain(spec, self.base), path)
        portable.unpack(spec, path, self.base)
        with self.assertRaisesRegex(ValueError, "fresh directory"):
            portable.unpack(spec, path, self.base)
        path.write_bytes(b"x" * spec.size)
        with self.assertRaisesRegex(ValueError, "SHA-256"):
            portable.obtain(spec, self.base, download=True)
        path.unlink()
        with self.assertRaisesRegex(ValueError, "Missing"):
            portable.obtain(spec, self.base)

    def test_bundle_rejects_missing_extra_and_changed_sources(self):
        root = self.base
        src = root / "katana-recomp/tools"
        src.mkdir(parents=True)
        for name in ("headless.py", "play.py"):
            (src / name).write_bytes(b"test")
        receipt = dict(schema=1, katana_recomp_commit="d" * 40, patches_sha256={},
                       toolkit_files={"tools/" + f.name: bd.file_hash(f) for f in src.iterdir()})
        (root / "omrt-source.json").write_text(json.dumps(receipt))
        with mock.patch.object(bd, "ROOT", root):
            self.assertEqual(bd.toolkit_inputs()["katana_recomp_commit"], "d" * 40)
            (src / "other.py").touch()
            with self.assertRaisesRegex(ValueError, "changed"):
                bd.bundled_toolkit()
            (src / "other.py").unlink()
            (src / "play.py").write_bytes(b"EDIT")
            with self.assertRaisesRegex(ValueError, "changed"):
                bd.bundled_toolkit()
            (src / "play.py").unlink()
            with self.assertRaisesRegex(ValueError, "changed"):
                bd.bundled_toolkit()


class Recordings(Scratch):
    def test_only_forward_bounded_recordings(self):
        valid = dict(schema=1, name="example", description="synthetic", level="test", card=None,
                     events=[[9, 4, 0], ["shot", 10, 7, "f" * 64]], summary=[10, 7, 6, 1, 0, 0])
        def read(**updates):
            path = self.base / "test.json"
            path.write_text(json.dumps({**valid, **updates}))
            return replay.read_route(path)
        self.assertEqual(read(), valid)
        shot = valid["events"][1]
        for events in ([[0, 0, 0], shot], [[True, 0, 0], shot], [[9, 0, -1], shot],
                       [[9, 0, 0], shot, shot], [[8, 0, 0], shot], [[9, 4, 0]],
                       [[9, 0, 0], ["shot", 10, 7, "0" * 63]], [[7201, 0, 0]]):
            with self.assertRaises(ValueError):
                read(events=events)
        for bad in ({"name": "../test"}, {"card": "f"}, {"command": "test"},
                    {"summary": [10, 7, 0, 0, 0, 0]}):
            with self.assertRaises(ValueError):
                read(**bad)

    def test_batched_input_validates_every_step_before_moving(self):
        make = mock.MagicMock()
        bridge = mcp.Bridge(make)
        self.addCleanup(bridge.close)
        self.assertNotIn("race_checkpoint", bridge.tools)
        for steps in ([], None, "steps", [{"frames": 1}] * 129, [{"frames": 4000}, {"frames": 3201}],
                      [{"frames": 2}, {"frames": True}], [{"frames": 2}, {"frames": 1, "p1": ["a", "a"]}],
                      [{"frames": 1}, {"path": "x"}], [{"frames": 1}, {"frames": 1, "p2": ["missing"]}]):
            with self.assertRaises(ValueError):
                bridge.call("race_sequence", {"steps": steps})
        make.assert_not_called()
        player = make.return_value.__enter__.return_value
        player.step.side_effect = [{"frame": 3}, {"frame": 7201}]
        result = bridge.call("race_sequence", {"steps": [{"frames": 2, "p1": ["start"]},
                                                        {"frames": 7198, "p2": ["a"]}]})
        self.assertEqual(json.loads(result["content"][0]["text"]), {"frame": 7201})
        self.assertEqual(player.step.call_args_list, [mock.call(2, 8, 0), mock.call(7198, 0, 4)])

    def test_in_memory_recording_catalogue(self):
        with self.assertRaisesRegex(ValueError, "No JSON"):
            mcp.recordings(self.base)
        sample = dict(schema=1, name="demo", description="test", level="case", card="a" * 64,
                      events=[[9, 4, 0], ["shot", 10, 7, "f" * 64]], summary=[10, 7, 7, 0, 0, 0])
        path = self.base / "wrong.json"
        path.write_text(json.dumps(sample))
        with self.assertRaisesRegex(ValueError, "matching"):
            mcp.recordings(self.base)
        path = path.rename(self.base / "demo.json")
        make = mock.MagicMock()
        bridge = mcp.Bridge(make, routes=mcp.recordings(self.base))
        self.addCleanup(bridge.close)
        path.write_text("replaced after setup")
        listed = bridge.call("race_recordings", {})
        self.assertEqual(json.loads(listed["content"][0]["text"])["recordings"],
                         [dict(name="demo", level="case", frames=10, checkpoints=1, temporary_card=True)])
        for name, index in [("demo", 2), ("demo", False), ("demo", 0), ("../demo", 1), ([], 1)]:
            with self.assertRaises(ValueError):
                bridge.call("race_checkpoint", dict(recording=name, checkpoint=index))
        make.assert_not_called()
        player = make.return_value.__enter__.return_value
        player.state.return_value = {"frame": 1}
        player.step.return_value = {"frame": 9}
        with self.assertRaisesRegex(ValueError, "unexpected number"):
            bridge.call("race_checkpoint", dict(recording="demo", checkpoint=1))
        make.assert_called_once_with(card=True)
        self.assertIsNone(bridge.player)
        make.return_value.__exit__.assert_called_once()

    def test_checkpoint_stops_before_next_event_and_allows_takeover(self):
        picture = self.base / "frame.ppm"
        picture.write_bytes(b"P6\n1 1\n255\n\x10\x80\x21")
        digest = bd.file_hash(picture)
        route = dict(name="demo", level="case", card=None,
                     events=[[9, 4, 0], ["shot", 10, 7, digest], [2, 0, 0], ["shot", 12, 8, "f" * 64]])
        make = mock.MagicMock()
        player = make.return_value.__enter__.return_value
        player.state.return_value = {"frame": 1}
        state = dict(frame=10, renders=7, game=dict(active=True, course=2))
        player.step.side_effect = [state, dict(frame=13)]
        player.shot.return_value = state, picture
        bridge = mcp.Bridge(make, routes={"demo": route})
        self.addCleanup(bridge.close)
        checkpoint = bridge.call("race_checkpoint", dict(recording="demo", checkpoint=1))
        self.assertEqual(len(checkpoint["content"]), 1)
        checked = json.loads(checkpoint["content"][0]["text"])
        self.assertEqual(checked["recording"]["samples"], 1)
        self.assertEqual(checked["recording"]["images_equal"], 1)
        self.assertEqual(checked["recording"]["images_changed"], [])
        player.step.assert_called_once_with(9, 4, 0)
        with self.assertRaises(ValueError):
            bridge.call("race_checkpoint", dict(recording="unknown", checkpoint=1))
        bridge.call("race_step", dict(frames=3, p1=["left"]))
        player.step.assert_called_with(3, 64, 0)
        make.assert_called_once_with(card=False)

    def test_local_screen(self):
        path = self.base / "example.ppm"
        data = b"P6\n1 1\n255\n\x20\xff\x12"
        path.write_bytes(data)
        self.assertTrue(base64.b64decode(mcp.screen(path)).startswith(b"\x89PNG"))
        path.write_bytes(data[:-1])
        with self.assertRaises(ValueError):
            mcp.screen(path)

    def test_offline_protocol_invalid_commands_and_teardown(self):
        player = mock.MagicMock()
        player.__enter__.return_value = player
        player.step.return_value = {"frame": 2}
        make = mock.Mock(return_value=player)
        bridge = mcp.Bridge(make)
        self.assertNotIn("race_screen", bridge.tools)
        def req(n, method="tools/call", **params):
            return json.dumps(dict(jsonrpc="2.0", id=n, method=method, params=params)).encode() + b"\n"
        stream = io.BytesIO(b"bad\n" + req(1, "tools/list") +
                            req(2, "initialize", protocolVersion=mcp.PROTOCOL, capabilities={}, clientInfo={}) +
                            b'{"jsonrpc":"2.0","method":"notifications/initialized"}\n' +
                            req(3, "tools/list") + req(4, name="race_state", arguments={"path": "/tmp"}) +
                            req(5, name="race_step", arguments={"frames": 7201}) +
                            req(6, name="race_step", arguments={"frames": 1, "p1": ["a", "rt"]}) +
                            req(7, name="race_screen") + req(8, "ping"))
        out = io.StringIO()
        mcp.serve(bridge, stream, out)
        rows = [json.loads(line) for line in out.getvalue().splitlines()]
        self.assertEqual(len(rows), 9)
        self.assertEqual(rows[0]["error"]["code"], -32700)
        self.assertIn("error", rows[1])
        self.assertEqual(rows[2]["result"]["serverInfo"]["version"], setup.VERSION.removeprefix("v"))
        self.assertEqual(len(rows[3]["result"]["tools"]), 4)
        for i in (4, 5):
            self.assertTrue(rows[i]["result"]["isError"])
        self.assertEqual(rows[6]["result"]["content"][0]["text"], '{"frame":2}')
        self.assertEqual(rows[7]["error"]["code"], -32602)
        self.assertEqual(rows[8]["result"], {})
        make.assert_called_once()
        player.step.assert_called_once_with(1, race_driver.mask(["a", "rt"]), 0)
        player.__exit__.assert_called_once()
