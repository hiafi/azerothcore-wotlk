#!/usr/bin/env python3
"""The mechanics sim's kill mode summary (SIM-K, T1 world bosses HANDOFF section 3.12).

A kill run (run-sim.sh with KILLSIM_BOSS) writes one mechanics report with a "kill" block (src/SimReport.h) and keeps
its run log. This tool joins the two:

  - per pull: start, end and how it ended, length, boss health and raid DPS, deaths (and who killed whom, from the
    frame's "world-bosses <key> death player= by=" lines), the frame's kill / evade details (Kazzak's clock_left=);
  - every boss log line counted per pull ("world-bosses <key> <mechanic> ..." between the sim's "kill pull N start"
    and "kill pull N end" lines; the sim logs the start line before the pull, so the frame's pull / count lines and
    the boss's plan / clock start land inside it), the frame's own lines (summon, pull, count, death, lockout, evade,
    kill, test) apart from the boss's mechanic lines; a mechanic line is named by its mechanic and, when the detail
    opens with a bare word, that word ("blast start", "chill cleared", "clock start");
  - the acceptance bar (HANDOFF section 7 #16 A): each boss has a default list of expected mechanics (EXPECT, from the
    W1 and W2 SIM-K contract tables) with the time of its first firing and its period; the killing pull must hold
    every one the pull was long enough to fire (twice when it ran a period longer, else once). Answer-dependent
    follow-ups (Frost Breath tank hit, Chill, Bomb, Blast) are expected only after a non-final answer of their kind.
    Once-per-fight bookkeeping lines (plan, end, summary, clock start, stolen-mana full) and failure lines (what
    the mechanics are judged against: clock bites, soul arrivals, twisted-heal, skipped rifts, refused casts ...) are
    listed apart and never judged as mechanics. --expect replaces the default list;
  - the deaths by mechanic (HANDOFF section 3.12): each death joined to the ledger hit that preceded it (the report's
    failureLog, by tag), else to the frame's "death ... by=" unit;
  - healer mana: end percent, the first OOM time (under the report's oomPct) and the time spent OOM, per pull;
  - tanks: intake (all sources, the boss's own), deaths;
  - calibration (HANDOFF section 7 #14 A): the suggested test health scale = round(100 x measured raid DPS / the spec's
    raid DPS), the spec's from the group size (section 3.6: 1,280 x players - 800, so 20 -> 24,800).

Usage:
  kill_report.py <report.json> --log <run.log> [--out <prefix>] [--spec-dps N] [--expect vacuum,blast start:1,...]
writes <prefix>.json and <prefix>.md (default prefix: the report path without ".report.json" plus ".kill") and prints
the markdown. Tests: python3 -I modules/mod-dpssim/tools/test_kill_report.py
"""

from __future__ import annotations

import argparse
import json
import re
import sys
from pathlib import Path

ANSI = re.compile(r"\x1b\[[0-9;]*m")
PULL_START = re.compile(r"mod-dpssim: kill pull (\d+) start at (\d+) ms")
PULL_END = re.compile(r"mod-dpssim: kill pull (\d+) end=([a-z]+) at (\d+) ms")
# DungeonKit::LogMechanic("world-bosses", "<boss>", "<mechanic>", detail)
BOSS_LINE = re.compile(r"\bworld-bosses ([a-z]+) ([A-Za-z0-9_.-]+)(?: (.*))?$")
KEY_VALUE = re.compile(r"([A-Za-z_]+)=(\([^)]*\)|\S+)")
# The framework's own lines (WS0 section 0), counted apart from the boss's mechanics
FRAME_LINES = {"summon", "pull", "count", "death", "lockout", "evade", "kill", "test"}
MEMBER_NAME = re.compile(r"^SimMech(\d+)$")
# The frame's death detail: "player=<name> by=<killer, may hold spaces, or ?> deaths=<n>"
DEATH_DETAIL = re.compile(r"player=(\S+) by=(.*?) deaths=(\d+)\s*$")
# A mechanic must fire at least this often in the kill (HANDOFF section 7 #16 A)
MIN_FIRINGS = 2
# A log line lands this long after the mechanic's scheduled time (bars, landings, the sim's step)
FIRING_SLACK_MS = 5000
ROLE_ORDER = {"tank": 0, "healer": 1, "dps": 2}
# A detail's bare first word names a sub-line ("blast start n=2" is "blast start"; "plan first_vacuum=30s" is "plan")
SUBLINE = re.compile(r"^([a-z_]+)(?:\s|$)")


class Expect:
    """One expected mechanic: its line label, the pull time of its first firing and its period (None = once), or the
    answer kind that triggers it, a minimum group size, and `first_per_threshold` (Backlash: the first firing is that
    many ms per point of the plan line's threshold)."""

    def __init__(self, label: str, first_ms: int = 0, period_ms: int | None = None, after_kind: str | None = None,
                 min_players: int = 0, first_per_threshold: int = 0):
        self.label = label
        self.first_ms = first_ms
        self.period_ms = period_ms
        self.after_kind = after_kind
        self.min_players = min_players
        self.first_per_threshold = first_per_threshold


# The default expected mechanics per boss, from the SIM-K contract tables (W1 report section 5, W2 report section 5):
# first firing and period are the built timings, so a pull that ended before a mechanic could fire is not failed for it
EXPECT: dict[str, list[Expect]] = {
    "azuregos": [
        Expect("vacuum", 30000, 30000),                     # AZ1: first at 30 s, every 30 s
        Expect("answer", 32500, 30000),                     # AZ2-4: 0.5 s after the landing
        Expect("answer resolve", 35500, 30000),             # the answer's bar ends 3 s later
        Expect("storm wave", 40000, 12000),                 # AZ5: 10 and 22 s after each Vacuum
        Expect("frost-breath", after_kind="frost"),         # AZ2/AZ12: the tank's own hit, on a Frost answer
        Expect("chill cast", after_kind="frost"),           # AZ8: 8 s after a Frost answer
        Expect("bomb cast", after_kind="fire"),             # AZ9: 8 and 18 s after a Fire answer
        Expect("blast start", after_kind="arcane"),         # AZ10: the Arcane answer opens the window
        # AZ6/AZ7: clean play fills the meter at 1.92 s per threshold point (192 s at 20 players); a scaled kill
        # that ends sooner does not owe one (W1 contract section 5)
        Expect("backlash cast", 160000),               # first by 155.5 s at every raid size (F-2)
    ],
    "kazzak": [
        Expect("volley", 8000, 8000),                       # KZ3: first at 8 s, every 8 s
        Expect("twisted", 17500, 16000),                    # KZ4: every second volley
        Expect("marks", 10000, 20000),                      # KZ5: a wave every 20 s from 10 s
        Expect("mark-burst", 18000, 20000),                 # the 8 s fuse
        Expect("brand-burst", 18000, 20000, min_players=10),    # KZ6/7: one Brand per 10 players
        Expect("harvest", 30000, 60000),                    # KZ11: 30, 90, 150 s
        Expect("shade", 30000, 60000),
        Expect("void-bolt", 12000, 16000),                  # KZ12
        Expect("thunderclap", 14000, 14000),                # KZ13: every 10 to 14 s
        Expect("frenzy", 60000, 60000),                     # KZ8: 60, 120, 180 s
        Expect("rifts", 60000, 60000),                      # KZ9: with each Frenzy
        Expect("infernal-land", 65000, 60000),              # 5 s after the rift
    ],
}
# Once-per-fight or per-event bookkeeping and detail lines: listed, never judged as mechanics (a count of one is right)
BOOKKEEPING: dict[str, set[str]] = {
    "azuregos": {"plan", "end", "stolen-mana full", "vacuum landing", "blast window"},
    "kazzak": {"summary", "clock start", "infernal-return"},
}
# Failure lines: something went wrong when one appears (the group failed the mechanic, or a cast was refused)
FAILURES: dict[str, set[str]] = {
    "azuregos": {"bar refused", "blast landed", "blast refused", "blast charges_expired", "blast failed",
                 "chill frozen"},
    "kazzak": {"clock", "clock-zero", "soul-arrived", "twisted-heal", "rift-skipped", "brand-fizzled",
               "void-bolt-refused", "void-bolt-capped", "infernal-lost"},
}
# Expected mechanics whose single line also says whether the group handled it: a count of the unhandled ones
UNHANDLED = {
    "answer resolve": lambda kv: int(kv.get("hits", "0") or 0) > 0,
    "frost-breath": lambda kv: kv.get("brittle") == "1",
    "bomb burst": lambda kv: int(kv.get("bystanders", "0") or 0) > 0,
    "mark-burst": lambda kv: int(kv.get("others", "0") or 0) > 0,
    "brand-burst": lambda kv: int(kv.get("scarred", "0") or 0) > 0 or kv.get("bite") == "1",
    "void-bolt": lambda kv: kv.get("voidbound_before") == "1",
    "storm end": lambda kv: int(kv.get("inside_seconds", "0") or 0) > 0,
}
# The ledger tags (mod-boss-mechanics WorldBossesDrillTags.h) by name, for the deaths by mechanic
TAG_NAMES = {
    10: "Arcane Vacuum", 11: "Frost Breath", 12: "Flame Nova", 13: "Implosion", 14: "Manastorm", 15: "Living Bomb",
    16: "Arcane Blast", 50: "Mark of Kazzak", 51: "Brand of the Legion", 52: "Fel Rift landing", 53: "Immolation",
}
# A ledger hit this long before a death (the sim sees the death on its next step) is the death's cause
DEATH_JOIN_MS = 3000


def spec_raid_dps(players: int) -> int:
    """The spec's effective raid DPS for `players` (HANDOFF section 3.6: 10 -> 12,000 ... 40 -> 50,400)."""
    return 1280 * players - 800


def suggest_health_pct(raid_dps: float, spec_dps: float) -> int:
    """The test health scale that gives the bots' raid the spec's kill time: measured over spec, 1..100."""
    if spec_dps <= 0 or raid_dps <= 0:
        return 100
    return max(1, min(100, int(round(100.0 * raid_dps / spec_dps))))


def key_values(text: str | None) -> dict[str, str]:
    return {k: v for k, v in KEY_VALUE.findall(text or "")}


def parse_log(lines: list[str]) -> dict:
    """Splits the run log at the sim's pull lines. Returns {"setup": [...], "pulls": {n: [...]}, "between": [...]},
    each a list of (boss, mechanic, detail) for the "world-bosses" lines in that stretch."""
    out: dict = {"setup": [], "pulls": {}, "between": []}
    current: int | None = None
    seen_pull = False
    for raw in lines:
        line = ANSI.sub("", raw).rstrip("\n")
        m = PULL_START.search(line)
        if m:
            current = int(m.group(1))
            seen_pull = True
            out["pulls"].setdefault(current, [])
            continue
        m = PULL_END.search(line)
        if m:
            current = None
            continue
        m = BOSS_LINE.search(line)
        if not m:
            continue
        entry = (m.group(1), m.group(2), m.group(3) or "")
        if current is not None:
            out["pulls"][current].append(entry)
        elif seen_pull:
            out["between"].append(entry)
        else:
            out["setup"].append(entry)
    return out


def member_label(members: list[dict], name: str) -> str:
    m = MEMBER_NAME.match(name)
    if not m:
        return name
    i = int(m.group(1))
    if i < len(members):
        return f"{i} {members[i]['role']} {members[i]['profile']}"
    return name


def line_label(mechanic: str, detail: str) -> str:
    """The name a mechanic line is counted under: the mechanic, plus the detail's bare first word ("blast start")."""
    m = SUBLINE.match(detail or "")
    return f"{mechanic} {m.group(1)}" if m else mechanic


def parse_expect(text: str) -> dict[str, int]:
    """--expect: "label" or "label:n" (n firings, default MIN_FIRINGS), comma separated."""
    out: dict[str, int] = {}
    for item in text.split(","):
        item = item.strip()
        if not item:
            continue
        label, _, tail = item.rpartition(":")
        if label and tail.isdigit():
            out[label.strip()] = int(tail)
        else:
            out[item] = MIN_FIRINGS
    return out


def required_firings(e: Expect, length_ms: int, players: int, entries: list[tuple[str, str, str]],
                     threshold: int) -> int:
    """How often the killing pull (or the last one) had to fire `e`, by its length."""
    if players < e.min_players:
        return 0
    if e.after_kind:
        # Expected after an answer of its kind that another answer followed (the kill may cut the last one short)
        answers = [key_values(d).get("kind") for _, m, d in entries if line_label(m, d) == "answer"]
        return 1 if e.after_kind in answers[:-1] else 0
    first = e.first_ms + e.first_per_threshold * threshold
    if length_ms < first + FIRING_SLACK_MS:
        return 0
    if not e.period_ms or length_ms < first + e.period_ms + FIRING_SLACK_MS:
        return 1
    return MIN_FIRINGS


def evaluate_expectations(boss: str | None, entries: list[tuple[str, str, str]], length_ms: int, players: int,
                          override: dict[str, int]) -> list[dict]:
    """The acceptance rows: {label, required, fired, ok} for the expected mechanics of `boss` (or the override)."""
    counts: dict[str, int] = {}
    threshold = 100
    for _, mechanic, detail in entries:
        label = line_label(mechanic, detail)
        counts[label] = counts.get(label, 0) + 1
        if label == "plan" and "threshold" in key_values(detail):
            threshold = int(key_values(detail)["threshold"] or 100)
    rows = []
    if override:
        for label, need in override.items():
            rows.append({"label": label, "required": need, "fired": counts.get(label, 0),
                         "ok": counts.get(label, 0) >= need})
        return rows
    for e in EXPECT.get(boss or "", []):
        need = required_firings(e, length_ms, players, entries, threshold)
        rows.append({"label": e.label, "required": need, "fired": counts.get(e.label, 0),
                     "ok": counts.get(e.label, 0) >= need})
    return rows


def death_causes(deaths: list[dict], failure_log: list[dict], framed: dict[tuple[int, str], list[str]]) -> None:
    """Fills each death's "cause": the ledger hit (failureLog, by tag) within DEATH_JOIN_MS before it, else the frame's
    "death ... by=" unit for that member in that pull (the n-th death of a member takes its n-th frame line)."""
    nth: dict[tuple[int, str], int] = {}
    for d in deaths:
        hits = [f for f in failure_log if f.get("member") == d["member"] and f.get("type") == "Hit"
                and d["atMs"] - DEATH_JOIN_MS <= f.get("atMs", 0) <= d["atMs"] + 1000]
        if hits:
            hit = max(hits, key=lambda f: f["atMs"])
            tag = int(hit.get("tag", 0))
            d["cause"] = TAG_NAMES.get(tag, f"{hit.get('kind', '?')}/{tag}")
            d["source"] = "ledger"
            continue
        key = (d["pull"], f"SimMech{d['member']}")
        i = nth.get(key, 0)
        nth[key] = i + 1
        units = framed.get(key, [])
        unit = units[i] if i < len(units) else "?"
        d["cause"] = f"{unit} (no ledger hit)" if unit != "?" else "unknown"
        d["source"] = "frame" if unit != "?" else "none"


def summarize(report: dict, log_lines: list[str], spec_dps: int | None = None,
              expect: dict[str, int] | list[str] | None = None) -> dict:
    kill = report.get("kill")
    if not kill:
        raise ValueError("the report has no kill block: not a kill run (KILLSIM_BOSS)")
    members = report.get("members", [])
    config = report.get("config", {})
    group = int(config.get("groupSize", len(members)))
    spec = spec_dps if spec_dps else spec_raid_dps(group)
    segments = parse_log(log_lines)
    boss_key = kill.get("bossKey")
    bookkeeping_names = BOOKKEEPING.get(boss_key or "", set())
    failure_names = FAILURES.get(boss_key or "", set())
    if isinstance(expect, list):
        expect = {e: MIN_FIRINGS for e in expect}
    override = expect or {}

    pulls = []
    total_mechanics: dict[str, int] = {}
    framed: dict[tuple[int, str], list[str]] = {}
    for p in kill.get("pulls", []):
        entries = segments["pulls"].get(p["index"], [])
        mechanics: dict[str, int] = {}
        bookkeeping: dict[str, int] = {}
        failures: dict[str, int] = {}
        unhandled: dict[str, int] = {}
        frame: dict[str, int] = {}
        killers: dict[str, int] = {}
        end_detail: dict[str, str] = {}
        for boss, mechanic, detail in entries:
            if mechanic in FRAME_LINES:
                frame[mechanic] = frame.get(mechanic, 0) + 1
                if mechanic == "death":
                    dm = DEATH_DETAIL.search(detail)
                    killer = dm.group(2) if dm else "?"
                    killers[killer] = killers.get(killer, 0) + 1
                    if dm:
                        framed.setdefault((p["index"], dm.group(1)), []).append(killer)
                elif mechanic in ("kill", "evade"):
                    end_detail = key_values(detail)
                    end_detail["line"] = mechanic
            else:
                label = line_label(mechanic, detail)
                mechanics[label] = mechanics.get(label, 0) + 1
                total_mechanics[label] = total_mechanics.get(label, 0) + 1
                if label in bookkeeping_names:
                    bookkeeping[label] = bookkeeping.get(label, 0) + 1
                if label in failure_names:
                    failures[label] = failures.get(label, 0) + 1
                judge = UNHANDLED.get(label)
                if judge and judge(key_values(detail)):
                    unhandled[label] = unhandled.get(label, 0) + 1
        length = p["endMs"] - p["startMs"]
        pulls.append({
            "index": p["index"], "end": p["end"], "startMs": p["startMs"], "lengthMs": length,
            "healthPct": p.get("healthPct", 100), "bossMaxHealth": p.get("bossMaxHealth", 0),
            "heldCount": p.get("heldCount", 0), "bossHealthPctAtEnd": p.get("bossHealthPctAtEnd", 0.0),
            "raidDps": p.get("raidDps", 0.0), "deaths": p.get("deaths", 0), "frameDeaths": p.get("frameDeaths", 0),
            "killers": dict(sorted(killers.items(), key=lambda kv: (-kv[1], kv[0]))),
            "mechanics": dict(sorted(mechanics.items())), "bookkeeping": dict(sorted(bookkeeping.items())),
            "failureLines": dict(sorted(failures.items())), "unhandled": dict(sorted(unhandled.items())),
            "frameLines": dict(sorted(frame.items())),
            "endDetail": end_detail, "suggestedHealthPct": suggest_health_pct(p.get("raidDps", 0.0), spec),
        })

    # The expected mechanics are judged on the killing pull when there is one, else on the last pull
    judged = next((p for p in pulls if p["end"] == "kill"), pulls[-1] if pulls else None)
    expectations = []
    if judged:
        expectations = evaluate_expectations(boss_key, segments["pulls"].get(judged["index"], []),
                                             judged["lengthMs"], group, override)
    unmet = [f"{r['label']} ({r['fired']} of {r['required']})" for r in expectations if not r["ok"]]

    healers = []
    for h in kill.get("healers", []):
        i = h["member"]
        healers.append({
            "member": i, "profile": members[i]["profile"] if i < len(members) else "?",
            "oomAtMs": h.get("oomAtMs", []), "oomMs": h.get("oomMs", []), "endPct": h.get("endPct", []),
        })

    tanks = []
    others_dead = 0
    for t in kill.get("intake", []):
        i = t["member"]
        role = members[i]["role"] if i < len(members) else "?"
        if role == "tank":
            tanks.append({"member": i, "profile": members[i]["profile"], "taken": t["taken"],
                          "fromBoss": t["fromBoss"], "deaths": t["deaths"]})
        else:
            others_dead += t["deaths"]

    deaths = []
    for d in kill.get("deaths", []):
        i = d["member"]
        deaths.append({"pull": d["pull"], "atMs": d["atMs"], "member": i,
                       "label": member_label(members, f"SimMech{i}")})
    death_causes(deaths, report.get("failureLog", []), framed)
    by_mechanic: dict[str, int] = {}
    for d in deaths:
        by_mechanic[d["cause"]] = by_mechanic.get(d["cause"], 0) + 1

    wipes = kill.get("wipes", 0)
    acceptance = {
        "killed": kill.get("outcome") == "kill",
        "wipesOk": wipes <= 1,
        "mechanicsUnmet": unmet,
    }
    acceptance["pass"] = acceptance["killed"] and acceptance["wipesOk"] and not unmet

    return {
        "boss": boss_key, "bossEntry": kill.get("bossEntry"), "map": kill.get("map"),
        "spot": kill.get("spot"), "groupSize": group, "healthPct": kill.get("healthPct"),
        "maxWipes": kill.get("maxWipes"), "capMs": kill.get("capMs"), "outcome": kill.get("outcome"),
        "error": kill.get("error"), "killTimeMs": kill.get("killTimeMs"), "wipes": wipes,
        "specRaidDps": spec, "oomPct": kill.get("oomPct", 5.0), "pulls": pulls,
        "expectations": expectations, "judgedPull": judged["index"] if judged else None,
        "mechanicTotals": dict(sorted(total_mechanics.items())), "deaths": deaths, "deathsByMechanic":
        dict(sorted(by_mechanic.items(), key=lambda kv: (-kv[1], kv[0]))), "healers": healers,
        "tanks": tanks, "nonTankDeaths": others_dead,
        "setupLines": len(segments["setup"]), "betweenLines": len(segments["between"]),
        "summary": report.get("summary", {}), "acceptance": acceptance,
    }


def seconds(ms) -> str:
    return "-" if ms is None else f"{ms / 1000:.1f} s"


def render_md(s: dict) -> str:
    out = []
    kt = seconds(s["killTimeMs"]) if s["outcome"] == "kill" else "no kill"
    out.append(f"# Kill run: {s['boss']} ({s['bossEntry']}), g{s['groupSize']}, health {s['healthPct']}%")
    out.append("")
    out.append(f"- Outcome: **{s['outcome']}**, kill time {kt}, wipes {s['wipes']} of {s['maxWipes']} allowed, "
               f"pull cap {seconds(s['capMs'])}" + (f", error: {s['error']}" if s.get("error") else ""))
    acc = s["acceptance"]
    out.append(f"- Acceptance (section 7 #16 A): {'PASS' if acc['pass'] else 'FAIL'} (kill {acc['killed']}, at most "
               f"one wipe {acc['wipesOk']}, expected mechanics unfired: "
               f"{', '.join(acc['mechanicsUnmet']) or 'none'})")
    out.append(f"- Spec raid DPS {s['specRaidDps']:,}; deaths {len(s['deaths'])} (non-tank {s['nonTankDeaths']})")
    out.append("")
    out.append("## Pulls")
    out.append("")
    out.append("| Pull | End | Length | Health | Boss max | Held | Boss left | Raid DPS | Suggested scale | Deaths | "
               "Killers | End detail |")
    out.append("| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |")
    for p in s["pulls"]:
        killers = ", ".join(f"{k} {v}" for k, v in p["killers"].items()) or "-"
        detail = " ".join(f"{k}={v}" for k, v in p["endDetail"].items() if k != "line") or "-"
        out.append(f"| {p['index']} | {p['end']} | {seconds(p['lengthMs'])} | {p['healthPct']}% | "
                   f"{p['bossMaxHealth']:,} | {p['heldCount']} | {p['bossHealthPctAtEnd']:.1f}% | "
                   f"{p['raidDps']:,.0f} | {p['suggestedHealthPct']}% | {p['deaths']} (frame {p['frameDeaths']}) | "
                   f"{killers} | {detail} |")
    out.append("")
    out.append("## Mechanic lines per pull")
    out.append("")
    names = sorted({n for p in s["pulls"] for n in p["mechanics"]})
    if names:
        out.append("| Mechanic | " + " | ".join(f"Pull {p['index']}" for p in s["pulls"]) + " | Total |")
        out.append("| --- | " + " | ".join("---" for _ in s["pulls"]) + " | --- |")
        for n in names:
            counts = [p["mechanics"].get(n, 0) for p in s["pulls"]]
            out.append(f"| {n} | " + " | ".join(str(c) for c in counts) + f" | {sum(counts)} |")
    else:
        out.append("No boss mechanic lines in any pull.")
    frame_names = sorted({n for p in s["pulls"] for n in p["frameLines"]})
    if frame_names:
        out.append("")
        out.append("Frame lines: " + "; ".join(
            f"pull {p['index']}: " + ", ".join(f"{n} {p['frameLines'][n]}" for n in sorted(p["frameLines"]))
            for p in s["pulls"]))
    if s["expectations"]:
        out.append("")
        out.append(f"## Expected mechanics (pull {s['judgedPull']})")
        out.append("")
        out.append("| Mechanic | Due | Fired | |")
        out.append("| --- | --- | --- | --- |")
        for r in s["expectations"]:
            out.append(f"| {r['label']} | {r['required']} | {r['fired']} | {'ok' if r['ok'] else 'MISSING'} |")
    side = [("Failure lines", "failureLines"), ("Mechanics the group did not handle", "unhandled"),
            ("Bookkeeping lines (not judged)", "bookkeeping")]
    for title, key in side:
        if any(p[key] for p in s["pulls"]):
            out.append("")
            out.append(f"{title}: " + "; ".join(
                f"pull {p['index']}: " + ", ".join(f"{n} {c}" for n, c in p[key].items())
                for p in s["pulls"] if p[key]))
    out.append("")
    out.append("## Healers")
    out.append("")
    out.append("| Member | Profile | OOM at (per pull) | Time OOM | End mana |")
    out.append("| --- | --- | --- | --- | --- |")
    for h in s["healers"]:
        oom = ", ".join("never" if v is None else seconds(v) for v in h["oomAtMs"]) or "-"
        oom_ms = ", ".join(seconds(v) for v in h["oomMs"]) or "-"
        end = ", ".join(f"{v:.0f}%" for v in h["endPct"]) or "-"
        out.append(f"| {h['member']} | {h['profile']} | {oom} | {oom_ms} | {end} |")
    out.append("")
    out.append("## Tanks")
    out.append("")
    out.append("| Member | Profile | Taken | From the boss | Deaths |")
    out.append("| --- | --- | --- | --- | --- |")
    for t in s["tanks"]:
        out.append(f"| {t['member']} | {t['profile']} | {t['taken']:,} | {t['fromBoss']:,} | {t['deaths']} |")
    if s["deaths"]:
        out.append("")
        out.append("## Deaths")
        out.append("")
        out.append("By mechanic: " + ", ".join(f"{k} {v}" for k, v in s["deathsByMechanic"].items()))
        out.append("")
        for d in s["deaths"]:
            out.append(f"- pull {d['pull']} at {seconds(d['atMs'])}: member {d['label']}, {d['cause']}")
    return "\n".join(out) + "\n"


def main(argv: list[str]) -> int:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("report")
    ap.add_argument("--log", required=True, help="the kill run's kept run log")
    ap.add_argument("--out", help="output prefix (default: the report path with .kill)")
    ap.add_argument("--spec-dps", type=int, help="the spec's raid DPS (default: by the group size)")
    ap.add_argument("--expect", default="", help="replaces the boss's default expected mechanics: comma-separated "
                    "line names, each \"name\" (fires twice) or \"name:n\" (n times), e.g. 'vacuum,blast start:1'")
    args = ap.parse_args(argv)

    report = json.loads(Path(args.report).read_text())
    lines = Path(args.log).read_text(errors="replace").splitlines()
    expect = parse_expect(args.expect)
    summary = summarize(report, lines, args.spec_dps, expect)
    prefix = args.out or re.sub(r"(\.report)?\.json$", "", args.report) + ".kill"
    Path(prefix + ".json").write_text(json.dumps(summary, indent=2) + "\n")
    md = render_md(summary)
    Path(prefix + ".md").write_text(md)
    print(md, end="")
    print(f"kill summary: {prefix}.md, {prefix}.json")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
