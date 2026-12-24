#!/usr/bin/env python3
"""Tests for mechanics_sweep.py's index rules (Stratholme SWEEP-1 D1-D3: each drill's own pass bar, a program longer
than the fight, a program started on a stale game clock) on synthetic aggregate reports.
Run: python3 -I modules/mod-dpssim/tools/test_mechanics_sweep.py
The bar table is checked against mod-boss-mechanics' src/MechanicDrill.h when that source is found
(BOSS_MECHANICS_SRC, else modules/mod-boss-mechanics/src next to this module); the check is skipped otherwise."""

import json
import os
import re
import sys
import tempfile
import unittest
from pathlib import Path

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import mechanics_sweep as ms  # noqa: E402

REFERENCES = ["ProtWarriorTankSim", "RestoShamanHealSim", "ArmsWarriorSim", "FireMageSim"]


def spread(values, with_sum=True):
    out = {"mean": sum(values) / len(values), "min": min(values), "max": max(values), "perIteration": values}
    if with_sum:
        out["sum"] = sum(values)
    return out


def member(index, profile, under_test, failures=None):
    total = sum(n for by_key in (failures or {}).values() for n in by_key.values())
    return {"index": index, "profile": profile, "role": "dps", "underTest": under_test,
            "failureTotal": spread([total]), "failures": failures or {}, "hits": spread([total]),
            "dps": spread([1000.0], False), "movingMs": spread([0.0], False), "strategyInstalledAll": True,
            "deaths": 0, "stats": {}}


class SweepIndexTests(unittest.TestCase):
    def setUp(self):
        self.dir = tempfile.TemporaryDirectory()
        self.addCleanup(self.dir.cleanup)
        self.count = 0

    def report(self, programs, actor_failures=None, ref_failures=None, group=None, config=None, summary=None):
        """A run (manifest row) whose report is an aggregate with the member under test at index 4."""
        members = [member(i, p, False, (ref_failures or {}).get(p)) for i, p in enumerate(REFERENCES)]
        members.append(member(4, "FuryWarriorSim", True, actor_failures))
        cfg = {"durationMs": 120000, "programs": ms.split_programs(programs)}
        cfg.update(config or {})
        data = {"kind": "mechanics", "config": cfg, "summary": summary or {}, "members": members,
                "groupFailures": group or {}, "aggregate": {"iterations": 5}}
        self.count += 1
        path = Path(self.dir.name) / f"r{self.count}.report.json"
        path.write_text(json.dumps(data))
        return {"class": "Warrior", "spec": f"Fury{self.count}", "profile": f"FuryWarriorSim{self.count}",
                "kind": "mech", "exitCode": 0, "report": str(path)}

    def entry(self, programs, **kw):
        bar = ms.program_bar(programs)
        return ms.spec_entry(self.report(programs, **kw), None, bar)

    @staticmethod
    def bar_problems(entry):
        return [p for p in entry["problems"] if p not in ("no base run", "no baseline: no DPS/HPS loss")]

    # ---- D1: each drill's own bar ----
    def test_reported_tag_is_not_a_problem(self):
        e = self.entry("stratholme-drops:4", actor_failures={"Hit": {"Zone/1": 7}})
        self.assertEqual(self.bar_problems(e), [])
        self.assertEqual(e["reportedHits"], {"Zone/1": 7})

    def test_gated_tag_over_the_bar_is_a_problem(self):
        e = self.entry("stratholme-drops:4", actor_failures={"Hit": {"Zone/2": 2}})
        self.assertEqual(self.bar_problems(e), ["bar: Zone/2 x2 (bar 1)"])

    def test_gated_tag_at_the_bar_passes(self):
        e = self.entry("stratholme-followups:3", actor_failures={"Hit": {"Zone/8": 1}})
        self.assertEqual(self.bar_problems(e), [])
        self.assertEqual(e["gatedHits"], {"Zone/8": 1})

    def test_tag_the_drill_does_not_use_is_a_problem(self):
        e = self.entry("stratholme-drops:4", actor_failures={"Hit": {"Zone/7": 1}})
        self.assertEqual(len(self.bar_problems(e)), 1)
        self.assertIn("not a tag of stratholme-drops", self.bar_problems(e)[0])

    def test_cross_spec_rule(self):
        bar = ms.program_bar("stratholme-followups:3")
        entries = [ms.spec_entry(self.report("stratholme-followups:3", actor_failures={"Hit": {"Zone/8": 1}}), None,
                                 bar) for _ in range(4)]
        problems = ms.cross_spec_problems(bar, entries)
        self.assertEqual(len(problems), 1)
        self.assertTrue(problems[0].startswith("Zone/8 hits the member under test on 4 specs (bar 3)"))
        self.assertEqual(ms.cross_spec_problems(bar, entries[:3]), [])

    def test_sfk_hunt_references_and_group(self):
        e = self.entry("sfk-hunt:4", actor_failures={"Hit": {"Zone/1": 1, "Zone/5": 6}},
                       ref_failures={"ArmsWarriorSim": {"Hit": {"Zone/1": 3}}, "FireMageSim": {"Hit": {"Zone/5": 6}}},
                       group={"MissedSoak": {"Soak/2": 3}})
        self.assertEqual(self.bar_problems(e), ["reference ArmsWarriorSim bar: Zone/1 x3 (bar 1)",
                                                "group bar: Soak/2 x3 (bar 2)"])
        self.assertEqual(e["reportedHits"], {"Zone/5": 6})
        ok = self.entry("sfk-hunt:4", actor_failures={"Hit": {"Zone/5": 6}}, group={"MissedSoak": {"Soak/2": 2}})
        self.assertEqual(self.bar_problems(ok), [])

    def test_sfk_hunt_landing_is_gated_at_zero(self):
        e = self.entry("sfk-hunt:4", actor_failures={"Hit": {"Zone/3": 1}})
        self.assertEqual(self.bar_problems(e), ["bar: Zone/3 x1 (bar 0)"])

    def test_program_without_a_bar_keeps_the_legacy_rule(self):
        self.assertIsNone(ms.program_bar("smite,fenrus,ras;cookie,barrage:15"))
        self.assertIsNone(ms.program_bar(None))
        self.assertIsNone(ms.program_bar("sfk-hunt:4,barrage:30"))
        e = self.entry("smite", actor_failures={"Hit": {"Frontal/1": 2}})
        self.assertEqual(self.bar_problems(e), ["2 failure(s) of the member under test"])

    def test_several_drills_take_the_strictest_bar(self):
        bar = ms.program_bar("deadmines-followups;sfk-hunt:4")
        self.assertEqual(bar["gated"][5], 1)       # deadmines gates its aftershocks, sfk only reports tag 5
        self.assertEqual(bar["gated"][3], 0)       # sfk's landing beats deadmines' third dash
        self.assertNotIn(5, bar["reported"])
        self.assertIn(4, bar["reported"])         # both report tag 4 (Shockwave, the ringer in the landing)
        self.assertEqual(bar["cross_specs"], 3)

    def test_brd_shapes_leash_and_ward(self):
        # the leashes post OffSpot failures under Zone/<tag>; the ward's Stack misses are reported
        e = self.entry("blackrock-depths-shapes:2", actor_failures={"OffSpot": {"Zone/2": 2, "Zone/3": 1},
                                                                    "MissedStack": {"Stack/11": 3}})
        self.assertEqual(self.bar_problems(e), ["bar: Zone/2 x2 (bar 1)"])
        self.assertEqual(e["reportedHits"], {"Stack/11": 3})
        self.assertEqual(ms.program_length_ms("blackrock-depths-shapes:2"), (120000, [("blackrock-depths-shapes", 0)]))
        self.assertEqual(ms.program_warnings("blackrock-depths-shapes:2", 120000), [])

    def test_brd_shapes_2_beam_loner_and_crossfire(self):
        # wave 2: the beam's MissedSoak is a group failure, the loner's MissedStack the member's, Livewire reported
        e = self.entry("blackrock-depths-shapes-2:2",
                       actor_failures={"MissedStack": {"Stack/22": 2}, "Hit": {"Zone/23": 4, "Zone/26": 1}},
                       group={"MissedSoak": {"Soak/21": 3}})
        self.assertEqual(self.bar_problems(e), ["bar: Stack/22 x2 (bar 1)", "group bar: Soak/21 x3 (bar 2)"])
        self.assertEqual(e["reportedHits"], {"Zone/23": 4})
        ok = self.entry("blackrock-depths-shapes-2", actor_failures={"Hit": {"Zone/25": 1, "Zone/24": 2}},
                        group={"MissedSoak": {"Soak/21": 2}})
        self.assertEqual(self.bar_problems(ok), [])
        self.assertEqual(ms.program_length_ms("blackrock-depths-shapes-2:2"),
                         (120000, [("blackrock-depths-shapes-2", 0)]))
        self.assertEqual(ms.program_warnings("blackrock-depths-shapes-2:2", 120000), [])
        # one drill per sweep: the two Blackrock Depths drills never share a tag
        one, two = ms.DRILL_BARS["blackrock-depths-shapes"], ms.DRILL_BARS["blackrock-depths-shapes-2"]
        tags = [set(b["gated"]) | b["reported"] | set(b["group"]) for b in (one, two)]
        self.assertEqual(tags[0] & tags[1], set())

    def test_scarlet_shapes_tank_rows_and_torment(self):
        # Scarlet Monastery WP-G1: the tank-only tags bar the reference tank too; the Torment's short passes are a
        # group failure; the scent's landing is reported
        e = self.entry("scarlet-monastery-shapes:3",
                       actor_failures={"Hit": {"Zone/4": 2, "Zone/3": 4, "Gaze/9": 1, "Zone/12": 3}},
                       ref_failures={"ProtWarriorTankSim": {"OffSpot": {"Zone/2": 2}, "Hit": {"Zone/6": 1}},
                                     "ArmsWarriorSim": {"Hit": {"Zone/5": 1, "Zone/8": 4}},
                                     "FireMageSim": {"Hit": {"Zone/4": 3}}},
                       group={"MissedSoak": {"Soak/1": 6}}, config={"durationMs": 180000})
        self.assertEqual(self.bar_problems(e), ["bar: Zone/4 x2 (bar 1)",
                                                "reference ProtWarriorTankSim bar: Zone/2 x2 (bar 1)",
                                                "reference FireMageSim bar: Zone/4 x3 (bar 1)",
                                                "group bar: Soak/1 x6 (bar 5)"])
        self.assertEqual(e["reportedHits"], {"Zone/3": 4, "Zone/12": 3})
        ok = self.entry("scarlet-monastery-shapes", actor_failures={"Hit": {"Zone/7": 1, "Zone/10": 1, "Zone/13": 1}},
                        ref_failures={"ProtWarriorTankSim": {"OffSpot": {"Zone/2": 1}, "Hit": {"Zone/6": 1}},
                                      "ArmsWarriorSim": {"Hit": {"Zone/13": 1}}},
                        group={"MissedSoak": {"Soak/1": 5}}, config={"durationMs": 180000})
        self.assertEqual(self.bar_problems(ok), [])
        # the Flame Spike's pillar on a reference member twice is a problem (a random carrier: the group's signal)
        two = self.entry("scarlet-monastery-shapes:3", ref_failures={"ArmsWarriorSim": {"Hit": {"Zone/13": 2}}},
                         config={"durationMs": 180000})
        self.assertEqual(self.bar_problems(two), ["reference ArmsWarriorSim bar: Zone/13 x2 (bar 1)"])
        self.assertEqual(ms.program_length_ms("scarlet-monastery-shapes:3"),
                         (180000, [("scarlet-monastery-shapes", 0)]))
        self.assertEqual(ms.program_length_ms("scarlet-monastery-shapes"),
                         (180000, [("scarlet-monastery-shapes", 0)]))
        self.assertEqual(ms.program_warnings("scarlet-monastery-shapes:3", 180000), [])
        # a 120 s fight would cut Thalnos's cycle: the launch warns
        self.assertEqual(len(ms.program_warnings("scarlet-monastery-shapes:3", 120000)), 1)
        # every tag the reference bar names is also gated for the member under test
        bar = ms.DRILL_BARS["scarlet-monastery-shapes"]
        self.assertTrue(set(bar["references"]) <= set(bar["gated"]))

    def test_scarlet_shapes_2_three_cycles_and_flame(self):
        # Scarlet Monastery WP-G2: three 60 s cycles (180 s); the Vigil Flame's unshared flares are a group failure
        # (at most 2); the tank-only and random-carrier tags bar the reference members; the Blade spread is reported
        e = self.entry("scarlet-monastery-shapes-2:3",
                       actor_failures={"Hit": {"Zone/39": 2, "Spread/32": 9, "Zone/36": 1}},
                       ref_failures={"ProtWarriorTankSim": {"OffSpot": {"Zone/23": 3, "Zone/31": 1},
                                                            "Hit": {"Zone/25": 2}},
                                     "RestoShamanHealSim": {"Hit": {"Zone/30": 2, "Zone/37": 4}},
                                     "ArmsWarriorSim": {"Hit": {"Zone/26": 1}}},
                       group={"MissedSoak": {"Soak/29": 3}},
                       config={"durationMs": 180000})
        self.assertEqual(self.bar_problems(e), ["bar: Zone/39 x2 (bar 1)",
                                                "reference ProtWarriorTankSim bar: Zone/23 x3 (bar 1), Zone/25 x2 "
                                                "(bar 1)",
                                                "reference RestoShamanHealSim bar: Zone/30 x2 (bar 1)",
                                                "group bar: Soak/29 x3 (bar 2)"])
        self.assertEqual(e["reportedHits"], {"Spread/32": 9})
        ok = self.entry("scarlet-monastery-shapes-2:3",
                        actor_failures={"Hit": {"Zone/22": 1, "Zone/40": 1}, "OffSpot": {"Spot/21": 1}},
                        ref_failures={"ProtWarriorTankSim": {"OffSpot": {"Zone/23": 1}}},
                        group={"MissedSoak": {"Soak/29": 2}}, config={"durationMs": 180000})
        self.assertEqual(self.bar_problems(ok), [])
        self.assertEqual(ms.program_length_ms("scarlet-monastery-shapes-2:3"),
                         (180000, [("scarlet-monastery-shapes-2", 0)]))
        self.assertEqual(ms.program_length_ms("scarlet-monastery-shapes-2"),
                         (180000, [("scarlet-monastery-shapes-2", 0)]))
        self.assertEqual(ms.program_warnings("scarlet-monastery-shapes-2:3", 180000), [])
        # a 120 s fight would cut the Herod cycle: the launch warns
        self.assertEqual(len(ms.program_warnings("scarlet-monastery-shapes-2:3", 120000)), 1)
        bar = ms.DRILL_BARS["scarlet-monastery-shapes-2"]
        self.assertTrue(set(bar["references"]) <= set(bar["gated"]))
        # wave 1 and wave 2 tags never meet (one sweep per drill; a ';' rotation would still be unambiguous)
        wave1 = ms.DRILL_BARS["scarlet-monastery-shapes"]
        tags1 = set(wave1["gated"]) | wave1["reported"] | set(wave1["group"])
        tags2 = set(bar["gated"]) | bar["reported"] | set(bar["group"])
        self.assertEqual(tags1 & tags2, set())

    # ---- D2: a program longer than the fight ----
    def test_ragefire_shapes_bars_and_groups(self):
        # Ragefire Chasm WP-G1: the pools take every member (reference bars), three group tags, the chase circles, the
        # kicked school's bar and the hard mode bursts reported, three 60 s cycles
        e = self.entry("ragefire-chasm-shapes:3",
                       actor_failures={"Hit": {"Zone/1": 6, "Zone/2": 2, "Zone/11": 2, "Hide/12": 1, "Hide/13": 1,
                                               "Zone/17": 4, "Zone/19": 3, "Spread/6": 1}},
                       ref_failures={"ProtWarriorTankSim": {"Hit": {"Zone/10": 2, "Zone/8": 5}},
                                     "FireMageSim": {"Hit": {"Zone/11": 3, "Zone/5": 1}}},
                       group={"MissedSoak": {"Soak/7": 2, "Soak/14": 2, "Soak/15": 15, "Soak/16": 1,
                                             "Soak/20": 2, "Soak/21": 2}},
                       config={"durationMs": 180000})
        self.assertEqual(self.bar_problems(e), ["bar: Hide/12 x1 (bar 0), Hide/13 x1 (bar 0), Zone/2 x2 (bar 1)",
                                                "reference ProtWarriorTankSim bar: Zone/10 x2 (bar 1)",
                                                "reference FireMageSim bar: Zone/11 x3 (bar 2)",
                                                "group bar: Soak/16 x1 (bar 0), Soak/20 x2 (bar 1), Soak/7 x2 (bar 1)"])
        self.assertEqual(e["reportedHits"], {"Zone/1": 6, "Zone/17": 4, "Zone/19": 3})
        self.assertEqual(ms.program_length_ms("ragefire-chasm-shapes"), (180000, [("ragefire-chasm-shapes", 0)]))
        self.assertEqual(ms.program_warnings("ragefire-chasm-shapes:3", 180000), [])
        self.assertEqual(len(ms.program_warnings("ragefire-chasm-shapes:3", 120000)), 1)
        bar = ms.DRILL_BARS["ragefire-chasm-shapes"]
        self.assertTrue(set(bar["references"]) <= set(bar["gated"]))
        self.assertFalse(set(bar["group"]) & (set(bar["gated"]) | bar["reported"]))

    def test_zul_farrak_shapes_bars_and_groups(self):
        # Zul'Farrak WP-G1: 13 rows over five 60 s cycles (300 s), the hard mode's rows reported (§7 #58 A), three
        # group tags, every gated tag barred on the reference members too
        e = self.entry("zul-farrak-shapes:5",
                       actor_failures={"Hit": {"Zone/1": 2, "Zone/31": 9, "Zone/38": 4, "Zone/24": 1},
                                       "OffSpot": {"Zone/12": 3, "Zone/37": 5, "Zone/34": 1}},
                       ref_failures={"ProtWarriorTankSim": {"Hit": {"Zone/3": 2}},
                                     "FireMageSim": {"OffSpot": {"Zone/23": 3}}},
                       group={"MissedSoak": {"Soak/9": 6, "Soak/10": 1, "Soak/11": 12, "Soak/20": 3,
                                             "Soak/40": 4}},
                       config={"durationMs": 300000})
        self.assertEqual(self.bar_problems(e), ["bar: Zone/1 x2 (bar 1), Zone/12 x3 (bar 2)",
                                                "reference ProtWarriorTankSim bar: Zone/3 x2 (bar 1)",
                                                "reference FireMageSim bar: Zone/23 x3 (bar 2)",
                                                "group bar: Soak/20 x3 (bar 2), Soak/9 x6 (bar 5)"])
        self.assertEqual(e["reportedHits"], {"Zone/31": 9, "Zone/37": 5, "Zone/38": 4})
        self.assertEqual(ms.program_length_ms("zul-farrak-shapes"), (300000, [("zul-farrak-shapes", 0)]))
        self.assertEqual(ms.program_warnings("zul-farrak-shapes:5", 300000), [])
        self.assertEqual(len(ms.program_warnings("zul-farrak-shapes:5", 180000)), 1)
        bar = ms.DRILL_BARS["zul-farrak-shapes"]
        self.assertEqual(set(bar["references"]), set(bar["gated"]))
        self.assertFalse(set(bar["group"]) & (set(bar["gated"]) | bar["reported"]))
        self.assertFalse(set(bar["gated"]) & bar["reported"])
        self.assertEqual(set(bar["gated"]) | bar["reported"] | set(bar["group"]), set(range(1, 41)))

    def test_gnomeregan_shapes_bars_and_groups(self):
        # Gnomeregan WP-G1: 10 rows over six 60 s cycles (360 s), the hard mode's load reported (§3.9), six group
        # tags, every gated tag barred on the reference members too
        e = self.entry("gnomeregan-shapes:6",
                       actor_failures={"Hit": {"Zone/3": 2, "Zone/52": 2, "Zone/80": 6, "Zone/51": 9},
                                       "OffSpot": {"Zone/21": 3, "Zone/47": 4}},
                       ref_failures={"ProtWarriorTankSim": {"OffSpot": {"Zone/21": 3}},
                                     "FireMageSim": {"Hit": {"Zone/62": 1}}},
                       group={"MissedSoak": {"Soak/10": 3, "Soak/12": 1, "Soak/71": 2, "Soak/77": 1}},
                       config={"durationMs": 360000})
        self.assertEqual(self.bar_problems(e), ["bar: Zone/21 x3 (bar 2), Zone/3 x2 (bar 1)",
                                                "reference ProtWarriorTankSim bar: Zone/21 x3 (bar 2)",
                                                "group bar: Soak/10 x3 (bar 2), Soak/12 x1 (bar 0)"])
        self.assertEqual(e["reportedHits"], {"Zone/47": 4, "Zone/51": 9, "Zone/80": 6})
        self.assertEqual(ms.program_length_ms("gnomeregan-shapes"), (360000, [("gnomeregan-shapes", 0)]))
        self.assertEqual(ms.program_warnings("gnomeregan-shapes:6", 360000), [])
        self.assertEqual(len(ms.program_warnings("gnomeregan-shapes:6", 300000)), 1)
        bar = ms.DRILL_BARS["gnomeregan-shapes"]
        self.assertEqual(set(bar["references"]), set(bar["gated"]))
        self.assertFalse(set(bar["group"]) & (set(bar["gated"]) | bar["reported"]))
        self.assertFalse(set(bar["gated"]) & bar["reported"])
        # the hard mode's load (tags 80+) is reported, never gated
        self.assertEqual({t for t in set(bar["gated"]) | set(bar["group"]) if t >= 80}, set())
        # F-1f: the live fights post Chain Bolt, the discharges and Spotted as RunOut/<tag> where the drill posts
        # Spread/<tag> and Zone/<tag>; the bar reads the tag alone, so either kind is judged the same
        live_bar = ms.program_bar("gnomeregan-shapes:6")
        for live, drill in (("RunOut/52", "Zone/52"), ("RunOut/44", "Spread/44"), ("RunOut/54", "Zone/54")):
            self.assertEqual(ms.key_tag(live), ms.key_tag(drill))
            fails_live = ms.judge_against_bar(live_bar, {"Hit": {live: 3}})[0]
            fails_drill = ms.judge_against_bar(live_bar, {"Hit": {drill: 3}})[0]
            self.assertEqual([f.split(" ", 1)[1] for f in fails_live], [f.split(" ", 1)[1] for f in fails_drill])
            self.assertEqual(len(fails_live), 1)

    def test_uldaman_shapes_bars_and_groups(self):
        # Uldaman WP-G1 / WP-G2: rows 1-11 over nine 60 s cycles (540 s), seven group tags, every gated tag barred on
        # the reference members too, the hard mode's load reported
        e = self.entry("uldaman-shapes:9",
                       actor_failures={"Hit": {"Zone/4": 3, "Zone/22": 2, "Zone/23": 7, "Spread/1": 1,
                                               "Hide/71": 3, "Zone/120": 5, "Zone/123": 2},
                                       "OffSpot": {"Zone/20": 3, "Zone/45": 1, "Zone/91": 2}},
                       ref_failures={"ProtWarriorTankSim": {"OffSpot": {"Zone/20": 3}},
                                     "FireMageSim": {"Hit": {"Zone/29": 1}}},
                       group={"MissedSoak": {"Soak/5": 2, "Soak/6": 1, "Soak/40": 2, "Soak/80": 1, "Soak/121": 4}},
                       config={"durationMs": 540000})
        self.assertEqual(self.bar_problems(e), ["bar: Hide/71 x3 (bar 2), Zone/20 x3 (bar 2), Zone/4 x3 (bar 2)",
                                                "reference ProtWarriorTankSim bar: Zone/20 x3 (bar 2)",
                                                "group bar: Soak/5 x2 (bar 1)"])
        self.assertEqual(e["reportedHits"], {"Zone/23": 7, "Zone/120": 5, "Zone/123": 2})
        self.assertEqual(ms.program_length_ms("uldaman-shapes"), (540000, [("uldaman-shapes", 0)]))
        self.assertEqual(ms.program_warnings("uldaman-shapes:9", 540000), [])
        self.assertEqual(len(ms.program_warnings("uldaman-shapes:9", 180000)), 1)
        bar = ms.DRILL_BARS["uldaman-shapes"]
        self.assertEqual(set(bar["references"]), set(bar["gated"]))
        self.assertFalse(set(bar["group"]) & (set(bar["gated"]) | bar["reported"]))
        self.assertFalse(set(bar["gated"]) & bar["reported"])
        # each boss's block (Revelosh 1-19, the Lost Dwarves 20-39, Ironaya 40-59, the Sentinel 60-69, the Ancient
        # Stone Keeper 70-79, Galgann 80-89, Grimlok 90-99, the Stone Keepers 100-109, Archaedas 110-119) is gated by
        # at least one tag; the hard mode's (120-139) is reported only
        for lo, hi in ((1, 20), (20, 40), (40, 60), (60, 70), (70, 80), (80, 90), (90, 100), (100, 110), (110, 120)):
            self.assertTrue({t for t in bar["gated"] if lo <= t < hi})
        self.assertFalse({t for t in set(bar["gated"]) | set(bar["group"]) if t >= 120})
        # a live RunOut/<tag> (Wrath of Light, the Guard as a RegistryHit) is judged like the drill's kind
        live_bar = ms.program_bar("uldaman-shapes:9")
        for live, drill in (("RunOut/44", "Spread/44"), ("RunOut/22", "Zone/22")):
            fails_live = ms.judge_against_bar(live_bar, {"Hit": {live: 3}})[0]
            fails_drill = ms.judge_against_bar(live_bar, {"Hit": {drill: 3}})[0]
            self.assertEqual([f.split(" ", 1)[1] for f in fails_live], [f.split(" ", 1)[1] for f in fails_drill])
            self.assertEqual(len(fails_live), 1)

    ULDAMAN_LOGIC = Path(HERE).parent.parent / "mod-dungeon-bosses" / "src" / "Uldaman"

    @unittest.skipUnless((ULDAMAN_LOGIC / "StoneKeepersLogic.h").is_file(), "mod-dungeon-bosses Uldaman not found")
    def test_uldaman_live_tags_have_bars(self):
        # Uldaman F-2d (LESSONS A.3 #4, R-2-FW m-3 / m-4): every registry tag a second-half boss Logic header declares
        # (the Sentinel's 60 to the hard mode's 123) is judged by the uldaman-shapes bar (gated, reported or group),
        # so a live clear's hit is never unjudged; only the no-damage park tags and D8's reserved 107 are not.
        bar = ms.DRILL_BARS["uldaman-shapes"]
        known = set(bar["gated"]) | bar["reported"] | set(bar["group"])
        live = set()
        for header in sorted(self.ULDAMAN_LOGIC.glob("*Logic.h")):
            live |= {int(t) for t in re.findall(r"^\s+TAG_\w+\s*=\s*(\d+),", header.read_text(), re.M)}
        unjudged = {t for t in live if t >= 60} - known
        self.assertEqual(unjudged, {76, 87, 107})
        # the Stone Keepers' pedestal tags by power, gated like the awake Keeper's
        for tag in (104, 105, 106):
            self.assertEqual(bar["gated"][tag], 1)
            self.assertEqual(bar["references"][tag], 1)
        self.assertEqual(bar["group"][82], 1)

    def test_world_bosses_shapes_bars_and_groups(self):
        # T1 world bosses WP-G1: rows 1-4, 6 and 7 over four 60 s cycles (240 s) at 20 bots, the Arcane Blast and the
        # Brand as group failures, every gated tag barred on the reference members too, the Vacuum's ring reported
        e = self.entry("world-bosses-shapes:4",
                       actor_failures={"Hit": {"Zone/14": 3, "Zone/12": 1, "Stack/10": 4, "Zone/53": 2},
                                       "MissedStack": {"Stack/10": 2}},
                       ref_failures={"RestoShamanHealSim": {"Hit": {"Zone/53": 3}}},
                       group={"MissedSoak": {"Soak/16": 3, "Soak/51": 2}},
                       config={"durationMs": 240000})
        self.assertEqual(self.bar_problems(e), ["bar: Zone/14 x3 (bar 2)",
                                                "reference RestoShamanHealSim bar: Zone/53 x3 (bar 2)",
                                                "group bar: Soak/16 x3 (bar 2)"])
        self.assertEqual(e["reportedHits"], {"Stack/10": 6})
        self.assertEqual(ms.program_length_ms("world-bosses-shapes"), (240000, [("world-bosses-shapes", 0)]))
        self.assertEqual(ms.program_warnings("world-bosses-shapes:4", 240000), [])
        self.assertEqual(len(ms.program_warnings("world-bosses-shapes:4", 120000)), 1)
        self.assertEqual(ms.program_length_ms("world-bosses-shapes-10"), (120000, [("world-bosses-shapes-10", 0)]))
        for name in ("world-bosses-shapes", "world-bosses-shapes-10"):
            bar = ms.DRILL_BARS[name]
            self.assertEqual(set(bar["references"]), set(bar["gated"]))
            self.assertEqual(bar["references"], bar["gated"])
            self.assertFalse(set(bar["group"]) & (set(bar["gated"]) | bar["reported"]))
            self.assertFalse(set(bar["gated"]) & bar["reported"])
            # Azuregos's block (10-49) and Kazzak's (50-89) each gated
            for lo, hi in ((10, 50), (50, 90)):
                self.assertTrue({t for t in bar["gated"] if lo <= t < hi})
        # the 10-bot pass judges the 20-bot drill's tags, one key space
        g20, g10 = ms.DRILL_BARS["world-bosses-shapes"], ms.DRILL_BARS["world-bosses-shapes-10"]
        self.assertLessEqual(set(g10["gated"]) | g10["reported"] | set(g10["group"]),
                             set(g20["gated"]) | g20["reported"] | set(g20["group"]))
        # a live RunOut/<tag> (the Bomb, the Mark) and the drill's are judged alike
        live_bar = ms.program_bar("world-bosses-shapes:4")
        for live, drill in (("RunOut/50", "Zone/50"), ("Frontal/11", "Zone/11")):
            fails_live = ms.judge_against_bar(live_bar, {"Hit": {live: 3}})[0]
            fails_drill = ms.judge_against_bar(live_bar, {"Hit": {drill: 3}})[0]
            self.assertEqual([f.split(" ", 1)[1] for f in fails_live], [f.split(" ", 1)[1] for f in fails_drill])
            self.assertEqual(len(fails_live), 1)

    def test_world_bosses_group_sizes(self):
        # Each world bosses drill fixes its counts to one raid size: a sweep at another size is a launch warning and
        # a sweep problem; drills without `groups` run at any size.
        g20 = ms.program_bar("world-bosses-shapes:4")
        g10 = ms.program_bar("world-bosses-shapes-10:2")
        self.assertEqual(g20["groups"], {20})
        self.assertEqual(g10["groups"], {10})
        self.assertEqual(ms.group_problems(g20, 20), [])
        self.assertEqual(ms.group_problems(g10, 10), [])
        self.assertEqual(len(ms.group_problems(g20, 10)), 1)
        self.assertIn("--group 20", ms.group_problems(g20, 5)[0])
        self.assertEqual(len(ms.group_problems(g10, 20)), 1)
        self.assertIsNone(ms.program_bar("uldaman-shapes:9")["groups"])
        self.assertEqual(ms.group_problems(ms.program_bar("uldaman-shapes:9"), 20), [])
        self.assertEqual(ms.group_problems(None, 20), [])
        # both together have no size in common
        both = ms.program_bar("world-bosses-shapes;world-bosses-shapes-10")
        self.assertEqual(both["groups"], set())
        self.assertIn("none in common", ms.group_problems(both, 20)[0])
        # the index lists it as a sweep problem and keeps the sizes in the bar
        out = Path(self.dir.name)
        manifest = {"sweep": "t", "settings": {"programs": "world-bosses-shapes:4", "group": 10, "duration": 240},
                    "runs": [self.report("world-bosses-shapes:4", config={"durationMs": 240000})]}
        manifest["runs"][0].update({"class": "Warrior", "spec": "Fury", "profile": "FuryWarriorSim"})
        json_path, _ = ms.write_index(manifest, out)
        index = json.loads(json_path.read_text())
        self.assertEqual(index["bar"]["groups"], [20])
        self.assertTrue(any("--group 10" in p for p in index["sweepProblems"]))

    WORLD_BOSSES_LOGIC = Path(HERE).parent.parent / "mod-dungeon-bosses" / "src" / "WorldBosses"

    @unittest.skipUnless(WORLD_BOSSES_LOGIC.is_dir(), "mod-dungeon-bosses WorldBosses not found")
    def test_world_bosses_live_tags_have_bars(self):
        # T1 world bosses U10 (LESSONS; Uldaman F-2d): every registry tag the boss Logic headers declare, as a number
        # (`TAG_<NAME> = <n>,`) or by the shared table's name (`Drill::kWbTag<Name>`, mod-boss-mechanics
        # src/WorldBossesDrillTags.h), is judged by the world-bosses-shapes bar (gated, reported or group), so a live
        # kill's hit is never unjudged.
        bar = ms.DRILL_BARS["world-bosses-shapes"]
        known = set(bar["gated"]) | bar["reported"] | set(bar["group"])
        tags_header = boss_mechanics_src() / "WorldBossesDrillTags.h"
        if not tags_header.is_file():
            self.skipTest("mod-boss-mechanics src (BOSS_MECHANICS_SRC) has no WorldBossesDrillTags.h")
        names = {n: int(v) for n, v in re.findall(r"constexpr std::uint32_t (kWbTag\w+) = (\d+);",
                                                  tags_header.read_text())}
        live = set()
        for header in sorted(self.WORLD_BOSSES_LOGIC.glob("*Logic.h")):
            text = header.read_text()
            live |= {int(t) for t in re.findall(r"^\s+TAG_\w+\s*=\s*(\d+),", text, re.M)}
            for name in re.findall(r"\b(kWbTag\w+)\b", text):
                self.assertIn(name, names, f"{header.name}: {name} is not in WorldBossesDrillTags.h")
                live.add(names[name])
        self.assertEqual(live - known, set())

    def test_zul_gurub_shapes_bars_and_groups(self):
        # Zul'Gurub WP-G1: rows 1-4 and 12 over four 60 s cycles (240 s) at 20 bots, the hunt's sweep and Ravage as
        # group failures, every gated tag barred on the reference members too, the live tags no row posts reported
        e = self.entry("zul-gurub-shapes:4",
                       actor_failures={"Hit": {"Zone/214": 3, "Zone/267": 2, "Zone/233": 4},
                                       "Acted": {"Quiet/211": 2, "Quiet/314": 1}},
                       ref_failures={"RestoShamanHealSim": {"Acted": {"Quiet/211": 2}}},
                       group={"NotFound": {"Search/291": 2}},
                       config={"durationMs": 240000})
        self.assertEqual(self.bar_problems(e), ["bar: Quiet/211 x2 (bar 1), Zone/214 x3 (bar 2)",
                                                "reference RestoShamanHealSim bar: Quiet/211 x2 (bar 1)",
                                                "group bar: Search/291 x2 (bar 1)"])
        self.assertEqual(e["reportedHits"], {"Zone/233": 4})
        self.assertEqual(ms.program_length_ms("zul-gurub-shapes"), (240000, [("zul-gurub-shapes", 0)]))
        self.assertEqual(ms.program_warnings("zul-gurub-shapes:4", 240000), [])
        self.assertEqual(len(ms.program_warnings("zul-gurub-shapes:4", 120000)), 1)
        self.assertEqual(ms.program_length_ms("zul-gurub-shapes-10"), (240000, [("zul-gurub-shapes-10", 0)]))
        g20, g10 = ms.DRILL_BARS["zul-gurub-shapes"], ms.DRILL_BARS["zul-gurub-shapes-10"]
        for bar in (g20, g10):
            self.assertEqual(bar["references"], bar["gated"])
            self.assertFalse(set(bar["group"]) & (set(bar["gated"]) | bar["reported"]))
            self.assertFalse(set(bar["gated"]) & bar["reported"])
            # every tag inside the Zul'Gurub block (200-449), above the world bosses' and the dungeons'
            self.assertTrue(all(200 <= t <= 449 for t in set(bar["gated"]) | bar["reported"] | set(bar["group"])))
        # the 10-bot pass judges a subset of the 20-bot drill's tags (no baseline), the same reported set
        self.assertLessEqual(set(g10["gated"]), set(g20["gated"]))
        self.assertEqual(set(g20["gated"]) - set(g10["gated"]), {200, 201})
        self.assertEqual(g10["reported"], g20["reported"])
        self.assertEqual(g10["group"], g20["group"])
        # each drill at its own size only; the program drill at either
        self.assertEqual(ms.program_bar("zul-gurub-shapes:4")["groups"], {20})
        self.assertEqual(ms.program_bar("zul-gurub-shapes-10:4")["groups"], {10})
        self.assertEqual(len(ms.group_problems(ms.program_bar("zul-gurub-shapes:4"), 10)), 1)
        self.assertEqual(ms.group_problems(ms.program_bar("zul-gurub-together"), 20), [])
        self.assertEqual(ms.group_problems(ms.program_bar("zul-gurub-together"), 10), [])
        # a live RunOut/<tag> (Caustic Fire, a reported live tag) and a live Quiet/<tag> are judged like the drill's
        live_bar = ms.program_bar("zul-gurub-shapes:4")
        for live, drill in (("Quiet/211", "Zone/211"), ("RunOut/207", "Zone/207")):
            fails_live = ms.judge_against_bar(live_bar, {"Hit": {live: 3}})[0]
            fails_drill = ms.judge_against_bar(live_bar, {"Hit": {drill: 3}})[0]
            self.assertEqual([f.split(" ", 1)[1] for f in fails_live], [f.split(" ", 1)[1] for f in fails_drill])
            self.assertEqual(len(fails_live), 1)

    def test_zul_gurub_together_bar(self):
        # Zul'Gurub WP-G1 row 8: the program drill's watcher posts group failures only (Zone/202 a held add hit,
        # Zone/430 the three died more than 10 s apart)
        e = self.entry("zul-gurub-together:3", group={"Hit": {"Zone/202": 3, "Zone/430": 1}},
                       config={"durationMs": 132000})
        self.assertEqual(self.bar_problems(e), ["group bar: Zone/202 x3 (bar 2)"])
        self.assertEqual(ms.program_length_ms("zul-gurub-together:3"), (132000, [("zul-gurub-together", 0)]))
        bar = ms.DRILL_BARS["zul-gurub-together"]
        self.assertEqual(set(bar["group"]), {202, 430})
        self.assertFalse(bar["gated"] or bar["reported"] or bar["references"])

    def test_zul_gurub_shapes_2_bars_and_groups(self):
        # Zul'Gurub WP-G2: rows 5, 11, 13, 14 and 15 over three 60 s cycles (180 s) at 20 bots and at 10, every
        # gated tag barred on the reference members too, the pool ledger's two failure kinds under one key
        e = self.entry("zul-gurub-shapes-2:3",
                       actor_failures={"MissedStack": {"Pools/396": 2, "Stack/355": 1},
                                       "Hit": {"Pools/396": 1, "Zone/431": 1},
                                       "OffSpot": {"Zone/433": 3, "Spot/323": 2},
                                       "Acted": {"Zone/432": 1}},
                       ref_failures={"RestoShamanHealSim": {"OffSpot": {"Zone/433": 2}}},
                       config={"durationMs": 180000})
        self.assertEqual(self.bar_problems(e), ["bar: Pools/396 x3 (bar 2), Spot/323 x2 (bar 1), "
                                                "Zone/433 x3 (bar 2)"])
        self.assertEqual(ms.program_length_ms("zul-gurub-shapes-2"), (180000, [("zul-gurub-shapes-2", 0)]))
        self.assertEqual(ms.program_warnings("zul-gurub-shapes-2:3", 180000), [])
        self.assertEqual(len(ms.program_warnings("zul-gurub-shapes-2:3", 120000)), 1)
        self.assertEqual(ms.program_length_ms("zul-gurub-shapes-2-10"), (180000, [("zul-gurub-shapes-2-10", 0)]))
        g20, g10 = ms.DRILL_BARS["zul-gurub-shapes-2"], ms.DRILL_BARS["zul-gurub-shapes-2-10"]
        self.assertEqual(g20["gated"], g10["gated"])
        for bar in (g20, g10):
            self.assertEqual(bar["references"], bar["gated"])
            self.assertTrue(all(200 <= t <= 449 for t in bar["gated"]))
        self.assertEqual(ms.program_bar("zul-gurub-shapes-2:3")["groups"], {20})
        self.assertEqual(ms.program_bar("zul-gurub-shapes-2-10:3")["groups"], {10})
        self.assertEqual(len(ms.group_problems(ms.program_bar("zul-gurub-shapes-2:3"), 10)), 1)
        # the live tags G2 gates are the boss WPs' own (judged as reported in zul-gurub-shapes, gated here)
        self.assertLessEqual({323, 355, 396}, ms.DRILL_BARS["zul-gurub-shapes"]["reported"])

    def test_zul_gurub_wave_2_program_drills(self):
        # Zul'Gurub WP-G2 rows 6 and 7: the kill spots' verdicts are group failures (Pools/396), the pass's carrier
        # spots per spec run (Spot/371, Spot/375); both at either size
        e = self.entry("zul-gurub-killspot:3", group={"OffSpot": {"Pools/396": 2}}, config={"durationMs": 120000})
        self.assertEqual(self.bar_problems(e), ["group bar: Pools/396 x2 (bar 1)"])
        self.assertEqual(ms.program_length_ms("zul-gurub-killspot:3"), (120000, [("zul-gurub-killspot", 0)]))
        e = self.entry("zul-gurub-pass:3", actor_failures={"OffSpot": {"Spot/371": 2, "Spot/375": 1}},
                       config={"durationMs": 132000})
        self.assertEqual(self.bar_problems(e), ["bar: Spot/371 x2 (bar 1)"])
        self.assertEqual(ms.program_length_ms("zul-gurub-pass:3"), (132000, [("zul-gurub-pass", 0)]))
        for name in ("zul-gurub-killspot", "zul-gurub-pass"):
            self.assertIn(name, ms.PROGRAM_DRILL_BARS)
            self.assertEqual(ms.group_problems(ms.program_bar(name), 20), [])
            self.assertEqual(ms.group_problems(ms.program_bar(name), 10), [])
        self.assertEqual(set(ms.DRILL_BARS["zul-gurub-killspot"]["group"]), {396})
        self.assertEqual(ms.DRILL_BARS["zul-gurub-pass"]["references"], ms.DRILL_BARS["zul-gurub-pass"]["gated"])

    ZUL_GURUB_LOGIC = Path(HERE).parent.parent / "mod-dungeon-bosses" / "src" / "ZulGurub"

    @unittest.skipUnless(ZUL_GURUB_LOGIC.is_dir(), "mod-dungeon-bosses ZulGurub not found")
    def test_zul_gurub_live_tags_have_bars(self):
        # Zul'Gurub WP-G1 (LESSONS Z18, the T1 world bosses' U10 and Uldaman's F-2d): every registry tag a Zul'Gurub
        # Logic header declares (`TAG_<NAME> = <n>` in an enum or a constant, `kTag<Name> = <n>;`, or a name of the
        # shared table, `kZgTag<Name>`, mod-boss-mechanics src/ZulGurubDrillTags.h) is in that table and judged by
        # the zul-gurub-shapes bar (gated, reported or group), so a live kill's hit is never unjudged. A boss WP that
        # adds a tag adds it to the table and to the bars in the same change (D5 Arlokk's slot).
        bar = ms.DRILL_BARS["zul-gurub-shapes"]
        known = set(bar["gated"]) | bar["reported"] | set(bar["group"])
        tags_header = boss_mechanics_src() / "ZulGurubDrillTags.h"
        if not tags_header.is_file():
            self.skipTest("mod-boss-mechanics src (BOSS_MECHANICS_SRC) has no ZulGurubDrillTags.h")
        names = {n: int(v) for n, v in re.findall(r"constexpr std::uint32_t (kZgTag\w+) = (\d+);",
                                                  tags_header.read_text())}
        table = set(names.values())
        live = set()
        for header in sorted(self.ZUL_GURUB_LOGIC.glob("*Logic.h")):
            text = header.read_text()
            found = {int(t) for t in re.findall(r"\b(?:TAG_\w+|kTag\w+)\s*=\s*(\d+)\s*[,;]", text)}
            for name in set(re.findall(r"\b(kZgTag\w+)\b", text)) - {"kZgTags"}:    # kZgTags: the table itself
                self.assertIn(name, names, f"{header.name}: {name} is not in ZulGurubDrillTags.h")
                found.add(names[name])
            self.assertEqual(found - table, set(), f"{header.name}: tags missing from ZulGurubDrillTags.h")
            live |= found
        self.assertEqual(live - known, set())

    def test_stockade_shapes_bars(self):
        # Stormwind Stockade WP-G1: rows 1-7 over seven 60 s cycles (420 s), one boss a cycle; the casts, crawls and
        # catches as group failures, every gated tag barred on the reference members too, the 4 yd chain reported;
        # the program drills (rows 4 and 8) at 64 s, row 8 reported only
        e = self.entry("stockade-shapes:7",
                       actor_failures={"Hit": {"Zone/450": 2, "Zone/463": 2, "Zone/459": 3},
                                       "MissedStack": {"Stack/456": 3}},
                       ref_failures={"RestoShamanHealSim": {"Hit": {"Zone/470": 3}}},
                       group={"MissedSoak": {"Soak/460": 4, "Soak/453": 2}},
                       config={"durationMs": 420000})
        self.assertEqual(self.bar_problems(e), ["bar: Stack/456 x3 (bar 2), Zone/450 x2 (bar 1)",
                                                "reference RestoShamanHealSim bar: Zone/470 x3 (bar 2)",
                                                "group bar: Soak/460 x4 (bar 3)"])
        self.assertEqual(e["reportedHits"], {"Zone/459": 3})
        self.assertEqual(ms.program_length_ms("stockade-shapes"), (420000, [("stockade-shapes", 0)]))
        self.assertEqual(ms.program_warnings("stockade-shapes:7", 420000), [])
        self.assertEqual(len(ms.program_warnings("stockade-shapes:7", 120000)), 1)
        bar = ms.DRILL_BARS["stockade-shapes"]
        self.assertEqual(bar["references"], bar["gated"])
        self.assertFalse(set(bar["group"]) & (set(bar["gated"]) | bar["reported"]))
        self.assertFalse(set(bar["gated"]) & bar["reported"])
        # R-1-B m-5: Kam's keg blast (Zone/479) is reported, never a bar
        self.assertIn(479, bar["reported"])
        k = self.entry("stockade-shapes:7", actor_failures={"Hit": {"Zone/479": 9}}, config={"durationMs": 420000})
        self.assertEqual(self.bar_problems(k), [])
        self.assertEqual(k["reportedHits"], {"Zone/479": 9})
        # one block, above Zul'Gurub's 200-449
        for name in ("stockade-shapes", "stockade-risen", "stockade-duels"):
            b = ms.DRILL_BARS[name]
            self.assertTrue(all(450 <= t <= 479 for t in set(b["gated"]) | b["reported"] | set(b["group"])), name)
        for name in ("stockade-risen", "stockade-duels"):
            self.assertIn(name, ms.PROGRAM_DRILL_BARS)
            self.assertEqual(ms.program_length_ms(name + ":1"), (64000, [(name, 0)]))
            self.assertFalse(ms.DRILL_BARS[name]["gated"] or ms.DRILL_BARS[name]["group"])
        self.assertEqual(self.bar_problems(self.entry("stockade-duels:1", actor_failures={"MissedStack":
                                                      {"Stack/474": 9}}, config={"durationMs": 64000})), [])

    def test_comma_program_length_and_late_entries(self):
        length, starts = ms.program_length_ms("deadmines-followups,sfk-hunt,scholomance-shapes")
        self.assertEqual(length, 248000)
        self.assertEqual(starts, [("deadmines-followups", 0), ("sfk-hunt", 64000), ("scholomance-shapes", 128000)])
        self.assertEqual(ms.late_entries("deadmines-followups,sfk-hunt,scholomance-shapes", 120000),
                         ["scholomance-shapes at 128 s"])
        self.assertIsNone(ms.program_length_ms("smite,sfk-hunt"))

    def test_launch_warning(self):
        warnings = ms.program_warnings("deadmines-followups,sfk-hunt,scholomance-shapes", 120000)
        self.assertEqual(len(warnings), 1)
        self.assertIn("scholomance-shapes at 128 s never runs", warnings[0])
        self.assertIn("';'", warnings[0])
        self.assertEqual(ms.program_warnings("deadmines-followups;sfk-hunt:4;scholomance-shapes:3", 120000), [])
        self.assertEqual(ms.program_warnings("sfk-hunt:4", 120000), [])
        self.assertEqual(ms.program_warnings("deadmines-followups;sfk-hunt:4;scholomance-shapes:3", 120000, 6), [])
        uneven = ms.program_warnings("deadmines-followups;sfk-hunt:4;scholomance-shapes:3", 120000, 5)
        self.assertEqual(len(uneven), 1)
        self.assertIn("3 ';' programs over 5 iterations", uneven[0])

    def test_index_flags_a_program_longer_than_the_fight(self):
        e = self.entry("deadmines-followups,sfk-hunt", config={"programLengthsMs": [124000],
                                                                "programLateEntries": []})
        self.assertIn("program longer than the fight (124 s of 120 s): its last entry is cut short", e["problems"])
        # one entry longer than the fight is a choice (alexei, 156 s), not a problem
        e = self.entry("alexei", config={"programLengthsMs": [156000], "programLateEntries": []})
        self.assertFalse(any(p.startswith("program longer") for p in e["problems"]))
        e = self.entry("sfk-hunt:4", config={"programLengthsMs": [250000],
                                             "programLateEntries": ["sfk-hunt at 125 s"]})
        self.assertIn("program longer than the fight (250 s of 120 s): never runs sfk-hunt at 125 s", e["problems"])
        # a report from before the sim wrote the lengths: this table's estimate
        e = self.entry("deadmines-followups,sfk-hunt,scholomance-shapes")
        self.assertIn("program longer than the fight (248 s of 120 s): never runs scholomance-shapes at 128 s",
                      e["problems"])
        e = self.entry("sfk-hunt:4", config={"programLengthsMs": [120000], "programLateEntries": []})
        self.assertFalse(any(p.startswith("program longer") for p in e["problems"]))

    # ---- D3: the program started on a stale game clock ----
    def test_start_lag(self):
        e = self.entry("sfk-hunt:4", summary={"programStartLagMs": spread([0, -44500, 0, 0, 0], False)})
        self.assertIn("program start lag up to -44500 ms (stale game clock: its later entries run early)",
                      e["problems"])
        e = self.entry("sfk-hunt:4", summary={"programStartLagMs": spread([0, 0, 0, 0, 0], False)})
        self.assertFalse(any(p.startswith("program start lag") for p in e["problems"]))

    # ---- the index files ----
    def test_write_index(self):
        manifest = {"sweep": "t", "settings": {"programs": "stratholme-drops:4", "group": 5}, "runs": [
            self.report("stratholme-drops:4", actor_failures={"Hit": {"Zone/1": 7}}),
            self.report("stratholme-drops:4", actor_failures={"Hit": {"Zone/2": 2}}),
        ]}
        json_path, md_path = ms.write_index(manifest, Path(self.dir.name))
        index = json.loads(json_path.read_text())
        self.assertEqual(index["specsWithProblems"], 2)    # both lack a baseline; only one breaks the bar
        self.assertEqual(sum(1 for e in index["entries"] if e["barFailures"]), 1)
        self.assertEqual(index["bar"]["reported"], [1])
        self.assertIn("Bar (stratholme-drops", md_path.read_text())


def self_text():
    """mod-boss-mechanics src/MechanicDrill.h (the Defs a descriptor program drill names)."""
    return (boss_mechanics_src() / "MechanicDrill.h").read_text()


def boss_mechanics_src():
    env = os.environ.get("BOSS_MECHANICS_SRC")
    if env:
        return Path(env)
    return Path(HERE).parents[1] / "mod-boss-mechanics" / "src"


@unittest.skipUnless((boss_mechanics_src() / "MechanicDrill.h").is_file(), "mod-boss-mechanics source not found")
class BarTableMatchesTheModule(unittest.TestCase):
    """DRILL_BARS mirrors MechanicDrill.h: the bar arrays, every tag a drill's steps use, and the cycle lengths."""

    @classmethod
    def setUpClass(cls):
        cls.text = (boss_mechanics_src() / "MechanicDrill.h").read_text()

    def array(self, name):
        m = re.search(r"constexpr std::uint32_t " + name + r"\[\] = \{([^}]*)\}", self.text)
        self.assertIsNotNone(m, name)
        return {int(v) for v in m.group(1).split(",")}

    def blocks(self):
        starts = list(re.finditer(r'\{ "([a-z0-9-]+)",\s*((?:"[^"]*"\s*)+),\s*(\d+),', self.text))
        for i, m in enumerate(starts):
            end = starts[i + 1].start() if i + 1 < len(starts) else len(self.text)
            yield m.group(1), int(m.group(3)), self.text[m.start():end]

    def test_bar_arrays(self):
        for drill, array in (("deadmines-followups", "kFollowupTags"), ("scholomance-shapes", "kScholoBarTags"),
                             ("stratholme-followups", "kStratBarTags"), ("stratholme-drops", "kDropBarTags"),
                             ("blackrock-spire-followups", "kBrsBarTags"), ("rolling-fronts", "kFrontBarTags"),
                             ("blackrock-depths-shapes", "kBrdBarTags"),
                             ("blackrock-depths-shapes-2", "kBrd2BarTags"),
                             ("scarlet-monastery-shapes", "kSmBarTags"),
                             ("scarlet-monastery-shapes-2", "kSm2BarTags"),
                             ("ragefire-chasm-shapes", "kRfcBarTags"),
                             ("zul-farrak-shapes", "kZfBarTags"),
                             ("gnomeregan-shapes", "kGnBarTags"),
                             ("uldaman-shapes", "kUlBarTags"),
                             ("world-bosses-shapes", "kWbBarTags"),
                             ("world-bosses-shapes-10", "kWb10BarTags"),
                             ("zul-gurub-shapes", "kZgBarTags"),
                             ("zul-gurub-shapes-10", "kZg10BarTags"),
                             ("zul-gurub-shapes-2", "kZg2BarTags"),
                             ("zul-gurub-shapes-2-10", "kZg2g10BarTags"),
                             ("zul-gurub-pass", "kZgPassBarTags"),
                             ("stockade-shapes", "kStkBarTags"),
                             ("dire-maul-east-shapes", "kDmeBarTags"),
                             ("dire-maul-west-shapes", "kDmwBarTags"),
                             ("dire-maul-north-shapes", "kDmnBarTags"),
                             ("wailing-caverns-shapes", "kWcBarTags"),
                             ("razorfen-kraul-shapes", "kRfkBarTags"),
                             ("blackfathom-deeps-shapes", "kBfdBarTags"),
                             ("razorfen-downs-shapes", "kRfdBarTags"),
                             ("maraudon-shapes", "kMaraBarTags"),
                             ("sunken-temple-shapes", "kSunkBarTags")):
            self.assertEqual(set(ms.DRILL_BARS[drill]["gated"]), self.array(array), drill)
        self.assertEqual(set(ms.DRILL_BARS["blackrock-depths-shapes-2"]["group"]), self.array("kBrd2GroupTags"))
        self.assertEqual(set(ms.DRILL_BARS["scarlet-monastery-shapes"]["group"]), self.array("kSmGroupTags"))
        self.assertEqual(set(ms.DRILL_BARS["scarlet-monastery-shapes"]["references"]),
                         self.array("kSmReferenceTags"))
        self.assertEqual(set(ms.DRILL_BARS["scarlet-monastery-shapes-2"]["group"]), self.array("kSm2GroupTags"))
        self.assertEqual(set(ms.DRILL_BARS["scarlet-monastery-shapes-2"]["references"]),
                         self.array("kSm2ReferenceTags"))
        self.assertEqual(set(ms.DRILL_BARS["ragefire-chasm-shapes"]["group"]), self.array("kRfcGroupTags"))
        self.assertEqual(set(ms.DRILL_BARS["ragefire-chasm-shapes"]["references"]), self.array("kRfcReferenceTags"))
        self.assertEqual(set(ms.DRILL_BARS["zul-farrak-shapes"]["group"]), self.array("kZfGroupTags"))
        self.assertEqual(set(ms.DRILL_BARS["zul-farrak-shapes"]["references"]), self.array("kZfReferenceTags"))
        self.assertEqual(ms.DRILL_BARS["zul-farrak-shapes"]["reported"], self.array("kZfReportedTags"))
        self.assertEqual(set(ms.DRILL_BARS["gnomeregan-shapes"]["group"]), self.array("kGnGroupTags"))
        self.assertEqual(set(ms.DRILL_BARS["gnomeregan-shapes"]["references"]), self.array("kGnReferenceTags"))
        self.assertEqual(ms.DRILL_BARS["gnomeregan-shapes"]["reported"], self.array("kGnReportedTags"))
        self.assertEqual(set(ms.DRILL_BARS["uldaman-shapes"]["group"]), self.array("kUlGroupTags"))
        self.assertEqual(set(ms.DRILL_BARS["uldaman-shapes"]["references"]), self.array("kUlReferenceTags"))
        self.assertEqual(ms.DRILL_BARS["uldaman-shapes"]["reported"], self.array("kUlReportedTags"))
        for drill, prefix in (("world-bosses-shapes", "kWb"), ("world-bosses-shapes-10", "kWb10"),
                              ("zul-gurub-shapes", "kZg"), ("zul-gurub-shapes-10", "kZg10")):
            self.assertEqual(set(ms.DRILL_BARS[drill]["group"]), self.array(prefix + "GroupTags"), drill)
            self.assertEqual(set(ms.DRILL_BARS[drill]["references"]), self.array(prefix + "ReferenceTags"), drill)
            self.assertEqual(ms.DRILL_BARS[drill]["reported"], self.array(prefix + "ReportedTags"), drill)
        # Zul'Gurub WP-G2: the wave 2 drills (no group or reported tags) and the program drills' arrays
        self.assertEqual(set(ms.DRILL_BARS["zul-gurub-shapes-2"]["references"]), self.array("kZg2ReferenceTags"))
        self.assertEqual(set(ms.DRILL_BARS["zul-gurub-shapes-2-10"]["references"]),
                         self.array("kZg2g10ReferenceTags"))
        self.assertEqual(set(ms.DRILL_BARS["zul-gurub-killspot"]["group"]), self.array("kZgKillSpotGroupTags"))
        # Stormwind Stockade WP-G1: the shapes drill's arrays and the duels program drill's reported tags
        stk = ms.DRILL_BARS["stockade-shapes"]
        self.assertEqual(set(stk["group"]), self.array("kStkGroupTags"))
        self.assertEqual(set(stk["references"]), self.array("kStkReferenceTags"))
        self.assertEqual(stk["reported"], self.array("kStkReportedTags"))
        self.assertEqual(ms.DRILL_BARS["stockade-duels"]["reported"], self.array("kStkDuelsReportedTags"))
        # Dire Maul WP G1-E, G1-W, G1-N: the three section shapes drills' arrays (MechanicDrill.h kDme*, kDmw*, kDmn*)
        # Wailing Caverns WP G1-A: the phased bot's arrays (MechanicDrill.h kWc*) the same way.
        # Razorfen Kraul WP G1: the shapes drill's arrays (MechanicDrill.h kRfk*) the same way.
        # Blackfathom Deeps G1: the shapes drill's arrays (MechanicDrill.h kBfd*) the same way.
        # Razorfen Downs G1: the shapes drill's arrays (MechanicDrill.h kRfd*) the same way.
        # Maraudon G1: the shapes drill's arrays (MechanicDrill.h kMara*) the same way.
        # Sunken Temple G1: the shapes drill's arrays (MechanicDrill.h kSunk*) the same way.
        for drill, prefix in (("dire-maul-east-shapes", "kDme"), ("dire-maul-west-shapes", "kDmw"),
                              ("dire-maul-north-shapes", "kDmn"), ("wailing-caverns-shapes", "kWc"),
                              ("razorfen-kraul-shapes", "kRfk"), ("blackfathom-deeps-shapes", "kBfd"),
                              ("razorfen-downs-shapes", "kRfd"), ("maraudon-shapes", "kMara"),
                              ("sunken-temple-shapes", "kSunk")):
            bars = ms.DRILL_BARS[drill]
            self.assertEqual(set(bars["references"]), self.array(prefix + "ReferenceTags"), drill)
            self.assertEqual(set(bars["group"]), self.array(prefix + "GroupTags"), drill)
            self.assertEqual(bars["reported"], self.array(prefix + "ReportedTags"), drill)
        # Molten Core G0: three Defs (one a plan) and five program drills (MechanicDrill.h kMcore*)
        for drill, gated, reported, group in (
                ("molten-core-flight-rule", "kMcoreRuleBarTags", "kMcoreFlightReportedTags", None),
                ("molten-core-flight-spots", "kMcoreSpotsBarTags", "kMcoreFlightReportedTags", None),
                ("molten-core-flight-none", None, "kMcoreNoneReportedTags", None),
                ("molten-core-kite-a", None, "kMcoreKiteReportedTags", "kMcoreKiteAGroupTags"),
                ("molten-core-kite-b", None, "kMcoreKiteReportedTags", "kMcoreKiteBGroupTags"),
                ("molten-core-pack", "kMcorePackBarTags", None, "kMcorePackGroupTags"),
                ("molten-core-brands", "kMcoreBrandBarTags", "kMcoreBrandReportedTags", "kMcoreBrandGroupTags")):
            bars = ms.DRILL_BARS[drill]
            self.assertEqual(set(bars["gated"]), self.array(gated) if gated else set(), drill)
            self.assertEqual(set(bars["references"]), set(bars["gated"]), drill)
            self.assertEqual(bars["reported"], self.array(reported) if reported else set(), drill)
            self.assertEqual(set(bars["group"]), self.array(group) if group else set(), drill)
            self.assertEqual(bars["groups"], {20}, drill)
        # Molten Core F-1: the trash pulls, at both raid sizes
        pulls = ms.DRILL_BARS["molten-core-pulls"]
        self.assertIn("molten-core-pulls", ms.PROGRAM_DRILL_BARS)
        self.assertEqual(set(pulls["group"]), self.array("kMcorePullsGroupTags"))
        self.assertEqual((pulls["gated"], pulls["reported"], pulls["groups"]), ({}, set(), {20, 40}))
        # Molten Core G1: six program drills, one a boss
        for drill, name in (("shazzrah", "Shaz"), ("geddon", "Ged"), ("ragnaros", "Rag"), ("golemagg", "Gol"),
                            ("majordomo", "Maj"), ("gehennas", "Geh")):
            bars = ms.DRILL_BARS["molten-core-" + drill]
            self.assertIn("molten-core-" + drill, ms.PROGRAM_DRILL_BARS)
            gated = set() if name == "Maj" else self.array(f"kMcore{name}BarTags")
            self.assertEqual(set(bars["gated"]), gated, drill)
            self.assertEqual(set(bars["references"]), gated, drill)
            self.assertEqual(bars["reported"], self.array(f"kMcore{name}ReportedTags"), drill)
            self.assertEqual(set(bars["group"]), self.array(f"kMcore{name}GroupTags"), drill)
            self.assertEqual(bars["groups"], {20}, drill)
        uncured = ms.DRILL_BARS["molten-core-brands-uncured"]
        self.assertEqual(set(uncured["group"]), self.array("kMcoreUncuredGroupTags"))
        self.assertEqual(uncured["reported"],
                         self.array("kMcoreBrandBarTags") | self.array("kMcoreBrandReportedTags"))

    def test_every_tag_and_cycle(self):
        seen = set()
        for name, cycle_ms, block in self.blocks():
            if name not in ms.DRILL_BARS:
                continue
            seen.add(name)
            bar = ms.DRILL_BARS[name]
            self.assertEqual(bar["cycle_ms"], cycle_ms, name)
            ends = re.findall(r"\}(?:,\s*(\d+))?\s*\},", block)
            self.assertTrue(ends, name)
            self.assertEqual(bar["default_cycles"], int(ends[-1] or 3), name)
            used = {int(t) for t in re.findall(r"\btag=(\d+)", block)}
            if "bell=" in block:    # BellLandingTag, BellRingerTag: the bell tag + 1 and + 2
                used |= {t + d for t in used for d in (1, 2) if re.search(r"bell=[^\n]*tag=" + str(t) + r"\b", block)}
            # a mound's eruption counts under its tag + 1 (MoundEruptTag)
            used |= {int(t) + 1 for t in re.findall(r"\bmound [^;]*?\btag=(\d+)", block)}
            known = set(bar["gated"]) | bar["reported"] | set(bar["group"])
            self.assertEqual(used - known, set(), name)
        self.assertEqual(seen, set(ms.DRILL_BARS) - ms.PROGRAM_DRILL_BARS)

    def test_program_drill_bars(self):
        # Zul'Gurub WP-G1: a DRILL_BARS entry for a descriptor program drill (MechanicDescriptorDrills.h) names a
        # program drill there, its length is its waits plus the program gap, and its group tags are the watcher's
        # (ZulGurubDrillTags.h kZgTagTogether, kZgTagTogetherSpread)
        drills = (boss_mechanics_src() / "MechanicDescriptorDrills.h").read_text()
        tags = (boss_mechanics_src() / "ZulGurubDrillTags.h").read_text()
        names = {n: int(v) for n, v in re.findall(r"constexpr std::uint32_t (kZgTag\w+) = (\d+);", tags)}
        for name in ms.PROGRAM_DRILL_BARS:
            m = re.search(r'\{ "' + re.escape(name) + r'",\s*(?:"[^"]*"\s*)+,\s*((?:"[^"]*"\s*)+),\s*false \}',
                          drills)
            self.assertIsNotNone(m, name)
            program = "".join(re.findall(r'"([^"]*)"', m.group(1)))
            waits = sum(int(w) for w in re.findall(r"\bwait:(\d+)", program))
            # Zul'Gurub WP-G2: a MechanicDrill.h Def named in the program (`<name>:<n>`) takes n of its cycles
            for drill, n in re.findall(r"(?:^|,)([a-z0-9-]+):(\d+)(?=,|$)", program):
                if drill in ("wait", "cast", "add", "debuff", "buff", "swap", "hold", "describe"):
                    continue    # the descriptor entries (`wait:<s>` counted above)
                block = re.search(r'\{ "' + re.escape(drill) + r'",\s*(?:"[^"]*"\s*)+,\s*(\d+),', self_text())
                self.assertIsNotNone(block, f"{name}: {drill} is not a MechanicDrill.h Def")
                waits += int(block.group(1)) * int(n) // 1000
            bar = ms.DRILL_BARS[name]
            self.assertEqual(bar["cycle_ms"], waits * 1000 + ms.PROGRAM_GAP_MS, name)
        self.assertEqual(set(ms.DRILL_BARS["zul-gurub-together"]["group"]),
                         {names["kZgTagTogether"], names["kZgTagTogetherSpread"]})


if __name__ == "__main__":
    unittest.main()
