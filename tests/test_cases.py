"""Synthetic unit tests for tools/check_cases.py and pinned reference JSONs.

Requires no disc image, no kr_headless binary, and no kr_play binary.
"""

from __future__ import annotations

import json
from pathlib import Path
import re
import sys
import tempfile
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
import check_cases as cc  # noqa: E402


def synthetic_trace(case_name: str, *, follow_plan=None, wait_origins=None) -> str:
    """Build a complete, internally consistent synthetic kr_headless trace log."""
    spec = cc.CASES[case_name]
    cycles = spec.cycles + 4096
    stop_frame = cycles // cc.FRAME_CYCLES
    lines = [
        f"katana-recomp: cycle target at virtual cycle {cycles} (frame {stop_frame}), pr 8c065508 sr 40000110",
        f"katana-recomp: yuv_textures={max(spec.min_yuv, 62)} ta_blocks=500000 render_requests=1500",
        "katana-recomp: ta polygons=1000 sprites=6 modifiers=0 textured=900 vertices=3000 strips=500 lists=400,0,100,0,100",
        "katana-recomp: ta orphans=0 invalid_lists=0 partial=0 reserved=0 nonfinite_xyz=0 short_strips=0 pending=0",
        "katana-recomp: ta geometry complete_strips=500 short_one=0 short_two=0 interrupted_strips=0 "
        "dropped_vertices=0 open_vertices=0 triangle_candidates=1000 nonfinite_triangles=0 zero_area_xy=10 "
        "polygon_vertices=2000 repeated_xy=2",
        "katana-recomp: ta textures slots=900 secondary=0 bases=120 high=0 linear=0 stride=0 mip=400 vq=400 "
        "invalid_dual=0 formats=100,200,300,100,100,50,50,0",
        "katana-recomp: ta probe sampled=900 differing=0 unsupported=0 unavailable=0",
        "katana-recomp: sq pc=8c0164a4 low=10000000 high=100001e0 q0=100 q1=50",
        "katana-recomp: sq untracked=0",
        "katana-recomp: audio frames=441000 peak=16384 fnv64=0123456789abcdef",
    ]
    for action, trk in spec.expected_cdda:
        if action == "play":
            secs = cc.AUDIO_TRACK_SECTORS[trk]
            lines.append(f"gdrom: cdda play tracks {trk}-{trk} repeat 15 sectors {secs}")
        else:
            lines.append(f"gdrom: cdda {action} track {trk}")
    for fname in spec.full_files:
        fad, secs = cc.DISC_FILES[fname]
        lines.append(f"gdrom: dma fad {fad} count {secs}")
    for fname in spec.partial_files:
        fad, _ = cc.DISC_FILES[fname]
        lines.append(f"gdrom: dma fad {fad} count 200")

    if follow_plan is None:
        for idx, (port, frame, mask, _) in enumerate(cc.parse_fixed_script(spec.script), 1):
            suffix = "" if port == "A" else f" on port {port}"
            lines.append(f"katana-recomp: Maple frame {frame} sampled script entry {idx} (0x{mask}){suffix}")
    else:
        assert wait_origins is not None
        for w_idx, (pc, wf) in enumerate(wait_origins, 1):
            lines.append(f"katana-recomp: Maple frame {wf} reached script wait {w_idx} ({pc})")
        origins = [0] + [wf for _, wf in wait_origins]
        for idx, (part, port, rel, mask) in enumerate(follow_plan, 1):
            suffix = "" if port == "A" else f" on port {port}"
            lines.append(
                f"katana-recomp: Maple frame {origins[part] + rel} sampled script entry {idx} (0x{mask}){suffix}"
            )

    req_set = set(spec.required_watches)
    for i, pc in enumerate(cc.WATCH_FUNCTIONS):
        if pc in req_set:
            hits = 2 if pc in ("8c05c6c0", "8c0ad8a0") else 5
            first = (i + 1) * 1000
            last = first + 500
            lines.append(f"katana-recomp: watch {pc} hits={hits} first={first} last={last} first_pr=8c05dfce last_pr=8c05dfce")
        else:
            lines.append(f"katana-recomp: watch {pc} hits=0 first=0 last=0 first_pr=00000000 last_pr=00000000")

    if spec.watch_vec:
        for hit in range(1, 5):
            cyc = 7_000_000_000 + hit * 10_000_000
            lines.append(
                f"katana-recomp: vec 0 pc={cc.RESPONSE_VEC_ENTRY} hit={hit} cycle={cyc} "
                f"pr=8c0c7dd0 address=8c198850 words=0000000{hit},f003ff7d,00000000"
            )
            lines.append(
                f"katana-recomp: vec 1 pc={cc.RESPONSE_VEC_ENTRY} hit={hit} cycle={cyc} "
                f"pr=8c0c7dd0 address=8c19885c words=00000000,00001000,00000000"
            )
    return "\n".join(lines)


class TestCaseSpecs(unittest.TestCase):
    def test_required_cases_and_suites(self):
        expected = {
            "boot_title",
            "menus_options",
            "menus_demo",
            "adventure_start",
            "timetrial_blizzard",
            "timetrial_space",
            "timetrial_haunted",
            "timetrial_dinosaur",
            "timetrial_pirates",
            "response_neutral",
            "response_accel",
            "response_steer",
            "multiplayer_2p",
        }
        self.assertEqual(set(cc.CASES), expected)
        self.assertEqual(set(cc.SUITES["all"]), expected)
        covered_by_subsuites = set()
        for key in ("boot", "tracks", "response", "multiplayer"):
            covered_by_subsuites.update(cc.SUITES[key])
        self.assertEqual(covered_by_subsuites, expected)

    def test_case_specs_are_internally_valid(self):
        for name, spec in cc.CASES.items():
            with self.subTest(case=name):
                self.assertEqual(spec.name, name)
                self.assertGreater(spec.cycles, 0)
                entries = cc.parse_fixed_script(spec.script)
                if spec.ports > 1:
                    self.assertTrue(any(p == "B" for p, _, _, _ in entries))
                for fname in (*spec.full_files, *spec.partial_files):
                    self.assertIn(fname, cc.DISC_FILES)
                for action, trk in spec.expected_cdda:
                    self.assertIn(action, ("play", "pause", "resume"))
                    self.assertIn(trk, cc.AUDIO_TRACK_SECTORS)
                for pc in (*spec.required_watches, *spec.wait_chain):
                    self.assertIn(pc, cc.WATCH_FUNCTIONS)
                for pc in spec.wait_chain:
                    self.assertIn(pc, cc.WAIT_ROLES)


class TestScriptsAndWaits(unittest.TestCase):
    def test_parse_fixed_script_valid_and_invalid(self):
        parsed = cc.parse_fixed_script("B5:0000,350:0008,360:0000,B1600:0020:80800000")
        self.assertEqual(parsed, [
            ("B", 5, "0000", None),
            ("A", 350, "0008", None),
            ("A", 360, "0000", None),
            ("B", 1600, "0020", "80800000"),
        ])
        self.assertEqual(cc.parse_fixed_script(""), [])
        for bad in ("10:0004,10:0000", "20:0004,10:0000", "E10:0004", "10:ZZZZ", "10:0004:123", "bad"):
            with self.subTest(bad=bad), self.assertRaises(ValueError):
                cc.parse_fixed_script(bad)

    def test_build_following_script_single_and_multiport(self):
        adv_waits = [
            {"wait": "8c082960", "frame": 374},
            {"wait": "8c0b7160", "frame": 745},
            {"wait": "8c0b6c00", "frame": 903},
            {"wait": "8c0b6a40", "frame": 1003},
            {"wait": "8c0b8340", "frame": 1101},
            {"wait": "8c05c6c0", "frame": 1211},
            {"wait": "8c0b1f20", "frame": 1424},
            {"wait": "8c0b3020", "frame": 1652},
            {"wait": "8c0b4500", "frame": 1911},
            {"wait": "8c0b3ee0", "frame": 2054},
            {"wait": "8c0adec0", "frame": 2697},
        ]
        text, plan = cc.build_following_script("adventure_start", adv_waits)
        self.assertIn("@8c05c6c0,189:0008,199:0000", text)
        self.assertIn("@8c0adec0,53:0004,603:0000", text)
        self.assertEqual(len(plan), len(cc.parse_fixed_script(cc.CASES["adventure_start"].script)))

        vs_waits = [
            {"wait": "8c082960", "frame": 374},
            {"wait": "8c0b7160", "frame": 745},
            {"wait": "8c0b6c00", "frame": 903},
            {"wait": "8c0b6c80", "frame": 1063},
            {"wait": "8c0b1f20", "frame": 1173},
            {"wait": "8c0b3ee0", "frame": 1759},
            {"wait": "8c0adec0", "frame": 2402},
        ]
        vs_text, vs_plan = cc.build_following_script("multiplayer_2p", vs_waits)
        self.assertTrue(vs_text.startswith("B5:0000,350:0008,360:0000,@8c082960"))
        self.assertIn("@8c0adec0,98:0004,B98:0004,698:0000,B698:0000", vs_text)
        self.assertEqual(len(vs_plan), len(cc.parse_fixed_script(cc.CASES["multiplayer_2p"].script)))

    def test_validate_wait_table_rejects_malformed(self):
        good = {
            "seed_function": cc.SEED_FUNCTION,
            "seed": cc.BASELINE_SEED,
            "wait_roles": cc.WAIT_ROLES,
            "cases": {
                name: [{"wait": pc, "frame": 100 * (i + 1)} for i, pc in enumerate(spec.wait_chain)]
                for name, spec in cc.CASES.items()
            },
        }
        cc.validate_wait_table(good)

        # Missing top-level key
        bad1 = dict(good)
        del bad1["seed"]
        with self.assertRaises(ValueError):
            cc.validate_wait_table(bad1)

        # Non-increasing wait frames
        bad2 = json.loads(json.dumps(good))
        bad2["cases"]["menus_options"][1]["frame"] = 50
        with self.assertRaises(ValueError):
            cc.validate_wait_table(bad2)

        # Boolean masquerading as int
        bad3 = json.loads(json.dumps(good))
        bad3["cases"]["menus_options"][0]["frame"] = True
        with self.assertRaises(ValueError):
            cc.validate_wait_table(bad3)

        # Wrong wait address
        bad4 = json.loads(json.dumps(good))
        bad4["cases"]["menus_options"][0]["wait"] = "8c000000"
        with self.assertRaises(ValueError):
            cc.validate_wait_table(bad4)


class TestObservations(unittest.TestCase):
    def test_synthetic_traces_pass_for_all_cases(self):
        for name in cc.CASES:
            with self.subTest(case=name):
                obs = cc.parse_observations(name, synthetic_trace(name))
                self.assertEqual(obs["audio"]["fnv64"], "0123456789abcdef")
                self.assertEqual(obs["render_requests"], 1500)

    def test_follow_mode_observations_and_mismatch(self):
        waits = [
            {"wait": "8c082960", "frame": 374},
            {"wait": "8c0b7160", "frame": 745},
            {"wait": "8c0b6c00", "frame": 903},
            {"wait": "8c0b5fe0", "frame": 1083},
        ]
        _, plan = cc.build_following_script("menus_options", waits)
        origins = [(w["wait"], w["frame"]) for w in waits]
        log = synthetic_trace("menus_options", follow_plan=plan, wait_origins=origins)
        obs = cc.parse_observations("menus_options", log, follow_plan=plan)
        self.assertEqual(obs["frame"], cc.CASES["menus_options"].cycles // cc.FRAME_CYCLES)

        # Wrong wait address in log must fail
        bad_log = log.replace("reached script wait 2 (8c0b7160)", "reached script wait 2 (8c0b6c00)")
        with self.assertRaisesRegex(ValueError, "script waits"):
            cc.parse_observations("menus_options", bad_log, follow_plan=plan)

    def test_audio_tail_rejects_intro_only_and_silent_channel(self):
        import wave

        with tempfile.TemporaryDirectory() as tmp:
            path = Path(tmp) / "mix.wav"
            active = b"\x40\x00\xc0\xff"
            for tail in (b"\x00" * 4, b"\x7f\x00\x00\x00", b"\x01\x00\xff\xff", active):
                with self.subTest(tail=tail):
                    with wave.open(str(path), "wb") as out:
                        out.setnchannels(2)
                        out.setsampwidth(2)
                        out.setframerate(44100)
                        out.writeframes(active * 44100 + tail * (44100 * 3))
                    if tail == active:
                        result = cc.check_audio_tail(path, 44100 * 4)
                        self.assertEqual(result["tail_active"], [132300, 132300])
                        self.assertEqual(len(result["tail_sha256"]), 64)
                    else:
                        with self.assertRaisesRegex(ValueError, "silent"):
                            cc.check_audio_tail(path, 44100 * 4)
            with self.assertRaisesRegex(ValueError, "frame count"):
                cc.check_audio_tail(path, 44100 * 4 - 1)

    def test_native_preview_rejects_single_pixel_and_solid_color(self):
        fields = dict(width=640, height=480, nonblack=1)
        count = 640 * 480
        with self.assertRaisesRegex(ValueError, "blank"):
            cc.check_native_preview(fields, b"\xff\xff\xff" + bytes((count - 1) * 3))
        fields["nonblack"] = count
        with self.assertRaisesRegex(ValueError, "uniform"):
            cc.check_native_preview(fields, b"\x10\x20\x30" * count)
        with self.assertRaisesRegex(ValueError, "malformed"):
            cc.check_native_preview(fields, b"")

    def test_native_views_distinguish_races_and_check_both_players(self):
        fields = dict(width=640, height=480, nonblack=640 * 240, triangles=800)
        half = bytes(range(256)) * (640 * 240 * 3 // 256)
        blank = bytes(len(half))
        bot, top = (fields, blank + half), (fields, half + blank)
        cc.check_native_scene("multiplayer_2p", [bot, top], {})
        for bad in ([bot], [bot, bot], [top, bot], [bot, (fields, b"\xff" * len(half) + blank)]):
            with self.assertRaises(ValueError):
                cc.check_native_scene("multiplayer_2p", bad, {})
        frames = {}
        good = [(fields, half * 2)]
        cc.check_native_scene("timetrial_space", good, frames)
        with self.assertRaisesRegex(ValueError, "identical"):
            cc.check_native_scene("timetrial_haunted", good, frames)
        with self.assertRaisesRegex(ValueError, "sparse"):
            cc.check_native_scene("response_accel", [(dict(fields, triangles=2), half * 2)], {})

    def test_native_cannot_replace_baseline(self):
        import contextlib
        import io

        errors = io.StringIO()
        with contextlib.redirect_stderr(errors), self.assertRaises(SystemExit):
            cc.main(["--native", "--update", "--boot", ".", "--runner", ".", "--disc", "."])
        self.assertIn("--native", errors.getvalue())

    def test_rejects_trace_defects(self):
        base_log = synthetic_trace("adventure_start")
        mutations = [
            ("ta orphans=0", "ta orphans=1"),
            ("nonfinite_xyz=0", "nonfinite_xyz=1"),
            ("sq untracked=0", "sq untracked=1"),
            ("play tracks 15-15 repeat 15 sectors 12370", "play tracks 15-15 repeat 15 sectors 12369"),
            ("play tracks 15-15", "play tracks 5-5"),
            ("fad 308216 count 467", "fad 308216 count 466"),
            ("watch 8c0b4500 hits=5", "watch 8c0b4500 hits=0"),
            ("watch 8c05c6c0 hits=2", "watch 8c05c6c0 hits=1"),
            ("audio frames=441000", "audio frames=0"),
            ("peak=16384", "peak=0"),
            ("yuv_textures=140", "yuv_textures=10"),
            ("Maple frame 1000 sampled", "Maple frame 1050 sampled"),
        ]
        for old, new in mutations:
            with self.subTest(old=old):
                self.assertIn(old, base_log)
                with self.assertRaises(ValueError):
                    cc.parse_observations("adventure_start", base_log.replace(old, new, 1))

        with self.assertRaisesRegex(ValueError, "unresolved jump"):
            cc.parse_observations("adventure_start", base_log + "\nunresolved jump at 8c060000 to 8c060010")


class TestComparisons(unittest.TestCase):
    def test_summary_and_preview_mismatch_reporting(self):
        obs = cc.parse_observations("menus_options", synthetic_trace("menus_options"))
        pin = cc.summary_pin_record(obs)
        self.assertEqual(cc.compare_summary_pin("menus_options", obs, pin), [])

        bad_pin = dict(pin, audio_fnv64="fedcba9876543210")
        diffs = cc.compare_summary_pin("menus_options", obs, bad_pin)
        self.assertTrue(any("audio_fnv64" in d for d in diffs))

        fields = dict(
            request=520, cycle=4_000_000_000, width=640, height=480,
            triangles=1200, nonblack=300000, rgb_fnv64="1122334455667788",
            rgb_sha256="a" * 64,
        )
        p_pin = cc.preview_pin_record(fields)
        self.assertEqual(cc.compare_preview_pins("menus_options", [(fields, b"")], [p_pin]), [])
        bad_p = dict(p_pin, rgb_sha256="b" * 64)
        p_diffs = cc.compare_preview_pins("menus_options", [(fields, b"")], [bad_p])
        self.assertTrue(any("rgb_sha256" in d for d in p_diffs))

    def test_response_comparison_and_divergence_checks(self):
        pre_req, post_req = 1172, 1185
        pre_cyc = 2599 * cc.FRAME_CYCLES
        post_cyc = 2625 * cc.FRAME_CYCLES
        base_img = bytes([10, 20, 30]) * (640 * 480)
        accel_img = bytes([50, 60, 70]) * 20_000 + base_img[20_000 * 3:]
        steer_img = bytes([90, 10, 200]) * 25_000 + base_img[25_000 * 3:]

        batches = {
            "response_neutral": [
                ({"request": pre_req, "cycle": pre_cyc, "width": 640, "height": 480, "rgb_sha256": "0" * 64}, base_img),
                ({"request": post_req, "cycle": post_cyc, "width": 640, "height": 480, "rgb_sha256": "1" * 64}, base_img),
            ],
            "response_accel": [
                ({"request": pre_req, "cycle": pre_cyc, "width": 640, "height": 480, "rgb_sha256": "0" * 64}, base_img),
                ({"request": post_req, "cycle": post_cyc, "width": 640, "height": 480, "rgb_sha256": "2" * 64}, accel_img),
            ],
            "response_steer": [
                ({"request": pre_req, "cycle": pre_cyc, "width": 640, "height": 480, "rgb_sha256": "0" * 64}, base_img),
                ({"request": post_req, "cycle": post_cyc, "width": 640, "height": 480, "rgb_sha256": "3" * 64}, steer_img),
            ],
        }
        vecs = {
            "response_neutral": [(pre_cyc - 10, "0,a,0", "0,1000,0"), (post_cyc - 10, "0,a,0", "0,1000,0")],
            "response_accel": [(pre_cyc - 10, "0,a,0", "0,1000,0"), (post_cyc - 10, "1,b,0", "0,1000,0")],
            "response_steer": [(pre_cyc - 10, "0,a,0", "0,1000,0"), (post_cyc - 10, "2,c,0", "5,0ff0,0")],
        }
        rows = cc.build_response_rows(batches, vecs, requests=(pre_req, post_req))
        cc.verify_response_behavior(rows)

        ref = {str(r["request"]): {"digest_sha256": cc.canonical_digest(r)} for r in rows}
        self.assertEqual(cc.compare_response_reference(rows, ref), [])

        bad_ref = dict(ref, **{str(post_req): {"digest_sha256": "f" * 64}})
        self.assertTrue(cc.compare_response_reference(rows, bad_ref))

        # Premature divergence before input frame must fail
        batches["response_accel"][0] = (batches["response_accel"][0][0], accel_img)
        bad_rows = cc.build_response_rows(batches, vecs, requests=(pre_req, post_req))
        with self.assertRaisesRegex(ValueError, "before input"):
            cc.verify_response_behavior(bad_rows)


class TestGpuAndState(unittest.TestCase):
    def test_ppm_and_rgb_tolerance(self):
        with tempfile.TemporaryDirectory() as tmp:
            p = Path(tmp) / "img.ppm"
            pixels = bytes([10, 10, 10, 20, 30, 40])
            p.write_bytes(b"P6\n2 1\n255\n" + pixels)
            self.assertEqual(cc.read_ppm(p), (2, 1, pixels))
            p.write_bytes(b"P5\n2 1\n255\n" + pixels)
            with self.assertRaises(ValueError):
                cc.read_ppm(p)

        exp = bytes([0, 0, 0, 100, 100, 100, 200, 200, 200, 50, 50, 50])
        act = bytes([0, 0, 0, 100, 108, 100, 200, 200, 209, 60, 40, 50])
        ident, close, beyond = cc.compare_rgb(exp, act, tolerance=8)
        self.assertEqual((ident, close, beyond), (0.25, 0.5, 2))

    def test_split_screen_composite(self):
        top = bytes([10, 20, 30]) * (4 * 2) + bytes([0, 0, 0]) * (4 * 2)
        bot = bytes([0, 0, 0]) * (4 * 2) + bytes([40, 50, 60]) * (4 * 2)
        comp = cc.composite_split_screen(bot, top, width=4, height=4)
        self.assertEqual(comp[:24], bytes([10, 20, 30]) * 8)
        self.assertEqual(comp[24:], bytes([40, 50, 60]) * 8)

    def test_state_test_log_and_toc(self):
        cc.parse_state_test_log(
            "katana-recomp: state: test: safe points 2550 to 2750 the same after loading the snapshot of 2550\n",
            2550, 2750,
        )
        with self.assertRaises(ValueError):
            cc.parse_state_test_log("katana-recomp: state: mismatch at 2600\n", 2550, 2750)

        with tempfile.TemporaryDirectory() as tmp:
            toc = Path(tmp) / "disc.toc"
            toc.write_text("# comment\n" + "\n".join(cc.EXPECTED_TOC) + "\n", encoding="ascii")
            cc.verify_toc(toc)
            toc.write_text("1 data 0 999 track01.iso\n", encoding="ascii")
            with self.assertRaises(ValueError):
                cc.verify_toc(toc)


class TestPinnedReferences(unittest.TestCase):
    def test_pinned_json_files_are_complete_and_consistent(self):
        for path in (cc.SUMMARY_REF, cc.PREVIEW_REF, cc.WAITS_REF, cc.RESPONSE_REF):
            self.assertTrue(path.is_file(), f"missing pinned reference file {path}")

        summaries = cc.read_json_strict(cc.SUMMARY_REF)
        self.assertEqual(set(summaries["cases"]), set(cc.CASES))
        for name, row in summaries["cases"].items():
            with self.subTest(summary=name):
                self.assertRegex(row["summary_sha256"], r"^[0-9a-f]{64}$")
                self.assertRegex(row["audio_fnv64"], r"^[0-9a-f]{16}$")
                self.assertGreater(row["render_requests"], 0)
                self.assertGreater(row["polygons"], 0)

        previews = cc.read_json_strict(cc.PREVIEW_REF)
        self.assertEqual(set(previews["cases"]), set(cc.CASES))
        track_hashes = set()
        response_hashes = set()
        for name, frames in previews["cases"].items():
            with self.subTest(preview=name):
                self.assertGreaterEqual(len(frames), 1)
                for f in frames:
                    self.assertEqual((f["width"], f["height"]), (640, 480))
                    self.assertRegex(f["rgb_sha256"], r"^[0-9a-f]{64}$")
                    self.assertRegex(f["metadata_sha256"], r"^[0-9a-f]{64}$")
                    self.assertRegex(f["rgb_fnv64"], r"^[0-9a-f]{16}$")
                if name in ("adventure_start", "timetrial_blizzard", "timetrial_space",
                            "timetrial_haunted", "timetrial_dinosaur", "timetrial_pirates"):
                    track_hashes.add(frames[-1]["rgb_sha256"])
                if name in cc.RESPONSE_CASES:
                    response_hashes.add(frames[-1]["rgb_sha256"])
        self.assertEqual(len(track_hashes), 6, "all 6 race tracks must have distinct final previews")
        self.assertEqual(len(response_hashes), 3, "neutral/accel/steer must have distinct final previews")
        self.assertEqual(len(previews["cases"]["multiplayer_2p"]), 2, "2P must pin both split-screen halves")

        waits = cc.read_json_strict(cc.WAITS_REF)
        cc.validate_wait_table(waits)
        for name in cc.CASES:
            text, plan = cc.build_following_script(name, waits["cases"][name])
            if cc.CASES[name].script:
                self.assertTrue(text)
                self.assertGreater(len(plan), 0)

        resp = cc.read_json_strict(cc.RESPONSE_REF)
        self.assertEqual(set(resp["requests"]), {str(r) for r in cc.RESPONSE_REQUESTS})
        for key, item in resp["requests"].items():
            self.assertRegex(item["digest_sha256"], r"^[0-9a-f]{64}$")
        self.assertEqual(resp["requests"][str(cc.RESPONSE_REQUESTS[0])]["pixels_n_a"], 0)
        self.assertGreater(resp["requests"][str(cc.RESPONSE_REQUESTS[-1])]["pixels_n_a"], 10_000)
        self.assertGreater(resp["requests"][str(cc.RESPONSE_REQUESTS[-1])]["pixels_a_s"], 10_000)


if __name__ == "__main__":
    unittest.main()
