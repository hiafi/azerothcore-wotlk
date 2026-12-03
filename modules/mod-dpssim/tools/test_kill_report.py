#!/usr/bin/env python3
"""Tests for kill_report.py on a synthetic kill report and run log.
Run: python3 -I modules/mod-dpssim/tools/test_kill_report.py"""

import json
import os
import sys
import tempfile
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import kill_report  # noqa: E402

C = "\x1b[0m\x1b[36m"   # the console appender's colors, as a kept run log has them


def members():
    return [
        {"index": 0, "profile": "ProtWarriorTankSim", "role": "tank"},
        {"index": 1, "profile": "ProtPaladinTankSim", "role": "tank"},
        {"index": 2, "profile": "RestoShamanHealSim", "role": "healer"},
        {"index": 3, "profile": "FuryWarriorSim", "role": "dps"},
    ]


def report(outcome="kill", wipes=1, boss="kazzak", length_ms=180000, failure_log=None):
    pulls = [
        {"index": 1, "startMs": 0, "endMs": 90000, "end": "wipe", "healthPct": 50, "bossMaxHealth": 1980000,
         "heldCount": 4, "bossHealthPctAtEnd": 40.0, "bossDamage": 1188000, "raidDps": 13200.0, "deaths": 4,
         "frameDeaths": 4},
        {"index": 2, "startMs": 150000, "endMs": 150000 + length_ms, "end": outcome, "healthPct": 50,
         "bossMaxHealth": 1980000,
         "heldCount": 4, "bossHealthPctAtEnd": 0.0, "bossDamage": 1980000, "raidDps": 11000.0, "deaths": 1,
         "frameDeaths": 1},
    ]
    return {
        "kind": "mechanics",
        "config": {"groupSize": 4},
        "summary": {"elapsedMs": 270000},
        "members": members(),
        "kill": {
            "bossEntry": 12397, "bossKey": boss, "map": 0, "spot": {"x": -12246, "y": -2522, "z": 2, "o": 0},
            "healthPct": 50, "countFloor": 0, "maxWipes": 1, "capMs": 600000, "outcome": outcome, "error": None,
            "killTimeMs": length_ms if outcome == "kill" else None, "wipes": wipes, "oomPct": 5.0, "pulls": pulls,
            "deaths": [{"member": 3, "pull": 1, "atMs": 80000}, {"member": 0, "pull": 1, "atMs": 85000},
                       {"member": 3, "pull": 2, "atMs": 200000}],
            "healers": [{"member": 2, "oomAtMs": [70000, None], "oomMs": [20000, 0], "endPct": [0.0, 35.5],
                         "mana": [[0, 100.0], [70000, 3.0]]}],
            "intake": [{"member": 0, "taken": 500000, "fromBoss": 400000, "deaths": 1},
                       {"member": 1, "taken": 20000, "fromBoss": 0, "deaths": 0},
                       {"member": 2, "taken": 1000, "fromBoss": 0, "deaths": 0},
                       {"member": 3, "taken": 90000, "fromBoss": 0, "deaths": 2}],
            "bossHealth": [[0, 100.0]],
        },
        "failureLog": failure_log or [],
    }


def log_lines():
    return [
        f"{C}world-bosses kazzak summon at=(-12246.0, -2522.0, 2.1) patrol=0 health=50 floor=0 guid=Creature\n",
        f"{C}mod-dpssim: kill pull 1 start at 0 ms - boss 12397 (kazzak), health scale 50%\n",
        f"{C}world-bosses kazzak pull count=4 health=396000 scale=50 anchor=(-12246.0, -2522.0, 2.1)\n",
        f"{C}world-bosses kazzak mark-of-kazzak targets=1\n",
        f"{C}world-bosses kazzak mark-of-kazzak targets=1\n",
        f"{C}world-bosses kazzak death player=SimMech3 by=Lord Kazzak deaths=1\n",
        f"{C}world-bosses kazzak death player=SimMech0 by=? deaths=2\n",
        f"{C}world-bosses kazzak evade reason=wipe time=90 deaths=4 count=4\n",
        f"{C}mod-dpssim: kill pull 1 end=wipe at 90000 ms after 90000 ms - boss 40.0%\n",
        f"{C}world-bosses kazzak test health=50% max=1980000\n",
        f"{C}mod-dpssim: kill pull 2 start at 150000 ms - boss 12397 (kazzak), health scale 50%\n",
        f"{C}world-bosses kazzak mark-of-kazzak targets=1\n",
        f"{C}world-bosses kazzak mark-of-kazzak targets=1\n",
        f"{C}world-bosses kazzak twisted-reflection on=SimMech1\n",
        f"{C}world-bosses kazzak death player=SimMech3 by=Infernal deaths=1\n",
        f"{C}world-bosses kazzak kill time=180 deaths=1 count=4 clock_left=60\n",
        f"{C}mod-dpssim: kill pull 2 end=kill at 330000 ms after 180000 ms - boss 0.0%\n",
        "unrelated line\n",
    ]


class KillReportTests(unittest.TestCase):
    def test_spec_dps_matches_handoff_table(self):
        self.assertEqual([kill_report.spec_raid_dps(n) for n in (10, 20, 30, 40)], [12000, 24800, 37600, 50400])

    def test_suggested_scale(self):
        self.assertEqual(kill_report.suggest_health_pct(12400, 24800), 50)
        self.assertEqual(kill_report.suggest_health_pct(30000, 24800), 100)
        self.assertEqual(kill_report.suggest_health_pct(10, 24800), 1)
        self.assertEqual(kill_report.suggest_health_pct(0, 24800), 100)

    def test_log_split_by_pull(self):
        seg = kill_report.parse_log(log_lines())
        self.assertEqual([e[1] for e in seg["setup"]], ["summon"])
        self.assertEqual([e[1] for e in seg["between"]], ["test"])
        self.assertEqual(len(seg["pulls"][1]), 6)
        self.assertEqual(len(seg["pulls"][2]), 5)

    def test_summary_counts_and_killers(self):
        s = kill_report.summarize(report(), log_lines())
        p1, p2 = s["pulls"]
        self.assertEqual(p1["mechanics"], {"mark-of-kazzak": 2})
        self.assertEqual(p1["frameLines"], {"death": 2, "evade": 1, "pull": 1})
        self.assertEqual(p1["killers"], {"?": 1, "Lord Kazzak": 1})
        self.assertEqual(p1["endDetail"]["reason"], "wipe")
        self.assertEqual(p2["endDetail"]["clock_left"], "60")
        self.assertEqual(p2["killers"], {"Infernal": 1})
        self.assertEqual(s["mechanicTotals"], {"mark-of-kazzak": 4, "twisted-reflection": 1})
        self.assertEqual(s["specRaidDps"], 4320)
        self.assertEqual(p1["suggestedHealthPct"], 100)

    def test_acceptance_uses_the_killing_pull(self):
        # The fixture's killing pull is 180 s long and holds none of Kazzak's expected mechanics
        s = kill_report.summarize(report(), log_lines(), spec_dps=24800)
        self.assertFalse(s["acceptance"]["pass"])
        self.assertEqual(s["judgedPull"], 2)
        self.assertIn("volley (0 of 2)", s["acceptance"]["mechanicsUnmet"])
        self.assertIn("rifts (0 of 2)", s["acceptance"]["mechanicsUnmet"])
        self.assertEqual(s["pulls"][0]["suggestedHealthPct"], 53)

    def test_expect_overrides_the_default_list(self):
        s = kill_report.summarize(report(), log_lines(), expect=kill_report.parse_expect("twisted-reflection:1"))
        self.assertEqual(s["acceptance"]["mechanicsUnmet"], [])
        self.assertTrue(s["acceptance"]["pass"])
        s = kill_report.summarize(report(), log_lines(), expect=kill_report.parse_expect("shadowbolt-volley"))
        self.assertEqual(s["acceptance"]["mechanicsUnmet"], ["shadowbolt-volley (0 of 2)"])
        self.assertEqual(kill_report.parse_expect("vacuum, blast start:1"), {"vacuum": 2, "blast start": 1})

    # A one-pull kill: `length_ms` long, the boss's lines between the sim's start and end lines
    @staticmethod
    def one_pull(boss, lines, length_ms, failure_log=None, deaths=None):
        rep = report(boss=boss, length_ms=length_ms, failure_log=failure_log)
        rep["kill"]["pulls"] = [dict(rep["kill"]["pulls"][1], index=1, startMs=0, endMs=length_ms)]
        rep["kill"]["wipes"] = 0
        rep["kill"]["deaths"] = deaths or []
        log = [f"{C}mod-dpssim: kill pull 1 start at 0 ms - boss 1 ({boss}), health scale 50%\n"]
        log += [f"{C}world-bosses {boss} {line}\n" for line in lines]
        log += [f"{C}mod-dpssim: kill pull 1 end=kill at {length_ms} ms after {length_ms} ms - boss 0.0%\n"]
        return rep, log

    AZ_KILL = (
        ["pull count=20 health=1 scale=50 anchor=(0, 0, 0)", "plan first_vacuum=30s every=30s threshold=100"]
        + [f"vacuum n={n} ascendant=1.00 next=30s" for n in (1, 2, 3)]
        + ["vacuum landing moved=19"]
        + [f"answer kind={k} n={n} pct=50.0" for n, k in enumerate(("frost", "fire", "arcane", "frost"), 1)]
        + ["answer resolve kind=frost hits=0 brittle_doubled=0", "answer resolve kind=fire hits=0 brittle_doubled=0"]
        + ["storm wave count=2 placed=2 pct=10.0", "storm wave count=2 placed=2 pct=10.0",
           "storm end inside_seconds=0", "frost-breath tank=SimMech0 brittle=0 pct=40.0",
           "chill cast count=2 targets=a,b", "chill cleared player=a", "bomb cast count=2 carriers=a,b",
           "blast start n=1 tank=SimMech0 charges=0 pct=40.0", "blast kicked n=1 charges=0",
           "end vacuums=3 answers=4 backlashes=0 blasts=1/0/1 chills=2/2 bombs=2 storm_seconds=0",
           "kill time=135 deaths=0 count=20"]
    )

    def test_azuregos_bookkeeping_is_not_judged(self):
        # `end` fires once per fight and a lone `stolen-mana full` is clean play: neither fails the bar
        rep, log = self.one_pull("azuregos", self.AZ_KILL + ["stolen-mana full meter=100 threshold=100"], 135000)
        s = kill_report.summarize(rep, log)
        self.assertEqual(s["acceptance"]["mechanicsUnmet"], [])
        self.assertTrue(s["acceptance"]["pass"])
        p = s["pulls"][0]
        self.assertEqual(p["bookkeeping"], {"end": 1, "plan": 1, "stolen-mana full": 1, "vacuum landing": 1})
        self.assertEqual(p["frameLines"]["pull"], 1)
        # a 135 s kill owes no Backlash (the first is by 155.5 s at every raid size); a 200 s one does
        rows = {r["label"]: r for r in s["expectations"]}
        self.assertEqual(rows["backlash cast"]["required"], 0)
        rep, log = self.one_pull("azuregos", self.AZ_KILL, 200000)
        s = kill_report.summarize(rep, log)
        self.assertEqual(s["acceptance"]["mechanicsUnmet"], ["backlash cast (0 of 1)"])
        rep, log = self.one_pull("azuregos", self.AZ_KILL + ["backlash cast meter=100 threshold=100"], 200000)
        self.assertTrue(kill_report.summarize(rep, log)["acceptance"]["pass"])

    def test_azuregos_unfired_mechanic_fails(self):
        lines = [x for x in self.AZ_KILL if not x.startswith("storm wave")]
        rep, log = self.one_pull("azuregos", lines, 135000)
        s = kill_report.summarize(rep, log)
        self.assertEqual(s["acceptance"]["mechanicsUnmet"], ["storm wave (0 of 2)"])
        self.assertFalse(s["acceptance"]["pass"])

    def test_answer_followups_follow_the_answers(self):
        # No Fire answer, so no Living Bomb is owed; a Fire answer that another followed owes one
        lines = [x for x in self.AZ_KILL if not x.startswith("bomb cast") and "kind=fire n=2" not in x]
        rep, log = self.one_pull("azuregos", lines, 135000)
        self.assertEqual(kill_report.summarize(rep, log)["acceptance"]["mechanicsUnmet"], [])
        lines = [x for x in self.AZ_KILL if not x.startswith("bomb cast")]
        rep, log = self.one_pull("azuregos", lines, 135000)
        self.assertEqual(kill_report.summarize(rep, log)["acceptance"]["mechanicsUnmet"], ["bomb cast (0 of 1)"])

    KZ_KILL = (
        ["pull count=20 health=1 scale=50 anchor=(0, 0, 0)", "clock start left=240s"]
        + ["volley kind=beat targets=20"] * 20 + ["twisted n=4 asked=4 bearers=a", "twisted n=4 asked=4 bearers=a"]
        + ["marks wave=1 brands=2 marks=4 brand=a mark=b", "marks wave=2 brands=2 marks=4 brand=a mark=b"]
        + ["mark-burst carrier=a carrier_hit=1 others=0 bite=0"] * 2
        + ["brand-burst bearer=a inside=4 share=1 scarred=0 bite=0"] * 2
        + ["harvest wave=1 n=4 shades=4 players=4", "harvest wave=2 n=4 shades=4 players=4",
           "shade kind=harvest wave=1 from=a at=(0, 0, 0) spot=ring dist=30", "shade kind=harvest wave=2 from=a",
           "void-bolt target=a voidbound_before=0", "void-bolt target=b voidbound_before=0",
           "thunderclap near=5", "thunderclap near=5", "frenzy n=1", "frenzy n=2", "rifts n=2 placed=2 frenzy=1",
           "rifts n=2 placed=2 frenzy=2", "infernal-land at=(0, 0, 0) target=a", "infernal-land at=(1, 1, 1) target=b",
           "summary end=kill clock_left=60 bites=0", "kill time=180 deaths=0 count=20 clock_left=60"]
    )

    def test_kazzak_bookkeeping_and_failure_lines_are_not_mechanics(self):
        failures = ["clock bite=5s why=soul left=100s",
                    "soul-arrived kind=harvest walk_ms=9600 heal=95000 clock_left=99s",
                    "rift-skipped bearing=1.00", "twisted-heal bearer=a damage=1 heal=33000"]
        rep, log = self.one_pull("kazzak", self.KZ_KILL + failures, 180000)
        s = kill_report.summarize(rep, log)
        self.assertEqual(s["acceptance"]["mechanicsUnmet"], [])
        self.assertTrue(s["acceptance"]["pass"])
        p = s["pulls"][0]
        self.assertEqual(p["bookkeeping"], {"clock start": 1, "summary": 1})
        self.assertEqual(p["failureLines"], {"clock": 1, "rift-skipped": 1, "soul-arrived": 1, "twisted-heal": 1})
        md = kill_report.render_md(s)
        self.assertIn("Failure lines: pull 1: clock 1, rift-skipped 1, soul-arrived 1, twisted-heal 1", md)
        self.assertIn("Bookkeeping lines (not judged): pull 1: clock start 1, summary 1", md)
        self.assertNotIn("MISSING", md)

    def test_kazzak_unfired_mechanic_fails_and_unhandled_counts(self):
        lines = [x for x in self.KZ_KILL if not x.startswith("rifts") and not x.startswith("infernal-land")]
        lines += ["mark-burst carrier=a carrier_hit=1 others=2 bite=1", "void-bolt target=a voidbound_before=1"]
        rep, log = self.one_pull("kazzak", lines, 180000)
        s = kill_report.summarize(rep, log)
        self.assertEqual(s["acceptance"]["mechanicsUnmet"], ["rifts (0 of 2)", "infernal-land (0 of 2)"])
        self.assertEqual(s["pulls"][0]["unhandled"], {"mark-burst": 1, "void-bolt": 1})
        self.assertIn("MISSING", kill_report.render_md(s))

    def test_a_short_pull_owes_only_what_could_fire(self):
        rep, log = self.one_pull("kazzak", ["pull count=4", "volley kind=beat targets=4"] * 2, 14000)
        s = kill_report.summarize(rep, log)
        self.assertEqual({r["label"]: r["required"] for r in s["expectations"] if r["required"]}, {"volley": 1})
        self.assertTrue(s["acceptance"]["pass"])
        rep, log = self.one_pull("kazzak", ["pull count=4"], 14000)
        self.assertEqual(kill_report.summarize(rep, log)["acceptance"]["mechanicsUnmet"], ["volley (0 of 1)"])

    def test_deaths_by_mechanic(self):
        ledger = [{"atMs": 79000, "member": 3, "type": "Hit", "kind": "Zone", "tag": 14, "mechanicId": 1,
                   "damage": 5000},
                  {"atMs": 84500, "member": 0, "type": "Hit", "kind": "Soak", "tag": 51, "mechanicId": 2,
                   "damage": 9000},
                  {"atMs": 10000, "member": 3, "type": "Hit", "kind": "Zone", "tag": 12, "mechanicId": 3,
                   "damage": 1}]
        s = kill_report.summarize(report(failure_log=ledger), log_lines())
        causes = [(d["member"], d["cause"], d["source"]) for d in s["deaths"]]
        self.assertEqual(causes, [(3, "Manastorm", "ledger"), (0, "Brand of the Legion", "ledger"),
                                  (3, "Infernal (no ledger hit)", "frame")])
        self.assertEqual(s["deathsByMechanic"], {"Brand of the Legion": 1, "Infernal (no ledger hit)": 1,
                                                 "Manastorm": 1})
        self.assertIn("By mechanic: Brand of the Legion 1, Infernal (no ledger hit) 1, Manastorm 1",
                      kill_report.render_md(s))

    def test_sublabels(self):
        self.assertEqual(kill_report.line_label("blast", "start n=2 tank=x"), "blast start")
        self.assertEqual(kill_report.line_label("blast", "charges_expired charges=3"), "blast charges_expired")
        self.assertEqual(kill_report.line_label("plan", "first_vacuum=30s every=30s"), "plan")
        self.assertEqual(kill_report.line_label("vacuum", "n=1 ascendant=1.00"), "vacuum")
        self.assertEqual(kill_report.line_label("clock-zero", "time=240s bites=3"), "clock-zero")
        self.assertEqual(kill_report.line_label("stolen-mana", "full meter=100 threshold=100"), "stolen-mana full")

    def test_no_kill_fails(self):
        s = kill_report.summarize(report(outcome="cap"), log_lines())
        self.assertFalse(s["acceptance"]["killed"])
        self.assertFalse(s["acceptance"]["pass"])
        s = kill_report.summarize(report(wipes=2), log_lines())
        self.assertFalse(s["acceptance"]["wipesOk"])

    def test_healers_tanks_deaths(self):
        s = kill_report.summarize(report(), log_lines())
        self.assertEqual(s["healers"][0]["oomAtMs"], [70000, None])
        self.assertEqual([t["member"] for t in s["tanks"]], [0, 1])
        self.assertEqual(s["tanks"][0]["fromBoss"], 400000)
        self.assertEqual(s["nonTankDeaths"], 2)
        self.assertEqual(s["deaths"][0]["label"], "3 dps FuryWarriorSim")

    def test_markdown_and_files(self):
        with tempfile.TemporaryDirectory() as d:
            rp = os.path.join(d, "X.mech-kill-kazzak-h50.g4.20261202-000000.report.json")
            lp = os.path.join(d, "run.log")
            with open(rp, "w") as f:
                json.dump(report(), f)
            with open(lp, "w") as f:
                f.writelines(log_lines())
            self.assertEqual(kill_report.main([rp, "--log", lp]), 0)
            prefix = rp[: -len(".report.json")] + ".kill"
            with open(prefix + ".md") as f:
                md = f.read()
            self.assertIn("| mark-of-kazzak | 2 | 2 | 4 |", md)
            self.assertIn("Outcome: **kill**", md)
            self.assertIn("never", md)
            with open(prefix + ".json") as f:
                data = json.load(f)
            self.assertEqual(data["killTimeMs"], 180000)

    def test_not_a_kill_report(self):
        with self.assertRaises(ValueError):
            kill_report.summarize({"members": []}, [])


if __name__ == "__main__":
    unittest.main()
