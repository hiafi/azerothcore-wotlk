#!/usr/bin/env python3
"""
The mechanics sweep (dungeon mechanics STAGE-M4, handoff section 3.4 and decisions 7.3, 7.5, 7.7): every reworked spec
runs as the member under test of a group of real bots (1 tank, 1 healer, 3 DPS; the other slots are the fixed
reference profiles of SimMechanicsConfig.cpp) twice, once with the drill program rotation and once as the paired
baseline (program "none": same profile, group, gear, duration, iterations and seeds, nothing fires). Each run is one
tools/run-sim.sh call (a throwaway worldserver container off the live image), at most 6 at once (about 2.4 GB each once
running), and the two runs of a spec are queued next to each other so they run together.

    run    launches the matrix and writes <out>/manifest.json, one log per run, then the index
    index  pairs the runs of a manifest and writes <out>/index.json and <out>/index.md: per spec the failures of the
           member under test by type and mechanic, DPS with and without mechanics and the loss, the time it spent
           moving, escaping, holding and frozen, the lock leaks, the module's solve and route maxima, and the same
           for the reference members. Specs with a problem (see below), a leak, a missing strategy, a program error
           or a death come first.

Each build drill has its own pass bar (DRILL_BARS): gated tags with a per-spec-run limit, reported tags that are only
listed, a cross-spec limit, for some drills limits on the reference members and on group failures, and for drills
whose counts are fixed to a raid size (the T1 world bosses' 20 and 10) the --group sizes they are judged at. When every
drill of --programs has a bar, "Problems" lists only what breaks it; otherwise every failure of the member under test
is a problem. The index also flags a comma program longer than the fight and a program that started on a stale game
clock.

--programs: ';' separates programs and ',' chains entries inside one program. "a;b" alternates, iteration i runs
program i mod n, so a run of 2n iterations runs each program twice. "a,b" runs a and then b (4 s apart) inside every
iteration, so the second entry starts only after the first one's cycles and never runs if the fight ends first (run
warns at launch, the index flags it). For several build drills, sweep each one alone (`--programs sfk-hunt:4`), or
alternate them: `--programs 'deadmines-followups;sfk-hunt:4;scholomance-shapes:3' --iterations 6`.

Every run writes its reports through run-sim.sh with DPSSIM_BATCH_TAG=<sweep>-<spec>-<mech|base> (the report timestamp
has a 1 s resolution, so parallel runs need their own names) and DPSSIM_NO_HTML=1 (parallel runs would overwrite the
page); 5 iterations aggregate without trimming (aggregate_reports.py's mechanics merge).

--descriptor runs the boss descriptor slice (STAGE-M5, DESCRIPTOR_PROGRAMS) instead of the M4 rotation; the index then
adds a "Boss descriptor" table (kicks, dispels, purges, ignore list, target priority, break-out) per spec.

Usage:
    mechanics_sweep.py run [--out DIR] [--sweep ID] [--specs A,B] [--profiles P1,P2] [--duration 120]
                           [--iterations 5] [--step 100] [--level 60] [--group 5] [--jobs 6] [--programs TEXT]
                           [--descriptor] [--fallibility] [--no-baseline] [--dry-run] [--run-sim PATH]
    mechanics_sweep.py index <out-dir-or-manifest.json>
    mechanics_sweep.py list
"""

from __future__ import annotations

import argparse
import concurrent.futures
import datetime
import json
import os
import subprocess
import sys
import threading
import time
from pathlib import Path

TOOLS_DIR = Path(__file__).resolve().parent
REPO_ROOT = TOOLS_DIR.parents[2]
RUN_SIM = TOOLS_DIR / "run-sim.sh"
REPORTS_DIR = TOOLS_DIR.parent / "reports"

sys.path.insert(0, str(TOOLS_DIR))
from aggregate_reports import aggregate_mechanics  # noqa: E402

# Never more parallel sims than this (memory: about 2.4 GB each once running, dpssim-parallel-limit)
MAX_JOBS = 6

# The descriptor slice (STAGE-M5-HANDOFF section 3.7, `--descriptor`): mod-boss-mechanics' `descriptor` program
# (interrupts, dispels, purges, target priority, the ignore list and a break-out prison; one run is 64 s) twice in a
# row, so a 120 s iteration sees it start twice as the 300403 dummy's loop does. Not in the default rotation.
DESCRIPTOR_PROGRAMS = "descriptor:2"

# The M5 boss descriptor counters (MechanicBotCounters.h blocks "M5 WP-I / WP-P / WP-T"; FlattenCounters() in
# SimBossMechanics.cpp exports each under this name). The index sums them over the group (a name ending in "Max" takes
# the maximum); listedMissed is counted by one bot per group (the observer), so only its group sum means anything.
# A new counter: add its name here.
DESCRIPTOR_COUNTERS = [
    # interrupts (WP-I)
    "kicksLanded", "kicksWasted", "doNotKickKicks", "duplicateKicks", "overloadHolds", "listedMissed",
    "stockKicksDropped", "castStops",
    # dispels and purges (WP-P; dispelWrongAura M5 WP-F)
    "urgentDispels", "urgentLatencyMsMax", "deadlineDispels", "deadlineMisses", "listedDispels", "purges",
    "dispelWrongAura",
    # targets and the ignore list (WP-T)
    "focusSwitches", "msLowerTarget", "breakOutMsMax", "ignoredHits", "ignoredDamage", "petIgnoredHits",
    "petIgnoredDamage", "ignoreBlocks", "ignoreDrops", "petRecalls",
]


# ---- drill pass bars -------------------------------------------------------------------------------------------------
# Each build drill's own pass bar (Stratholme SWEEP-1 D1: the index used to flag every ledger hit, so a by-design
# "reported" tag read as a failure). Mirrored from mod-boss-mechanics src/MechanicDrill.h (kFollowupTags,
# kScholoBarTags, kStratBarTags, kDropBarTags and the tag comments) and the build reports that set each bar:
# deadmines-pilot STAGE-G8, shadowfang-keep-build STAGE-GD (sfk-hunt), scholomance-build STAGE-G, stratholme-build
# STAGE-G (followups), X2 (drops) and X3 (jump). test_mechanics_sweep.py checks the tags and cycle lengths against
# MechanicDrill.h when the module source is next to this repo.
#
# A bar is per spec run (every iteration of the run summed; the bars were set for 5 x 120 s). Keys are the ledger's
# "<Kind>/<tag>"; a bar names tags, which are unique within a drill.
#   gated        tag -> the most hits the member under test may take in a spec run
#   reported     tags listed for information, never a problem
#   cross_specs  no gated tag may hit the member under test on more than this many specs of the sweep (None: no rule)
#   references   tag -> the most hits each reference member may take in a run (they are the same bots in every spec)
#   group        tag -> the most group failures (MissedSoak) of that tag in a run
#   cycle_ms, default_cycles: the drill's Def, for the program length (Drill::RunLengthMs)
#   groups       optional: the --group sizes the drill's fixed counts are built for (T1 world bosses WP-G1: a drill
#                cannot read the raid count); a sweep at another size is warned at launch and is a sweep problem
DRILL_BARS: dict[str, dict] = {
    "deadmines-followups": {
        "gated": {2: 1, 3: 1, 5: 1, 7: 1, 9: 1, 10: 1, 12: 1}, "reported": {1, 4, 6, 8, 11}, "cross_specs": 3,
        "references": {}, "group": {}, "cycle_ms": 30000, "default_cycles": 2,
    },
    "sfk-hunt": {
        # Zone/1 the 80% catch, Zone/3 the landing on anyone but the ringer; Zone/4 the ringer in the landing and
        # Zone/5 the 95% catch (a rate out of 20) are reported; the bell rung on at least 90% of hunts (MissedSoak 2)
        "gated": {1: 1, 3: 0}, "reported": {4, 5}, "cross_specs": None,
        "references": {1: 1, 3: 0}, "group": {2: 2}, "cycle_ms": 30000, "default_cycles": 2,
    },
    "scholomance-shapes": {
        "gated": {2: 1, 3: 1, 4: 1, 5: 1, 7: 1, 8: 1, 9: 1, 10: 1}, "reported": {1, 6}, "cross_specs": 3,
        "references": {}, "group": {}, "cycle_ms": 40000, "default_cycles": 3,
    },
    "stratholme-followups": {
        "gated": {2: 1, 4: 1, 6: 1, 8: 1, 9: 1}, "reported": {1, 3, 5, 7}, "cross_specs": 3,
        "references": {}, "group": {}, "cycle_ms": 40000, "default_cycles": 3,
    },
    "stratholme-drops": {
        # tag 1, the old webs: a carrier that steps in for the drop takes a tick by design
        "gated": {2: 1, 3: 1, 4: 1, 5: 1}, "reported": {1}, "cross_specs": 3,
        "references": {}, "group": {}, "cycle_ms": 30000, "default_cycles": 4,
    },
    "blackrock-spire-followups": {
        # wave 1: 1 punch, 3 charges, 5 chains are first shapes (reported); 2, 6, 7 the 1.5 s follow-ups and 4 the
        # pounces (drawn with their charge, landing 1.5 s after it). Wave 2 (one row a cycle): 8 nova, 9 ring 1, 11
        # the first wall, 13 the Call (Spot/13) reported; 10 rings 2-4, 12 the second wall, 14 the lethal ring and
        # 15-19 the Challenge's blows gated
        "gated": {2: 1, 4: 1, 6: 1, 7: 1, 10: 2, 12: 1, 14: 1, 15: 1, 16: 1, 17: 1, 18: 1, 19: 1},
        "reported": {1, 3, 5, 8, 9, 11, 13}, "cross_specs": 3,
        "references": {}, "group": {}, "cycle_ms": 40000, "default_cycles": 3,
    },
    "rolling-fronts": {
        # Emberseer normal (7 stacks) then heroic (14), then Rend: 1, 4 the novas, 2, 5 the first rings and 7 the first
        # wall reported; 3, 6 the later rings (from the apex at the nova) and 8 the second wall gated
        "gated": {3: 1, 6: 1, 8: 1}, "reported": {1, 2, 4, 5, 7}, "cross_specs": 3,
        "references": {}, "group": {}, "cycle_ms": 40000, "default_cycles": 3,
    },
    "stratholme-jump": {
        # the bar is no Jump hit at all (1, 3, 4); Freeze Tag's RunOut (2) is reported
        "gated": {1: 0, 3: 0, 4: 0}, "reported": {2}, "cross_specs": None,
        "references": {}, "group": {}, "cycle_ms": 20000, "default_cycles": 6,
    },
    "blackrock-depths-shapes": {
        # cycle 0: 1 the Rampage lanes reported; 2 the tank's 8 yd leash on the walking boss and 3 the 40 yd one (the
        # non-healers on the boss, the healers on the tank; OffSpot failures, no zone), 4 the leap lines and 5 their
        # landing gated. Cycle 1: 6 the axe and 7 its return line before the lock reported, 8 the locked return gated;
        # 9, 10 the ruptures gated; Stack/11 the ward reported, 12 the tide gated; 13 the edge bands, 14 the crumble,
        # 15 the arm sweeps gated; 16 the hide gated at 0
        "gated": {2: 1, 3: 1, 4: 1, 5: 1, 8: 1, 9: 1, 10: 1, 12: 1, 13: 1, 14: 1, 15: 1, 16: 0},
        "reported": {1, 6, 7, 11},
        "cross_specs": 3, "references": {}, "group": {}, "cycle_ms": 60000, "default_cycles": 2,
    },
    "blackrock-depths-shapes-2": {
        # wave 2 (WP-G2), its own drill: cycle 0 the Nemesis beam, a 2 yd line Soak of one body (Soak/21, a group
        # failure: at most 2 short passes of 75 in a run); cycle 1 Stack/22 the loner (Seething Cold) gated, 23 the
        # Livewire pulses and 24 its burst reported, 25 the Crossfire ignition, 26 its burn and 27 the Flame Wall gated
        "gated": {22: 1, 25: 1, 26: 1, 27: 1},
        "reported": {23, 24},
        "cross_specs": 3, "references": {}, "group": {21: 2}, "cycle_ms": 60000, "default_cycles": 2,
    },
    "scarlet-monastery-shapes": {
        # Scarlet Monastery WP-G1 (F-1b: the live bosses' timings, a third cycle), gating the heroic sign-off of D1,
        # D2, D4, D4H, D5, D8 (and D7's growing zone); three 60 s cycles, so the sweep runs 180 s (`--programs
        # scarlet-monastery-shapes:3 --duration 180`). Cycle 0: Soak/1 Vishas's Torment beam (need 4, eight judged
        # seconds a channel, 80 passes a run: a group failure per short pass, at most 5); Zone/2 the targeted tank
        # still within 8.5 yd of him (OffSpot), tank-only, so also barred on the reference tank; Zone/3 the scent's
        # flat landing reported; Zone/4 a Mark trail marker on anyone but the (non-tank) carrier (the F5 signal) and
        # Zone/5 one on the carrier gated, and barred on the reference members too (the carrier is a random member).
        # Cycle 1: Zone/7 the growing rot, Zone/8 the eye pools, Gaze/9 the Glare, Zone/10 Doan's burst on others and
        # Zone/11 its fire pool gated. Cycle 2 (Thalnos's crypt): Zone/6 the tank inside Galvar's tank-only banner
        # (30 s), barred on the reference tank too; Zone/12 the Flame Spike's carried marker (no damage) reported;
        # Zone/13 its pillar (a random carrier, so barred on the references too) and Zone/14 its 30 s pool gated
        "gated": {2: 1, 4: 1, 5: 1, 6: 1, 7: 1, 8: 1, 9: 1, 10: 1, 11: 1, 13: 1, 14: 1},
        "reported": {3, 12},
        "cross_specs": 3, "references": {2: 1, 4: 1, 5: 1, 6: 1, 13: 1}, "group": {1: 5}, "cycle_ms": 60000,
        "default_cycles": 3,
    },
    "scarlet-monastery-shapes-2": {
        # Scarlet Monastery WP-G2 (wave 2), gating the heroic sign-off of D9-D12, D14 and D11H; three 60 s cycles, so
        # the sweep runs 180 s (`--programs scarlet-monastery-shapes-2:3 --duration 180`). Cycle 0: Spot/21 a Sow
        # carrier off Thorne's furrow, Zone/22 the Prune, Zone/23 the tank that walked while his facing was held
        # (OffSpot), Zone/24 Holy Water, Zone/25 the tank on the tank-only blessed ground, Zone/26 the bloom (the
        # step-out ring inside the hold), Zone/27 Halden's Close Ranks band. Cycle 1: Soak/29 the Vigil Flame unshared
        # (a group failure, 4 flares a run-cycle: at most 2 of 20), Zone/30 a Seared player within 6 yd of the flame,
        # Zone/31 the tank leaving Mograine while a non-tank could share (OffSpot), Spread/32 the Blade window's
        # lasting spread reported, Zone/33 and Zone/34 the Proving Strike dashes. Cycle 2: Zone/35-38 Herod's lap (out
        # lane, ledge band, blades, home lane), Zone/39 Ravager's Beacon, Zone/40 the hard mode blades. The tank-only
        # (23, 25, 31) and random-carrier (21, 26, 30) tags are barred on the reference members too.
        "gated": {21: 1, 22: 1, 23: 1, 24: 1, 25: 1, 26: 1, 27: 1, 30: 1, 31: 1, 33: 1, 34: 1, 35: 1, 36: 1, 37: 1,
                  38: 1, 39: 1, 40: 1},
        "reported": {32},
        "cross_specs": 3, "references": {21: 1, 23: 1, 25: 1, 26: 1, 30: 1, 31: 1}, "group": {29: 2},
        "cycle_ms": 60000, "default_cycles": 3,
    },
    "ragefire-chasm-shapes": {
        # Ragefire Chasm WP-G1, gating the heroic sign-off of D1 (2, 3, 5), D2 (6, 7, 16, 20, 21), D3 (8, 9, 16, 21)
        # and D4 (10-14, 16); three 60 s cycles, so the sweep runs 180 s (`--programs ragefire-chasm-shapes:3 --duration
        # 180`). Cycle 0: Zone/1 and Zone/4 a Borer's chase circle (no damage) reported, Zone/2 and Zone/5 its eruption
        # (the mound's tag + 1), Zone/3 the Beating's blows. Cycle 1: Spread/6 a Conflagrate ring on someone else,
        # Soak/7 a wisp eaten (a group failure, 10 a run: at most 1), Soak/14 a 5 s channel nobody kicked (15 a run: at
        # most 2), Soak/16 a must-play bar of another school lost (0: the recipe), Soak/15 one of the kicked school
        # reported (lost by design while the lockout runs), Zone/8 the 8 yd fan, Zone/9 the spins after the Shadowsteps.
        # Soak/20 and Soak/21 the 3 s and 2 s windows of Jergosh and Bazzalan nobody kicked (cycles 0 and 2, 10 a run
        # each: at most 1 and 2, to be set on the first sweep), Zone/18 and Zone/19 five mounds at once, reported first.
        # Cycle 2: Zone/10 the Felstorm ring's ticks, Zone/11 the fel spots (150 a run, so 2), Hide/12 three spikes
        # (0, as blackrock-depths-shapes' hide), Hide/13 heroic's opposite pair (0, STAGE-G1 Q1), Zone/17 the hard
        # mode's bursts reported. The pools take every member, the tank included, so 2, 3, 5, 9, 10 and 11 are barred
        # on the reference members too.
        "gated": {2: 1, 3: 1, 5: 1, 6: 1, 8: 1, 9: 1, 10: 1, 11: 2, 12: 0, 13: 0},
        "reported": {1, 4, 15, 17, 18, 19},
        "cross_specs": 3, "references": {2: 1, 3: 1, 5: 1, 9: 1, 10: 1, 11: 2},
        "group": {7: 1, 14: 2, 16: 0, 20: 1, 21: 2},
        "cycle_ms": 60000, "default_cycles": 3,
    },
    "zul-farrak-shapes": {
        # Zul'Farrak WP-G1 (HANDOFF §3.9, §7 #58 A: each row gates only its own boss's heroic sign-off; the hard mode
        # rows are reported); five 60 s cycles, so the sweep runs 300 s (`--programs zul-farrak-shapes:5 --duration
        # 300`). Cycle 0: Theka (Zone/1 the 5 yd/s swarm pair, Zone/2 the turn after him, Zone/3 and Zone/5 the circle
        # on him at the arrival, Zone/4 normal's 4 yd/s line) and Antu'sul (Zone/6 the trench bolts, Zone/7 a dispel
        # with someone within 6 yd, Stack/8 the 5-stack carrier off him). Cycle 1: Zum'rah (Soak/9 a soul bound, 40 a
        # run: at most 5, to be set on the first sweep; Soak/10 the 3-stack delivery missed, 5 a run: at most 1;
        # Soak/11 the healer walker's souls reported; Zone/12 the walking healer past 36.5 yd of the tank, a tick a
        # second: 2; Zone/13 wails and Zone/14 graves on the walker, Zone/15 echoes on the living) and the crew
        # (RunOut/16 the Seed, Stack/17 Gang Up, Zone/18 the Ambush, Zone/19 Rain of Fire). Cycle 2: the Pyramid
        # (Soak/20 a Block unsoaked, 30 a run: at most 2; Zone/21 the stair-wide barrel lane, Zone/22 Trampling).
        # Cycle 3: Ukorz (Zone/23 a DPS member on the disfavored boss, a tick a second: 2; Zone/24 Bladestorm; Zone/25
        # its sand trail reported; Zone/26 the Creeping Sands down to 15 yd, Zone/27 at 10 yd reported; Spread/28 the
        # Lash; Zone/29 a pit landing; Zone/30 its slow reported). Cycle 4: the pool (Zone/31 water reported, Zone/32
        # the Discharge, Zone/33 the Icicle's circle reported, Zone/34 its target off the puddles) and the hard mode,
        # reported (Stack/35 the gather, Spread/36 Conductive, Zone/37 off the floes, Zone/38 Storm Strikes, Stack/39
        # Storm's Chosen, Soak/40 a Twin Call cast nobody kicked). Every gated pool takes any member, the tank
        # included, the leash the reference healer and the kill order the reference DPS: all barred on the reference
        # members too.
        "gated": {1: 1, 2: 1, 3: 1, 4: 1, 5: 1, 6: 1, 7: 1, 8: 1, 12: 2, 13: 1, 14: 1, 15: 1, 16: 1, 17: 1, 18: 1,
                  19: 1, 21: 1, 22: 1, 23: 2, 24: 1, 26: 1, 28: 1, 29: 1, 32: 1, 34: 1},
        "reported": {11, 25, 27, 30, 31, 33, 35, 36, 37, 38, 39, 40},
        "cross_specs": 3,
        "references": {1: 1, 2: 1, 3: 1, 4: 1, 5: 1, 6: 1, 7: 1, 8: 1, 12: 2, 13: 1, 14: 1, 15: 1, 16: 1, 17: 1,
                       18: 1, 19: 1, 21: 1, 22: 1, 23: 2, 24: 1, 26: 1, 28: 1, 29: 1, 32: 1, 34: 1},
        "group": {9: 5, 10: 1, 20: 2},
        "cycle_ms": 60000, "default_cycles": 5,
    },
    "gnomeregan-shapes": {
        # Gnomeregan WP-G1 (HANDOFF §3.9: each row gates its own boss's heroic sign-off, row 10 the hard mode's load is
        # reported); six 60 s cycles, one boss a cycle, so the sweep runs 360 s (`--programs gnomeregan-shapes:6
        # --duration 360`). Cycle 0, Techbot (D1): Zone/1 the normal Lag Spikes, RunOut/2 the Rubber Band's run
        # reported, Zone/3 a save point burst on someone but its owner, Zone/4 the chained spikes, Zone/5 the bug
        # echoes, Zone/6 Battle Net; Soak/10 a duplicating head not stopped (6 a cycle, 30 a run: at most 2), Soak/11
        # Patch not kicked while a bug lives (10 a run: at most 1), Soak/12 the never-kick Patch stopped (0). Cycle 1,
        # Viscous Fallout (D2): Zone/20 the lasting pools, Zone/21 the boss in an armed pool (on its tank, a tick a
        # second: 2), Zone/22 the Volley pools, Zone/23 the globs, Zone/24 Leaking, Spread/25 Meltdown, Stack/26
        # Half-Life for 8+, Zone/27 its keep-out. Cycle 2, Electrocutioner (D3, under BM-G's move cost and 11-12 yd
        # band): Zone/40 the donut, Zone/41 the 15 yd circle, Zone/42 Megavolt, Soak/43 Chain Bolt not kicked (10 a
        # run: at most 1), Spread/44 and Spread/45 the 10 and 6 yd spreads, Spread/46 a Static discharge, Zone/47 the
        # healer past 13 yd reported, Zone/48 a carrier's dodge. Cycle 3, the Alert System (D4): Zone/50 Spotted by the
        # normal lock-on light, Zone/52 by the heroic lights (a latch every 3 s: 2, to be set on the first sweep),
        # Zone/51 and Zone/53 their swept floors reported, Zone/54 past 30 yd (every 3 s: 2). Cycle 4, Crowd Pummeler
        # (D5): Zone/60-64 the hooks, Pummel, Clinch and Uppercut; The Big One (D6): Stack/70. Cycle 5, Thermaplugg
        # (D6): Soak/71 a plate nobody touched (25 a run: at most 2), Zone/72 the bomb's own circle and Zone/73 its
        # blast reported, RunOut/74 the mark near others, Zone/75 a mine set off, Zone/76 its 6 yd ring reported,
        # Soak/77 the Detonator not kicked (5 a run: at most 1); the Whole Workshop (D6Hb) reported: Zone/80 mines,
        # Zone/81 moving puddles, Zone/82 and Zone/83 the lights, Zone/84 the fist, Zone/85 Justice. Every gated tag
        # takes any member, the tank included (Saturated the tank): all barred on the reference members too.
        "gated": {1: 1, 3: 1, 4: 1, 5: 1, 6: 1, 20: 1, 21: 2, 22: 1, 23: 1, 24: 1, 25: 1, 26: 1, 27: 1, 40: 1, 41: 1,
                  42: 1, 44: 1, 45: 1, 46: 1, 48: 1, 50: 1, 52: 2, 54: 2, 60: 1, 61: 1, 62: 1, 63: 1, 64: 1, 70: 1,
                  74: 1, 75: 1},
        "reported": {2, 47, 51, 53, 72, 73, 76, 80, 81, 82, 83, 84, 85},
        "cross_specs": 3,
        "references": {1: 1, 3: 1, 4: 1, 5: 1, 6: 1, 20: 1, 21: 2, 22: 1, 23: 1, 24: 1, 25: 1, 26: 1, 27: 1, 40: 1,
                       41: 1, 42: 1, 44: 1, 45: 1, 46: 1, 48: 1, 50: 1, 52: 2, 54: 2, 60: 1, 61: 1, 62: 1, 63: 1,
                       64: 1, 70: 1, 74: 1, 75: 1},
        "group": {10: 2, 11: 1, 12: 0, 43: 1, 71: 2, 77: 1},
        "cycle_ms": 60000, "default_cycles": 6,
    },
    "uldaman-shapes": {
        # Uldaman WP-G1 (rows 1-4) and WP-G2 (rows 5-11) (HANDOFF §3.9: each row gates its own boss's heroic sign-off,
        # row 11 the hard mode's load is reported); nine 60 s cycles, one boss a cycle (`--programs uldaman-shapes:9
        # --duration 540`). Cycle 0, Revelosh (D1): Spread/1 the Blue lattice, Zone/2 the Gold runes, Zone/3 the Red
        # recoil, Zone/4 a drifting Wild Spark (row 2, 25-31 live: 2, to be set on the first sweep), Soak/5 Command
        # the Shaft not kicked (2 a run: at most 1), Soak/6 a Shaft arc nobody took (6 a run: at most 1). Cycle 1, the
        # Lost Dwarves (D2): Zone/20 the tank on the outgoing dwarf (OffSpot a tick: 2), Zone/22 in Olaf's Guard at a
        # Shield Bash (a 2 s latch: 2), Zone/23 its swept floor reported, Zone/24 Volley, Zone/25 Laps, Soak/26 a play
        # call not kicked (2 a run: at most 1), Zone/27 Shield Bounce, Stack/28 out of Over the Top's shadow, Zone/29
        # its outside hit reported. Cycle 2, Ironaya (D3): Soak/40 a hammer its color did not fill (7 a run: at most
        # 2), Zone/41 the other color in a hammer, Stack/42 a carrier out of its own rune, Zone/43 the stone reported,
        # Spread/44 Wrath of Light, Zone/45 a DPS on the unmarked Conduit (OffSpot a tick: 2). Cycle 3, the Obsidian
        # Sentinel (D4): Zone/60 the Excavation hits, Zone/61 Rubble, Pit and Trench (lasting, a tick a second: 2),
        # Zone/62 the Slam and the donut, Zone/63 Splinter, Zone/64 the Glass Lance, Zone/65 an Obsidian Mirror,
        # Soak/66 Reconstitute not kicked (1 a run: at most 1), Zone/67 a DPS on a shard twin reported. Cycle 4, the
        # Ancient Stone Keeper (D5): Hide/70 a gale's first Hide, Hide/71 a veering Hide (6 a run: 2), Zone/72 the
        # storms (2), Zone/73 Scouring Sands; live only, reported: 74 the Dust Devil's tick, 75 Scouring's tank share.
        # Cycle 5, Galgann (D6): Soak/80 a fuse nobody snuffed (drill only: live a fuse is a touch Soak that never
        # posts MissedSoak, 5 a run: at most 1), group 82 the shake (live only: everyone in the cave at a blow, at
        # most 1), Zone/81 the cave-in, Zone/83 Burning Rubble (a tick a second: 2), Zone/84 a firebomb; live only,
        # reported: 85 the snuffer's burn, 86 Choking Smoke. Cycle 6, Grimlok
        # (D7): Zone/90 a field on the tank reported, Zone/91 the boss in a field (on its tank, a tick a second: 2),
        # Zone/92 a Magma landing, Zone/93 a Magma field (2), Stack/94 the Windfury Stack (2), Zone/95 an arc (2),
        # Soak/96 Chain Bolt not kicked (3 a run: at most 1), Spread/97 its spread, Zone/98 Earthen Spikes, Zone/99 a
        # DPS on the basilisk twin reported. Cycle 7, the Stone Keepers (D8): the awake Keeper's Zone/100 Trample,
        # Zone/101 Fault Line, Stack/102 Boulder; Zone/103 Core Burst; a pedestal's (a sleeper's Restless Ring or a
        # dead Keeper's echo, StoneKeepersLogic.h KeeperTags) Zone/104 Trample, Zone/105 Fault Line, Stack/106
        # Boulder. Cycle 8, Archaedas (D9): Zone/110 a
        # marcher's lane (9 a run: 2), Zone/111 a Shatterpoint, Zone/112 a Guardian (2), Zone/113 a Warder, Zone/114 a
        # crack (2), Zone/115 Tremor; the Makers' Lights' load (D9H) reported: Zone/120 a colored lane, Soak/121 a
        # hammer its color did not fill, Zone/122 the other color in a hammer, Zone/123 the Wall of Stone. Every gated
        # tag takes any member, the tank included (the swap and the drag the tank, the Windfury Stack the healer): all
        # barred on the reference members too.
        "gated": {1: 1, 2: 1, 3: 1, 4: 2, 20: 2, 22: 2, 24: 1, 25: 1, 27: 1, 28: 1, 41: 1, 42: 1, 44: 1, 45: 2,
                  60: 1, 61: 2, 62: 1, 63: 1, 64: 1, 65: 1, 70: 1, 71: 2, 72: 2, 73: 1, 81: 1, 83: 2, 84: 1, 91: 2,
                  92: 1, 93: 2, 94: 2, 95: 2, 97: 1, 98: 1, 100: 1, 101: 1, 102: 1, 103: 1, 104: 1, 105: 1, 106: 1,
                  110: 2, 111: 1, 112: 2, 113: 1, 114: 2, 115: 1},
        "reported": {23, 29, 43, 67, 74, 75, 85, 86, 90, 99, 120, 121, 122, 123},
        "cross_specs": 3,
        "references": {1: 1, 2: 1, 3: 1, 4: 2, 20: 2, 22: 2, 24: 1, 25: 1, 27: 1, 28: 1, 41: 1, 42: 1, 44: 1,
                       45: 2, 60: 1, 61: 2, 62: 1, 63: 1, 64: 1, 65: 1, 70: 1, 71: 2, 72: 2, 73: 1, 81: 1, 83: 2,
                       84: 1, 91: 2, 92: 1, 93: 2, 94: 2, 95: 2, 97: 1, 98: 1, 100: 1, 101: 1, 102: 1, 103: 1,
                       104: 1, 105: 1, 106: 1, 110: 2, 111: 1, 112: 2, 113: 1, 114: 2, 115: 1},
        "group": {5: 1, 6: 1, 26: 1, 40: 2, 66: 1, 80: 1, 82: 1, 96: 1},
        "cycle_ms": 60000, "default_cycles": 9,
    },
    "world-bosses-shapes": {
        # T1 world bosses WP-G1 (HANDOFF §3.9 rows 1-4, 6 and 7; tags in mod-boss-mechanics src/WorldBossesDrillTags.h,
        # shared with the boss Logic headers): four 60 s cycles at 20 bots (2 tanks, 4 healers, 14 DPS; `--programs
        # world-bosses-shapes:4 --duration 240 --group 20`), the 20-player counts. Cycle 0, Azuregos (W1): Stack/10
        # the Vacuum's ring reported (live the Vacuum moves the players), Zone/12 Flame Nova, Zone/14 the storms (two
        # a wave, a tick a second: 2), RunOut/15 a Living Bomb's bystander, Frontal/11 Frost Breath. Cycle 1: Zone/13
        # Implosion (the 10 / 50 donut), Soak/16 an Arcane Blast nobody kicked (8 a run-cycle, 40 a run: at most 2),
        # the storms four a wave (eight live), Frost Breath. Cycle 2, the baseline (Spread/1, Zone/2), then Lord
        # Kazzak's shuffle (W2): RunOut/50 a Mark of Kazzak's bystander, Soak/51 a Brand with fewer than four inside
        # (6 a run-cycle, 30 a run: at most 2). Cycle 3: Zone/52 a fel rift's infernal landing, Zone/53 Immolation
        # for the ranged and the healers (a tick every 2 s: 2). Every gated tag barred on the reference members too.
        "gated": {1: 1, 2: 1, 11: 1, 12: 1, 13: 1, 14: 2, 15: 1, 50: 1, 52: 1, 53: 2},
        "reported": {10},
        "cross_specs": 3,
        "references": {1: 1, 2: 1, 11: 1, 12: 1, 13: 1, 14: 2, 15: 1, 50: 1, 52: 1, 53: 2},
        "group": {16: 2, 51: 2},
        "cycle_ms": 60000, "default_cycles": 4, "groups": (20,),
    },
    "world-bosses-shapes-10": {
        # T1 world bosses WP-G1: the one `--group 10` pass for the counts (`--programs world-bosses-shapes-10:2
        # --duration 120 --group 10`), two 60 s cycles at the 10-player counts: cycle 0 Azuregos (Stack/10 reported,
        # Zone/12, Zone/14 one storm a wave, RunOut/15 one bomb, Zone/13, Soak/16 seven Blasts: 35 a run, at most 2),
        # cycle 1 Lord Kazzak (Zone/52 and Zone/53 one rift a Frenzy, RunOut/50 two Marks, Soak/51 one Brand: 15 a
        # run, at most 1). The same tags as world-bosses-shapes.
        "gated": {12: 1, 13: 1, 14: 2, 15: 1, 50: 1, 52: 1, 53: 2},
        "reported": {10},
        "cross_specs": 3,
        "references": {12: 1, 13: 1, 14: 2, 15: 1, 50: 1, 52: 1, 53: 2},
        "group": {16: 2, 51: 1},
        "cycle_ms": 60000, "default_cycles": 2, "groups": (10,),
    },
    "zul-gurub-shapes": {
        # Zul'Gurub WP-G1 (HANDOFF §3.9 rows 1-4 and 12; tags in mod-boss-mechanics src/ZulGurubDrillTags.h, shared
        # with the boss Logic headers): four 60 s cycles at 20 bots (`--programs zul-gurub-shapes:4 --duration 240
        # --group 20 --jobs 1`). Cycle 0: Spread/200 and Zone/201 the baseline, Quiet/211 a Shriek window and
        # Quiet/408 Hir'eek's (an Acted failure: a cast still running at the bar's end), Quiet/314 the Gaze (2
        # watched, 6 s of NoAttack). Cycle 1, three hunts: Search/291 a hidden point not found (D5's live tag; 3 a
        # run-cycle: at most 1), and the strikes as damage stand-ins (live, D5's are telegraph only): Stack/206
        # Ravage, RunOut/207 Scatter the Herd's bystander, Zone/208 the Pounce lane. Cycle 2: Zone/209 a prowler
        # stand-in caught the Mark (the screen posts no failure; its coverage is an INFO line). Cycle 3: Zone/267 the
        # egg ring and loose eggs (a tick a second: 2), Spread/255 the nest's Poison Shock, Zone/214 the 390 fire
        # patches (2), Spread/204 a Spread among
        # them. Reported: every live tag no G1 row posts (the boss WPs' own shapes; a drill row or a live sweep gates
        # them; WP-G2 added the wave 2 bosses' live tags, D5H-D10, and gates 323, 355, 371, 375 and 396 in its drills;
        # W2-SETUP added D10H's 410, 411, 424).
        # Every gated tag barred on the reference members too. To be set on the first sweep.
        "gated": {200: 1, 201: 1, 204: 1, 206: 1, 207: 1, 208: 1, 209: 1, 211: 1, 214: 2, 255: 1, 267: 2, 314: 1,
                  408: 1},
        "reported": {212, 219, 221, 228, 232, 233, 234, 237, 238, 241, 242, 245, 246, 247, 248, 253, 258, 260, 265, 270,
                     273, 275, 280, 281, 284, 287, 288, 289, 292, 293, 294, 295, 299, 300, 301,
                     305, 308, 309, 315, 316, 321, 323, 324, 325, 330, 333, 334, 336, 338, 339, 340, 345, 346, 351,
                     353, 355, 358, 359, 361, 362, 367, 369, 371, 372, 374, 375, 376, 394, 396, 398,
                     410, 411, 424},
        "cross_specs": 3,
        "references": {200: 1, 201: 1, 204: 1, 206: 1, 207: 1, 208: 1, 209: 1, 211: 1, 214: 2, 255: 1, 267: 2,
                       314: 1, 408: 1},
        "group": {291: 1},
        "cycle_ms": 60000, "default_cycles": 4, "groups": (20,),
    },
    "zul-gurub-shapes-10": {
        # Zul'Gurub WP-G1: the same four cycles at the 10-player counts (`--programs zul-gurub-shapes-10:4 --duration
        # 240 --group 10`): no baseline, 1 watched in the Gaze, a screen of 3, 5 loose eggs, 2
        # Spreads, 98 fire patches. The same tags and bars as zul-gurub-shapes.
        "gated": {204: 1, 206: 1, 207: 1, 208: 1, 209: 1, 211: 1, 214: 2, 255: 1, 267: 2, 314: 1, 408: 1},
        "reported": {212, 219, 221, 228, 232, 233, 234, 237, 238, 241, 242, 245, 246, 247, 248, 253, 258, 260, 265, 270,
                     273, 275, 280, 281, 284, 287, 288, 289, 292, 293, 294, 295, 299, 300, 301,
                     305, 308, 309, 315, 316, 321, 323, 324, 325, 330, 333, 334, 336, 338, 339, 340, 345, 346, 351,
                     353, 355, 358, 359, 361, 362, 367, 369, 371, 372, 374, 375, 376, 394, 396, 398,
                     410, 411, 424},
        "cross_specs": 3,
        "references": {204: 1, 206: 1, 207: 1, 208: 1, 209: 1, 211: 1, 214: 2, 255: 1, 267: 2, 314: 1, 408: 1},
        "group": {291: 1},
        "cycle_ms": 60000, "default_cycles": 4, "groups": (10,),
    },
    "zul-gurub-together": {
        # Zul'Gurub WP-G1, §3.9 row 8 (TK1, HK16): a descriptor program drill (MechanicDescriptorDrills.h, not a
        # MechanicDrill.h Def): three Drill Adds killed together, leveled within 10% and held at a 3% floor. Its
        # watcher posts group failures only: Zone/202 a held add that lost health or died while the others still
        # held (a poll every 0.5 s: at most 2 a run), Zone/430 the three died more than 10 s apart (at most 1). One
        # run is 40 s plus the 4 s program gap (cycle_ms); any group size (the three adds are fixed).
        "gated": {}, "reported": set(), "cross_specs": None, "references": {},
        "group": {202: 2, 430: 1},
        "cycle_ms": 44000, "default_cycles": 1, "groups": (10, 20),
    },
    "zul-gurub-shapes-2": {
        # Zul'Gurub WP-G2 (HANDOFF §3.9 rows 5, 11, 13, 14, 15; tags in ZulGurubDrillTags.h): three 60 s cycles at 20
        # bots (`--programs zul-gurub-shapes-2:3 --duration 180 --group 20 --jobs 1`). Cycle 0, row 5: Pools/396 (D10's
        # live ledger key) a soaker in no pool in a drink's window (MissedStack) or a player in a pool out of it (Hit),
        # three drinks (2). Cycle 1: Zone/432 the pledge dropped early (Acted) or kept 2 s late (Hit); Stack/355 a Lucid
        # not within 3 yd of a sleeper at its Stack (three visits). Cycle 2: Zone/433 a member off the cone floe in a
        # flood (a tick a second: 2), Spot/323 the runner not at its spot, Zone/431 a chaser caught the runner. Every
        # gated tag barred on the reference members too. To be set on the first sweep.
        "gated": {323: 1, 355: 1, 396: 2, 431: 1, 432: 1, 433: 2},
        "reported": set(),
        "cross_specs": 3,
        "references": {323: 1, 355: 1, 396: 2, 431: 1, 432: 1, 433: 2},
        "group": {},
        "cycle_ms": 60000, "default_cycles": 3, "groups": (20,),
    },
    "zul-gurub-shapes-2-10": {
        # Zul'Gurub WP-G2: the same three cycles at the 10-player counts (`--programs zul-gurub-shapes-2-10:3
        # --duration 180 --group 10`): one Mark and two pools, two Lucid and two sleepers. The same tags and bars.
        "gated": {323: 1, 355: 1, 396: 2, 431: 1, 432: 1, 433: 2},
        "reported": set(),
        "cross_specs": 3,
        "references": {323: 1, 355: 1, 396: 2, 431: 1, 432: 1, 433: 2},
        "group": {},
        "cycle_ms": 60000, "default_cycles": 3, "groups": (10,),
    },
    "zul-gurub-killspot": {
        # Zul'Gurub WP-G2, §3.9 row 6 (HK2): a descriptor program drill: two Drill Adds for the assist tank, each
        # parked on its own clean kill spot (`killspot ... add=300405 auto=1`), the bots held at 40% off it. Its
        # ledger posts a group Pools/396 (D10's live key) per add that dies off its spot (OffSpot) or in a pool (Hit):
        # at most 1 a run. One run is 36 s plus the 4 s program gap; any group size.
        "gated": {}, "reported": set(), "cross_specs": None, "references": {},
        "group": {396: 1},
        "cycle_ms": 40000, "default_cycles": 1, "groups": (10, 20),
    },
    "zul-gurub-pass": {
        # Zul'Gurub WP-G2, §3.9 row 7 (JD1, JD6): a descriptor program drill: Marked passed at raid size, the hexed
        # tank (Taunt Swap (drill)) first; whoever holds it walks to three named spots: Spot/371 and Spot/375 a holder
        # not on its spot at the end of its 8 s (per spec run: at most 1 each). The pass itself is judged by the
        # index's descriptor counters. One run is 40 s plus the 4 s program gap; either group size.
        "gated": {371: 1, 375: 1}, "reported": set(), "cross_specs": 3, "references": {371: 1, 375: 1},
        "group": {},
        "cycle_ms": 44000, "default_cycles": 1, "groups": (10, 20),
    },
    "stockade-shapes": {
        # Stormwind Stockade WP-G1 (HANDOFF §3.9 rows 1-7, §7 #34 A: each row gates only its own boss's heroic
        # sign-off; tags in mod-boss-mechanics src/MechanicDrill.h kStkTag*, 450-479): seven 60 s cycles, one boss a
        # cycle (`--programs stockade-shapes:7 --duration 420`). Cycle 0, Targorr: Zone/450 the Chop lane, Zone/451
        # the chained Chops inside an Execution, Soak/452 the shielded part kicked or cut (a do-not-kick bar: 15 a run,
        # at most 1), Soak/453 the part after the break nobody kicked (15 a run: at most 2). Cycle 1, Bruegal: Stack/454
        # the cuffed carrier outside 8 yd (a tick a second: 2), Zone/455 the Haymaker. Cycle 2, the heroic chain:
        # Stack/456 a link at 8, 6 or 5 yd (2), Zone/458 the Haymaker pairs; the 4 yd stage reported (Stack/457,
        # Zone/459). Cycle 3, Dextren: Soak/460 a Risen reached the guards (45 a run: at most 3), Zone/461 Grave Dust.
        # Cycle 4, Kam: Soak/462 a spark reached its keg (45 a run: 3), Zone/463 a trail strip (a tick a second: 2),
        # Zone/464 the bombs, Soak/465 a lit spark (10 a run: 1), Zone/479 a spark's 8 yd keg blast (KD2, R-1-B m-5:
        # reported, since a drill circle cannot be canceled by the stamp as the live one is). Cycle 5, Hamhock:
        # Soak/466 a guard nobody caught (30 a run: 2), Zone/467 a body, Spread/468 and Spread/469 the 8 yd and
        # per-player Static spreads (2). Cycle 6, Bazil in the hall: Zone/470 the smoke (2), Zone/471 the boss in a
        # cloud on his tank (a tick a second: 2), Zone/472 the marks, Zone/473 the Flurry. Every gated pool takes any
        # member, the tank included: barred on the reference members too. To be set on the first sweep.
        "gated": {450: 1, 451: 1, 454: 2, 455: 1, 456: 2, 458: 1, 461: 1, 463: 2, 464: 1, 467: 1, 468: 2, 469: 2,
                  470: 2, 471: 2, 472: 1, 473: 1},
        "reported": {457, 459, 479},
        "cross_specs": 3,
        "references": {450: 1, 451: 1, 454: 2, 455: 1, 456: 2, 458: 1, 461: 1, 463: 2, 464: 1, 467: 1, 468: 2,
                       469: 2, 470: 2, 471: 2, 472: 1, 473: 1},
        "group": {452: 1, 453: 2, 460: 3, 462: 3, 465: 1, 466: 2},
        "cycle_ms": 60000, "default_cycles": 7,
    },
    "stockade-risen": {
        # Stormwind Stockade WP-G1, §3.9 row 4 (DW1): a descriptor program drill: Drill Adds above the dummy in waves
        # of two, three and four, each gone after 13 s. No ledger tag: judged by the index's descriptor counters
        # (msLowerTarget, focusSwitches), so it gates nothing here. One run is 60 s plus the 4 s program gap.
        "gated": {}, "reported": set(), "cross_specs": None, "references": {}, "group": {},
        "cycle_ms": 64000, "default_cycles": 1,
    },
    "stockade-duels": {
        # Stormwind Stockade WP-G1, §3.9 row 8 (the hard mode, reported): a descriptor program drill: a stream of Drill
        # Adds above the dummy, then Lights Out (`stockade-lights`: one lantern a player, Stack/474 a member out of
        # its lantern; Frontal/475 the Flurry, no damage on the dummy) with four Drill Copies on the frontal protect
        # list. Reported only. One run is 60 s plus the 4 s program gap.
        "gated": {}, "reported": {474, 475}, "cross_specs": None, "references": {}, "group": {},
        "cycle_ms": 64000, "default_cycles": 1,
    },
    "dire-maul-east-shapes": {
        # Dire Maul WP G1-E (HANDOFF §3.9 rows 1-4; tags in mod-boss-mechanics src/MechanicDrill.h kDmeTag*, 480-509):
        # five 60 s cycles (`--programs dire-maul-east-shapes:5 --duration 300`). Cycle 0, Zevrim heroic: Zone/480 a
        # pool tick (2), Zone/481 a root lane through a non-tank, Zone/483 a Bloodroot wall tick (2), Zone/484 the
        # stand-in fed in a pool (OffSpot on its tank, a tick a second: 2); Zone/482 the tank's own lane is reported
        # (FF flag 20: the parked tank eats it by design). Cycle 1, Hydrospawn: Soak/486 a normal spout short (3 a run:
        # at most 1), Zone/487 the normal wave, Zone/488 the geysers, Zone/489 Riptide, Soak/490 a heroic one-seat
        # spout short (25 a run: 2), Zone/491 a heroic wave; HoldStill/492 a rider moving in its flight (the launch's
        # stand-in) is reported. Cycle 2, Lethtendris: Spread/493 the ranged Spread (a tick a second: 2), Zone/494 Blast
        # Wave at the Web, Zone/495 her within 15 yd of the Web (OffSpot on her tank, a tick a second: 2); 496 the Park
        # donut nobody is eligible for. Cycles 3 and 4, Alzzin's hard mode: reported only (498-504). Every gated pool
        # takes any member, the tank included: barred on the reference members too. To be set on the first sweep.
        "gated": {480: 2, 481: 1, 483: 2, 484: 2, 487: 1, 488: 1, 489: 1, 491: 1, 493: 2, 494: 1, 495: 2},
        "reported": {482, 492, 496, 498, 499, 500, 501, 502, 503, 504},
        "cross_specs": 3,
        "references": {480: 2, 481: 1, 483: 2, 484: 2, 487: 1, 488: 1, 489: 1, 491: 1, 493: 2, 494: 1, 495: 2},
        "group": {486: 1, 490: 2},
        "cycle_ms": 60000, "default_cycles": 5,
    },
    "dire-maul-pimgib": {
        # Dire Maul WP G1-E, §3.9 row 3 (Lethtendris LT1, LT5): a descriptor program drill: one Drill Add ignored for
        # 20 s (phase 1), then the DPS's first target for 20 s (phase 2). No ledger tag: judged by the index's
        # descriptor counters, so it gates nothing here. One run is 40 s plus the 4 s program gap.
        "gated": {}, "reported": set(), "cross_specs": None, "references": {}, "group": {},
        "cycle_ms": 44000, "default_cycles": 1,
    },
    "dire-maul-west-shapes": {
        # Dire Maul WP G1-W (HANDOFF §3.9 rows 5-9; tags in mod-boss-mechanics src/MechanicDrill.h kDmwTag*, 510-549):
        # five 60 s cycles (`--programs dire-maul-west-shapes:5 --duration 300`). Cycle 0, Tendris heroic: Zone/511
        # Trample, Zone/512 Entangle, Zone/513 the Protector's Trample, Soak/514 a one-seat seed short (12 a run, held
        # 2 s: 2); Zone/510 the bed's Park circle nobody is eligible for is reported (it never posts). Cycle 1,
        # Illyanna: Zone/520 a trap set off, Zone/521 Sic 'Em, Zone/522 Volley (a tick a second: 2), Zone/523 Ferra's
        # charge (any member, the tank too). Cycle 2, Kalendris: Spread/528 the Spread on the ranged and healers (a tick
        # a second: 2), Zone/529 a Pain jump (a member within 12 yd of a carrier), Stack/530 a carrier outside 10 yd of
        # him (a tick: 2). Cycle 3, the Prince: Soak/536 a stream short (5 a run, held 5 s: 2), Quiet/537 Counterspell,
        # Zone/538 Flame Sweep (a cone that hits the tank too, R2 B), Zone/539 Frost Lance (through his tank: the tank
        # sidesteps), Zone/540 Arcane Step. Cycle 4, Immol'thar's hard mode: reported only (544-547). To be set on the
        # first sweep.
        "gated": {511: 1, 512: 1, 513: 1, 520: 1, 521: 1, 522: 2, 523: 1, 528: 2, 529: 1, 530: 2, 537: 1, 538: 1,
                  539: 1, 540: 1},
        "reported": {510, 544, 545, 546, 547},
        "cross_specs": 3,
        "references": {511: 1, 512: 1, 513: 1, 520: 1, 521: 1, 522: 2, 523: 1, 528: 2, 529: 1, 530: 2, 537: 1,
                       538: 1, 539: 1, 540: 1},
        "group": {514: 2, 536: 2},
        "cycle_ms": 60000, "default_cycles": 5,
    },
    "dire-maul-die-together": {
        # Dire Maul WP G1-W, §3.9 row 6 (Illyanna IR11 heroic Die Together; F42): a descriptor program drill: a Drill
        # Add (Ferra) and a Drill Caster (Illyanna) on the plain order for 4 s (phase 1), then a kill-together group
        # leveled within 10% and evened at 2% (phase 2) for 30 s. No ledger tag: judged by the index's descriptor
        # counters, so it gates nothing here. One run is 34 s plus the 4 s program gap.
        "gated": {}, "reported": set(), "cross_specs": None, "references": {}, "group": {},
        "cycle_ms": 38000, "default_cycles": 1,
    },
    "dire-maul-kalendris": {
        # Dire Maul WP G1-W, §3.9 row 7 (Kalendris MK1, MK4, MK8 heroic; F44, F46): a descriptor program drill: Magic
        # Affliction (the Pain) on two members every 12 s, its dispel held near a Pain-free player (phase 1), always
        # (phase 2, Shadowform) and away from the Magister (phase 3, a Drill Add the weapon users take while the spell
        # users stay on the owner). No ledger tag: judged by the index's descriptor counters. 48 s plus the 4 s gap.
        "gated": {}, "reported": set(), "cross_specs": None, "references": {}, "group": {},
        "cycle_ms": 52000, "default_cycles": 1,
    },
    "dire-maul-north-shapes": {
        # Dire Maul WP G1-N (HANDOFF §3.9 rows 10-16; tags in mod-boss-mechanics src/MechanicDrill.h kDmnTag*,
        # 550-639): eight 60 s cycles (`--programs dire-maul-north-shapes:8 --duration 480`). Cycle 0, Mol'dar heroic:
        # Zone/550 the Door (a judge, a tick a second: 2), Zone/551 Shield Charge, Zone/552 the chained lanes, Hide/553
        # the marked player outside a pillar's shadow, Zone/554 Shield Bash. Cycle 1, Kreeg: Soak/558 a mug short (8 a
        # run: 2), Zone/559 Booze Spit, Zone/560 Whirlwind, RunOut/561 Volatile Rum, Zone/562 the Firewater puddle and
        # Zone/563 the lit Spit (ticks: 2). Cycle 2, Fengus: Zone/568 a catch on the chased (ticks: 2), Zone/569 Shield
        # Charge. Cycle 3, Slip'kik: Zone/576, 577, 579 a trap set off, Zone/578 the fire patch and Zone/580 a wire
        # (ticks: 2), Zone/581 Shield Charge, Zone/583 the Yank's line through a trap or wire (the judge; the drawn
        # Yank Zone/582 is reported), Zone/584 Gotcha. Cycle 4, Kromcrush: Zone/588 Smash 'Em, Zone/589 Flamestrike,
        # Zone/590 Mortal Cleave, Zone/591 the little one caught (ticks: 2), Zone/592 a Reaver's Cleave, Zone/593 a
        # Shout, Zone/594 the patch (ticks: 2), Cast/595 an order nobody kicked (3 a run: 1). Cycle 5, Gordok:
        # Zone/600-602, Zone/603 the patch (ticks: 2), Zone/604-609 the tag team beats, RunOut/611 the Pain burst,
        # Spread/612 the tag team's Spread (ticks: 2), Cast/613 a set-up nobody kicked (2 a run: 1). Cycles 6 and 7,
        # Da Court (the King's hard mode): reported only (616-636). 610 is live only. To be set on the first sweep.
        "gated": {550: 2, 551: 1, 552: 1, 553: 1, 554: 1, 559: 1, 560: 1, 561: 1, 562: 2, 563: 2, 568: 2, 569: 1,
                  576: 1, 577: 1, 578: 2, 579: 1, 580: 2, 581: 1, 583: 1, 584: 1, 588: 1, 589: 1, 590: 1, 591: 2,
                  592: 1, 593: 1, 594: 2, 600: 1, 601: 1, 602: 1, 603: 2, 604: 1, 605: 1, 606: 1, 607: 1, 608: 1,
                  609: 1, 611: 1, 612: 2},
        "reported": {582, 616, 617, 618, 619, 620, 621, 622, 623, 624, 625, 626, 627, 628, 629, 630, 631, 632, 633,
                     634, 635, 636},
        "cross_specs": 3,
        "references": {550: 2, 551: 1, 552: 1, 553: 1, 554: 1, 559: 1, 560: 1, 561: 1, 562: 2, 563: 2, 568: 2,
                       569: 1, 576: 1, 577: 1, 578: 2, 579: 1, 580: 2, 581: 1, 583: 1, 584: 1, 588: 1, 589: 1,
                       590: 1, 591: 2, 592: 1, 593: 1, 594: 2, 600: 1, 601: 1, 602: 1, 603: 2, 604: 1, 605: 1,
                       606: 1, 607: 1, 608: 1, 609: 1, 611: 1, 612: 2},
        "group": {558: 2, 595: 1, 613: 1},
        "cycle_ms": 60000, "default_cycles": 8,
    },
    "dire-maul-kromcrush": {
        # Dire Maul WP G1-N, §3.9 row 14 (Kromcrush CK1, CK2, CK7 heroic; F76): a descriptor program drill: a Drill
        # Caster (Kromcrush) and squad Drill Adds, the squads first (phase 1), then the 12% hold (phase 2: he is held
        # while a squad member stands within 60 yd). No ledger tag: judged by the index's descriptor counters, so it
        # gates nothing here. One run is 48 s plus the 4 s program gap.
        "gated": {}, "reported": set(), "cross_specs": None, "references": {}, "group": {},
        "cycle_ms": 52000, "default_cycles": 1,
    },
    "wailing-caverns-shapes": {
        # Wailing Caverns WPs G1-A and G1-B (HANDOFF §3.9 rows 1-10; tags in mod-boss-mechanics src/MechanicDrill.h
        # kWcTag* and kDreamTag*, 640-739): ten 60 s cycles (`--programs wailing-caverns-shapes:10 --duration 600`).
        # Cycles 0-1, row 1 (the phased bot): a two-place portal, then a one-place one; four places (three bots may go
        # in a group of five), then everyone at once. Zone/640 a named bot not through the portal, Zone/641 a
        # dream-only circle on a dreamer, Soak/642 the one-seat dream Soak short (2 a run: 1), Zone/643 a dreamer woken
        # by its timer (the dream object not held), Zone/644 an awake-only circle on the waking, Zone/646 a bot's
        # helpful cast check at a member in another phase (a healer picking a dreamer, PB-W1: 0), Zone/647 a dreamer's
        # combat with the stand-in lost on a dungeon map (0), Zone/649 a bot the portal rule forbids taking a place (0).
        # Reported: Zone/645 a harmful cast check at a unit in another phase and Zone/648 the combat lost on an
        # open-world map (the sim and the dummy: the core's 15 s range check ends it). The judges 645-649 post for
        # every row's dream steps, once per player a step.
        # Cycles 2-9, rows 2-10 (one heroic fight a cycle; rows 9 and 10 share cycle 9; the boss tags of D1 650-657,
        # D2 660-664, D3 670-677, D4 680-688, D5 690-699, D7 700-705 and D8 710-714; D9 and D9H provisional):
        # cycle 2 Anacondra: Zone/650 Sow, Zone/651 and 652 the awake and dream patches (ticks: 2), Soak/654 a seed
        # short (12 a run: 3), Zone/655 a sprout, Zone/657 the portal; cycle 3 Kresh: Zone/660 the first lane, 661 a
        # Ricochet leg, 662 the churn (ticks: 2), 663 Righting Spin (664 the baiter's carried line: reported); cycle 4
        # Cobrahn: Zone/670 the dream lane, 671 the waking shimmer, 676 the door, 678 the crossing back late (679 the
        # one-world kill order: reported); cycle 5 Pythas: Zone/680 a storm circle, 681 a dream-only one and 682
        # charged ground (2 each), 683 the clap, Bait 684 the leap, 685 the Eye, 686 the overload, 687 the rod late,
        # 688 the portal; cycle 6 Skum: 690 Stampede, 691 the pool (ticks: 2), 692
        # the stalactite, Spread/693 Chained Bolt, Stack/696 a drain trip off its stalagmite (ticks: 2), 698 the Live
        # Floor (ticks: 2), Zone/699 the tank walking while Skum runs (leash ticks; D5's risk; 697 the park circle:
        # reported); cycle 7 Serpentis: 700-702 Kill Command's cone, pounce and lane, 703 the soothe late, 704 the
        # portal, Cast/706 Healing Touch nobody kicked (2 a run: 1; 707 the flipping kill order: reported); cycle 8
        # Verdan: 710 Slam,
        # 711 Earthshaker, 712 the vines, OffSpot 713 a vine Spot and 714 the tank's aim Spot; cycle 9 Mutanus: Zone/720
        # the tank in a keep-away circle and OffSpot/721 the stand-in in one (ticks: 2), 722 the portal, 723 the thorns
        # late, 724 Thundercrack, Gaze/725 Terrify, 726 the dream lunge; then row 10 (the swallow, reported: 730-735,
        # 739). Needs the deploy (spell 219440). To be set on the first sweep.
        "gated": {640: 1, 641: 1, 643: 1, 644: 1, 646: 0, 647: 0, 649: 0,
                  650: 1, 651: 2, 652: 2, 655: 1, 657: 1, 660: 1, 661: 1, 662: 2, 663: 1,
                  670: 1, 671: 1, 676: 1, 678: 1, 680: 2, 681: 2, 682: 2, 683: 1, 684: 1, 685: 1, 686: 1, 687: 1,
                  688: 1,
                  690: 1, 691: 2, 692: 1, 693: 1, 696: 2, 698: 2, 699: 1, 700: 1, 701: 1, 702: 1, 703: 1, 704: 1,
                  710: 1, 711: 1, 712: 1, 713: 1, 714: 1, 720: 2, 721: 2, 722: 1, 723: 1, 724: 1, 725: 1, 726: 1},
        "reported": {645, 648, 664, 679, 697, 707, 730, 731, 732, 733, 734, 735, 739},
        "cross_specs": 3,
        "references": {640: 1, 641: 1, 643: 1, 644: 1, 646: 0, 647: 0, 649: 0,
                       650: 1, 651: 2, 652: 2, 655: 1, 657: 1, 660: 1, 661: 1, 662: 2, 663: 1,
                       670: 1, 671: 1, 676: 1, 678: 1, 680: 2, 681: 2, 682: 2, 683: 1, 684: 1, 685: 1, 686: 1,
                       687: 1, 688: 1, 690: 1, 691: 2, 692: 1, 693: 1, 696: 2, 698: 2, 699: 1, 700: 1, 701: 1, 702: 1,
                       703: 1, 704: 1, 710: 1, 711: 1, 712: 1, 713: 1, 714: 1, 720: 2, 721: 2, 722: 1, 723: 1,
                       724: 1, 725: 1, 726: 1},
        "group": {642: 1, 654: 3, 706: 1},
        "cycle_ms": 60000, "default_cycles": 10,
    },
    "razorfen-kraul-shapes": {
        # Razorfen Kraul WP G1 (HANDOFF §3.9 rows 1-11; tags in mod-boss-mechanics src/MechanicDrill.h kRfkTag*,
        # 750-859; 740-749 are S0's and KT's shared block): ten 60 s cycles (`--programs razorfen-kraul-shapes:10
        # --duration 600`), one row a cycle, rows 10 and 11 sharing cycle 9. Cycle 0 Roogug heroic: Zone/751 a
        # burning pool (ticks: 2), Spread/754 the Spread before a Pour, 755 a slick lit under a player, 756 the chain
        # lit by touch, 757 the Belch that crosses it (Cast/752 a do-not-kick Spark cut and Cast/753 a Spark nobody
        # kicked: group); cycle 1 the Belch kept off live slicks by per-cast Avoid circles (§7 #9 A): 760 the cone,
        # OffSpot/761 its judge=clear (the cone over a live slick); cycle 2 Jargba: OffSpot/770 a DPS on a body and
        # 771 a body loose on a non-tank (ticks: 2), 772 Might, 773 Fury, 775 Aim (Cast/774 Mending and Soak/776
        # Reclaim: group); cycle 3 Aggem: Spread/780 Thorns (ticks: 2), 781 the boar's lane, Stack/782 a carrier off
        # the dazed boar; cycle 4 Ramtusk: 790 the Berserker's catch, 791 Spear Throw, 792 Thunderclap (Cast/793 the
        # Reclaim cast cut and Soak/795 the banner not retaken: group); cycle 5 Halmgar: 802 the Ground Slam (the
        # totem standing, 801: group, 5 a run: 2); cycle 6 Agathelos: Soaks 810-813 Gore and Tusk Sweep (group);
        # cycle 7 the Blind Hunter: HoldStill/820 strict (Cast/821 the Screech cut: group); cycle 8 Charlga: 831
        # Purity (Soak/830 a pool and Cast/832 Chain Bolt: group); cycle 9 rows 10 and 11: Zone/840 a stain (ticks:
        # 2), 842 Stir the Blood, 843 Purity. Reported: 750 and 762 the unlit slicks (pct=0), 794 the charge (nobody
        # passes in this drill), 800 the slow taken off early, 833 the human-only pool, 850-852 row 11 (the hard
        # mode's allies). Every tag is G1's proposal until the boss WPs register the same numbers (LESSONS rule 29).
        # To be set on the first sweep.
        "gated": {751: 2, 754: 1, 755: 1, 756: 1, 757: 1, 760: 1, 761: 1, 770: 2, 771: 2, 772: 1, 773: 1, 775: 1,
                  780: 2, 781: 1, 782: 1, 790: 1, 791: 1, 792: 1, 802: 1, 820: 1, 831: 1, 840: 2, 842: 1, 843: 1},
        "reported": {750, 762, 794, 800, 833, 850, 851, 852},
        "cross_specs": 3,
        "references": {751: 2, 754: 1, 755: 1, 756: 1, 757: 1, 760: 1, 761: 1, 770: 2, 771: 2, 772: 1, 773: 1,
                       775: 1, 780: 2, 781: 1, 782: 1, 790: 1, 791: 1, 792: 1, 802: 1, 820: 1, 831: 1, 840: 2, 842: 1,
                       843: 1},
        "group": {752: 1, 753: 1, 774: 1, 776: 1, 793: 1, 795: 1, 801: 2, 810: 1, 811: 1, 812: 1, 813: 1, 821: 1,
                  830: 1, 832: 1},
        "cycle_ms": 60000, "default_cycles": 10,
    },
    "blackfathom-deeps-shapes": {
        # Blackfathom Deeps G1 (HANDOFF §3.9 rows 2-11; tags in mod-boss-mechanics src/MechanicDrill.h kBfdTag*,
        # 900-1049): ten 60 s cycles (`--programs blackfathom-deeps-shapes:10 --duration 600`), one row a cycle. Row 1
        # (Baron's rocks, 900-905) is `blackfathom-deeps-rocks`, a GM drill on map 48 only (the sweep cannot stand
        # there: one instance a member), and row 9's depth part (1012-1029) has no drill line (BM-B2 adds no key).
        # Cycle 0 Ghamoo-ra: 920 the turning Spout (a line light, Lethal for the bots), Zone/922 Shell Spin (ticks:
        # 2), 923 Geysers in the orbit band, Zone/925 a dropped orb (ticks: 2); cycle 1 heroic: 927 the Spout,
        # Zone/930 an orb dropped at the band's edge (ticks: 2); cycle 2 Sarevess: Spread/940 Cold Arrows, 942 and 943
        # the forked lines (normal and heroic), 944 a tornado link (live length), 945 a tornado (ticks: 2); cycle 3
        # Gelihast: 960 and 961 the March (two gaps), 962 Hurl Spear; cycle 4: 968 the Puffer (the Oracle 966, its
        # Mending Cast/967, the net 964 and the Puffer's body 969: group); cycle 5 Lorgus: 980 Overload (the totem
        # 981 and the casts 982, 983: group); cycle 6 Kelris: 1000 the Dream (its light), 1003 the Waking Nightmare
        # (Cast/1004 Mind Blast and Soak/1005 the awake seat: group); cycle 7 Serra'kis on flat ground: 1010 the
        # rush, 1011 Thrash (ticks: 2); cycle 8 Aku'mai: 1030 the Blast cone, 1032 Spit (Soak/1031 the pools: group);
        # cycle 9 The Void: Zone/1043 Void Spit (ticks: 2; the Voidspawn 1041 and Cast/1042: group). Reported: Zone/645
        # and Zone/648, the dream step's fixed judges Kelris's rows post on open ground (as WC's row 1), 921 and
        # 928 the Spouts' floors, 924 and 929 the orb carriers (pct=0), 941 the rods (pct=0), 963 the net (a root),
        # 965 the Muckdwellers, 1001 the dream job, 1002 the nightmares (a touch), 1033 the park, 1034 the dark pool,
        # 1040 the Voidspawn's walk. Every tag is G1's proposal until the boss WPs register the same numbers (LESSONS
        # rule 29). To be set on the first sweep.
        "gated": {920: 1, 922: 2, 923: 1, 925: 2, 927: 1, 930: 2, 940: 1, 942: 1, 943: 1, 944: 1, 945: 2, 960: 1,
                  961: 1, 962: 1, 968: 1, 980: 1, 1000: 1, 1003: 1, 1010: 1, 1011: 2, 1030: 1, 1032: 1, 1043: 2},
        "reported": {645, 648, 921, 924, 928, 929, 941, 963, 965, 1001, 1002, 1033, 1034, 1040},
        "cross_specs": 3,
        "references": {920: 1, 922: 2, 923: 1, 925: 2, 927: 1, 930: 2, 940: 1, 942: 1, 943: 1, 944: 1, 945: 2,
                       960: 1, 961: 1, 962: 1, 968: 1, 980: 1, 1000: 1, 1003: 1, 1010: 1, 1011: 2, 1030: 1, 1032: 1,
                       1043: 2},
        "group": {964: 1, 966: 1, 967: 1, 969: 1, 981: 1, 982: 1, 983: 1, 1004: 1, 1005: 1, 1031: 1, 1041: 1,
                  1042: 1},
        "cycle_ms": 60000, "default_cycles": 10,
    },
    "razorfen-downs-shapes": {
        # Razorfen Downs G1 (HANDOFF §3.9 rows 1-8; tags in mod-boss-mechanics src/MechanicDrill.h kRfdTag*,
        # 1050-1199): eight 60 s cycles (`--programs razorfen-downs-shapes:8 --duration 480`), one row a cycle, on flat
        # ground (the sweep cannot stand on map 129: one instance a member). Cycle 0 the Idol's waves: 1060 Flame Spit,
        # Zone/1061 the fat (ticks: 2), 1062 Flame Strike (Cast/1063 the Strike kick and the wave bodies 1064: group);
        # cycle 1: 1065 the Breath, 1066 Meat Hook, 1068 Cleaver on the Chef, 1069 Putrid Belch (1067 a DPS on the
        # Chef's body: reported); cycle 2 heroic: 1074 the spits, 1075 the Breath, Zone/1076 the fat (ticks: 2; the
        # Patron crawls 1070, Cast/1071 Bloodlust, Cast/1072 Stoke and the Captain 1073: group); cycle 3 Tuten'kash:
        # 1084 Pounce, 1085 Web Spray, 1090 the flood (Cast/1087 Spin and the bodies 1088: group); cycle 4 Mordresh:
        # 1101 Fireball, 1102 Fire Nova, 1104 Bone Burst (the Flaming 1103 and Cast/1106: group); cycle 5 Glutton:
        # 1122 Bile, Zone/1124 its pool (ticks: 2), 1125 Gore, 1126 Frost Breath, 1127 Venom Spit; cycle 6 Amnennar:
        # 1150 and 1151 the novas, 1152 the storm's catch, Zone/1153 Death and Decay (ticks: 2; Cast/1154 Frostbolt
        # and Cast/1155 Shadow Bolt: group); cycle 7 the Long Cold's ramp: Zone/1170 a storm (ticks: 2), 1171 and
        # 1172 the novas. Reported: 1067, the strands 1080, 1081 and 1086 (a touch is a tug, pct=0), the bait 1082
        # and its judge 1083, the meet 1089, the skeletons 1100, the park 1105, the corpses 1120, the park 1121, the
        # Bile judge 1123 (a wall is allowed), the straggler leash 1173. Every tag is G1's proposal until the boss
        # WPs register the same numbers (LESSONS rule 29). To be set on the first sweep.
        "gated": {1060: 1, 1061: 2, 1062: 1, 1065: 1, 1066: 1, 1068: 1, 1069: 1, 1074: 1, 1075: 1, 1076: 2,
                  1084: 1, 1085: 1, 1090: 1, 1101: 1, 1102: 1, 1104: 1, 1122: 1, 1124: 2, 1125: 1, 1126: 1, 1127: 1,
                  1150: 1, 1151: 1, 1152: 1, 1153: 2, 1170: 2, 1171: 1, 1172: 1},
        "reported": {1067, 1080, 1081, 1082, 1083, 1086, 1089, 1100, 1105, 1120, 1121, 1123, 1173},
        "cross_specs": 3,
        "references": {1060: 1, 1061: 2, 1062: 1, 1065: 1, 1066: 1, 1068: 1, 1069: 1, 1074: 1, 1075: 1, 1076: 2,
                       1084: 1, 1085: 1, 1090: 1, 1101: 1, 1102: 1, 1104: 1, 1122: 1, 1124: 2, 1125: 1, 1126: 1,
                       1127: 1, 1150: 1, 1151: 1, 1152: 1, 1153: 2, 1170: 2, 1171: 1, 1172: 1},
        "group": {1063: 1, 1064: 1, 1070: 1, 1071: 1, 1072: 1, 1073: 1, 1087: 1, 1088: 1, 1103: 1, 1106: 1,
                  1154: 1, 1155: 1},
        "cycle_ms": 60000, "default_cycles": 8,
    },
    "maraudon-shapes": {
        # Maraudon G1 (HANDOFF §3.9 rows 1-9; tags in mod-boss-mechanics src/MechanicDrill.h kMaraTag*, 1200-1399, 20
        # a boss; row 10, Mother of the Centaur 1380-1399, is the GM drill `maraudon-mother`: no bar, bots never fight
        # the hard mode): nine 60 s cycles (`--programs maraudon-shapes:9 --duration 540`), one row a cycle, on flat
        # ground (the sweep cannot stand on map 349: one instance a member), normal shapes first and the heroic ones
        # from 30 s at the heroic numbers (sign-off at 60). One tag per mechanic on both difficulties. Cycle 0
        # Noxxion: 1200 Shed, 1201 Rupture, Zone/1202 a puddle (ticks: 2; the Spawn crawls 1203 and the re-formed
        # 1204: group); cycle 1 Razorlash: 1220 Lash, Zone/1221 a hedge (ticks: 2), 1222 Reap (the Hedgeroot 1223:
        # group); cycle 2 Vyletongue: Zone/1240 a cloud (ticks: 2), 1242 an image's pop, 1243 Ambush, Zone/1244 the
        # Backstab ring (ticks: 2; Soak/1241 a Barrage shelter short of its fill and the images 1245: group); cycle 3
        # Meshlok: 1260 Sow, Stack/1262 Bumper Crop, 1264 War Stomp (the pods 1263: group); cycle 4 Celebras
        # (Cast/1281 Twisted Tranquility, Cast/1282 the heroic pair and the treants 1283: group); cycle 5 Rotgrip:
        # Zone/1300 a slick (ticks: 2), 1301 Snap (the Rotjaws 1302: group); cycle 6 Landslide: 1320 the lanes, 1321
        # the heroic second axis and cells, 1323 Trample, 1324 in place (the Shardlings 1322: group); cycle 7
        # Gizlock: 1340 Bomb, 1341 a mine, 1342 the heroic field (one ZoneSet), 1343 the Dragon Gun (Spotted), 1345 a
        # digging mine; cycle 8 Theradras: 1360 Boulder, Zone/1363 Dust Field (ticks: 2), 1364 Gaze, 1365 a Dust
        # Devil, 1367 the crust's burst. Reported: 1261 the tank's seed, 1280 the Keeper's circle, 1344 the Gun's
        # floor, 1361 the Boulder's judge, 1362 the bond feet, 1366 the crusted ally (all pct=0 or judges). Every tag
        # is G1's proposal until the boss WPs register the same numbers (LESSONS rule 29). To be set on the first
        # sweep.
        "gated": {1200: 1, 1201: 1, 1202: 2, 1220: 1, 1221: 2, 1222: 1, 1240: 2, 1242: 1, 1243: 1, 1244: 2,
                  1260: 1, 1262: 1, 1264: 1, 1300: 2, 1301: 1, 1320: 1, 1321: 1, 1323: 1, 1324: 1, 1340: 1, 1341: 1,
                  1342: 1, 1343: 1, 1345: 1, 1360: 1, 1363: 2, 1364: 1, 1365: 1, 1367: 1},
        "reported": {1261, 1280, 1344, 1361, 1362, 1366},
        "cross_specs": 3,
        "references": {1200: 1, 1201: 1, 1202: 2, 1220: 1, 1221: 2, 1222: 1, 1240: 2, 1242: 1, 1243: 1, 1244: 2,
                       1260: 1, 1262: 1, 1264: 1, 1300: 2, 1301: 1, 1320: 1, 1321: 1, 1323: 1, 1324: 1, 1340: 1,
                       1341: 1, 1342: 1, 1343: 1, 1345: 1, 1360: 1, 1363: 2, 1364: 1, 1365: 1, 1367: 1},
        "group": {1203: 1, 1204: 1, 1223: 1, 1241: 1, 1245: 1, 1263: 1, 1281: 1, 1282: 1, 1283: 1, 1302: 1,
                  1322: 1},
        "cycle_ms": 60000, "default_cycles": 9,
    },
    "sunken-temple-shapes": {
        # Sunken Temple G1 (HANDOFF §3.9 rows 1-7; tags in mod-boss-mechanics src/MechanicDrill.h kSunkTag*, 1400-1599
        # by §3.3's slices; row 8, The Wardens Return 1560-1569, is the GM drill `sunken-temple-wardens`: no bar, bots
        # never fight the hard mode): seven 60 s cycles (`--programs sunken-temple-shapes:7 --duration 420`), one row a
        # cycle, on flat ground (the sweep cannot stand on map 109: one instance a member), normal shapes first and the
        # heroic ones from 30 s at the heroic numbers (sign-off at 60). One tag per mechanic on both difficulties. Cycle
        # 0 Dreamscythe: Zone/1410 the Acid Bath strip (ticks: 2), 1411 Acid Breath, Zone/1412 its lane (ticks: 2), 1413
        # Turn Back's Stack, 1414 its throw on a member alone (knock), 1415 Gale's Stack, 1416 the gusts' far judge,
        # 1417 the heroic pools (one ZoneSet; ticks: 2); cycle 1 Weaver: 1430 Acid Spit, Zone/1431 its pool (ticks: 2),
        # 1433 Wing Buffet (the Lance Soak 1432 and the heroic Crossed Threads 1434: group); cycle 2 Morphaz and Hazzas:
        # 1450 the breath, Zone/1451 Animate Flame's fire (ticks: 2), 1453 Falling Rocks, 1402 a both-world circle (the
        # awake fire Soak 1452 and a dreamer not through 1458: group); cycle 3 Jammal'an and Ogom: Zone/1470 Holy Nova
        # (ticks: 2), 1472 Psychic Scream, Zone/1473 Consecration (ticks: 2; Smite 1471: group); cycle 4 the Avatar:
        # Zone/1490 Corrupted Blood (ticks: 2), 1491 Drain Blood, Zone/1494 the heroic spat pools (ticks: 2; the drink
        # Soak 1492 and the Bloodkeepers 1493: group); cycle 5 the Shade: Zone/1510 a cloud (ticks: 2), 1513 Corrosive
        # Breath, 1514 Tail Sweep, 1517 a personal Nightmare, the hard mode's 1532 Cleave (Waking Nightmare 1511, Roar
        # 1512, the Dreamwalker 1515, a whelp 1516 and the hard mode's 1530 bed, 1531 Lull, 1533 Wanderer and 1534 brood
        # add: group); cycle 6 Atal'alarion: 1542 Ground Tremor, 1543 Sweeping Slam, 1575 the heroic Shield Wall front
        # judge. Gated at 0: 1400 and 1401 the wrong-side checks (a hit is the rule 146 leak) and the dream step's fixed
        # judges Zone/646 (a helpful cast check across the worlds), 647 (combat lost on a dungeon map) and 649 (a wrong
        # taker). Reported: Zone/645 (a harmful cast check at a unit in another phase) and Zone/648 (the combat lost on
        # an open-world map), which the dream step posts on open ground every run (as WC's row 1), 1475 the kill order,
        # 1540 the seals' Park circles, 1544 the tank's Spot. Every tag is G1's proposal until the boss WPs register the
        # same numbers (LESSONS rule 29). To be set on the first sweep.
        "gated": {646: 0, 647: 0, 649: 0, 1400: 0, 1401: 0,
                  1402: 1, 1410: 2, 1411: 1, 1412: 2, 1413: 1, 1414: 1, 1415: 1, 1416: 1, 1417: 2, 1430: 1, 1431: 2,
                  1433: 1, 1450: 1, 1451: 2, 1453: 1, 1470: 2, 1472: 1, 1473: 2, 1490: 2, 1491: 1, 1494: 2, 1510: 2,
                  1513: 1, 1514: 1, 1517: 1, 1532: 1, 1542: 1, 1543: 1, 1575: 1},
        "reported": {645, 648, 1475, 1540, 1544},
        "cross_specs": 3,
        "references": {646: 0, 647: 0, 649: 0, 1400: 0, 1401: 0,
                       1402: 1, 1410: 2, 1411: 1, 1412: 2, 1413: 1, 1414: 1, 1415: 1, 1416: 1, 1417: 2, 1430: 1,
                       1431: 2, 1433: 1, 1450: 1, 1451: 2, 1453: 1, 1470: 2, 1472: 1, 1473: 2, 1490: 2, 1491: 1,
                       1494: 2, 1510: 2, 1513: 1, 1514: 1, 1517: 1, 1532: 1, 1542: 1, 1543: 1, 1575: 1},
        "group": {1432: 1, 1434: 1, 1452: 1, 1458: 1, 1471: 1, 1492: 1, 1493: 1, 1511: 1, 1512: 1, 1515: 1, 1516: 1,
                  1530: 1, 1531: 1, 1533: 1, 1534: 1},
        "cycle_ms": 60000, "default_cycles": 7,
    },
    "blackfathom-deeps-static": {
        # Blackfathom Deeps G1, §3.9 row 7 (Lorgus Jett's Static hold, BM-B1 F47): a descriptor program drill: one
        # aiming Drill Add (the totem) and `blackfathom-deeps-static-marks` (two DPS at 2 Marked, the tank and the
        # healer at 1); a bot at 2 (never the tank) takes the add and holds its attacks on the owner. No gated ledger
        # tag (982, the kicked cast, is the shapes drill's group tag): judged by the index's descriptor counters and
        # `.mech bots`, so it gates nothing here. One run is the 40 s marks drill plus the 4 s program gap.
        "gated": {}, "reported": set(), "cross_specs": None, "references": {}, "group": {},
        "cycle_ms": 44000, "default_cycles": 1,
    },
    "razorfen-kraul-banner": {
        # Razorfen Kraul WP G1, §3.9 row 5 (Ramtusk's heroic banner, BM-R1 F38): a descriptor program drill: Marked
        # (the banner) thrown on the owner's do-not-kick cast to the member with the fewest Taunt Swap stacks, the
        # thrower stacked. No ledger tag: judged by the index's descriptor counters, so it gates nothing here. One run
        # is 48 s plus the 4 s program gap.
        "gated": {}, "reported": set(), "cross_specs": None, "references": {}, "group": {},
        "cycle_ms": 52000, "default_cycles": 1,
    },
    "molten-core-flight-rule": {
        # Molten Core G0 (HANDOFF section 4.4 row 1, decides section 7 #27; tags in mod-boss-mechanics
        # src/MoltenCoreDrill.h, arrays kMcore* in src/MechanicDrill.h): 20 bots sent 21 and 28 yd straight away and
        # thrown 20 yd over 12, 24 and 40 pools, prepared by the solver's clean floor rule (plan A). Five runs and one
        # throw an iteration. Run the three plans as one sweep, one an iteration, nine iterations (`--programs
        # 'molten-core-flight-rule;molten-core-flight-spots;molten-core-flight-none' --group 20 --duration 180
        # --iterations 9 --no-baseline`): a member then has fifteen runs and three throws a plan. Zone/1647 a run that
        # met a pool, Zone/1767 a throw that landed on one; 1646 a pool's own tick (reported). The bars are one
        # member's; the plans are compared on the `Drill flight` lines (G0-RUN-PLAN).
        "gated": {1647: 4, 1767: 1}, "reported": {1646}, "cross_specs": None, "references": {1647: 4, 1767: 1},
        "group": {}, "groups": {20}, "cycle_ms": 60000, "default_cycles": 3,
    },
    "molten-core-flight-spots": {
        # The same flights over the same pools with spots handed out by the script (plan B): Zone/1648 and Zone/1768.
        "gated": {1648: 4, 1768: 1}, "reported": {1646}, "cross_specs": None, "references": {1648: 4, 1768: 1},
        "group": {}, "groups": {20}, "cycle_ms": 60000, "default_cycles": 3,
    },
    "molten-core-flight-none": {
        # The same again with no preparation: the measure the two plans are read against, so nothing is gated.
        "gated": {}, "reported": {1646, 1649, 1769}, "cross_specs": None, "references": {}, "group": {},
        "groups": {20}, "cycle_ms": 60000, "default_cycles": 3,
    },
    "molten-core-kite-a": {
        # Molten Core G0 row 2 (decides section 7 #28), a program drill with a driver creature that only the build's
        # scratch world schema has: a tank walks a boss round a held pack ahead of a marcher, three calls at 2.5 yd a
        # second and three at 4, by the Flee rule (plan A). Group failures, at most one of each a call, eighteen calls
        # in three iterations: 1674 past the pack's 40 yd fence, 1675 touched before the raid's kill (60% to everyone),
        # 1676 not between 5 and 15 yd of him at the kill. Reported: 1672 the marcher's own circle, 1673 its burst.
        "gated": {}, "reported": {1672, 1673}, "cross_specs": None, "references": {},
        "group": {1674: 0, 1675: 1, 1676: 3}, "groups": {20}, "cycle_ms": 269000, "default_cycles": 1,
    },
    "molten-core-kite-b": {
        # The same calls with a Park that the script moves every 2 s (plan B): 1677, 1678 and 1679.
        "gated": {}, "reported": {1672, 1673}, "cross_specs": None, "references": {},
        "group": {1677: 0, 1678: 1, 1679: 3}, "groups": {20}, "cycle_ms": 269000, "default_cycles": 1,
    },
    "molten-core-pack": {
        # Molten Core G0 row 11 (T1), a program drill with a driver creature as row 2: five members under one stalker,
        # two killed at 22 and 40 s. 1611 and 1614 the warned circles before and after the first death, Zone/1612 the
        # members' lasting circles (ticks: 2); group: 1613 a living member's shape or the pack's encounter vanished.
        "gated": {1611: 1, 1612: 2, 1614: 1}, "reported": set(), "cross_specs": None,
        "references": {1611: 1, 1612: 2, 1614: 1}, "group": {1613: 0},
        "groups": {20}, "cycle_ms": 64000, "default_cycles": 1,
    },
    "molten-core-pulls": {
        # Molten Core F-1: the real trash scripts, no member bar (DrillMoltenCoreTrash.cpp). Group: 1617 a pack of
        # another size than its kind asks for, or a pull that did not run, 1618 more than one pack owner or
        # encounter in a pull, 1619 a pack that went home by itself. All 0, and every iteration must have written its
        # end line: the bug it looks for ends the server.
        "gated": {}, "reported": set(), "cross_specs": None,
        "references": {}, "group": {1617: 0, 1618: 0, 1619: 0}, "groups": {20, 40}, "cycle_ms": 124000,
        "default_cycles": 1,
    },
    "molten-core-brands": {
        # Molten Core G0 row 12, a program drill with a driver creature as row 2: the seven carried brands, one every
        # 30 s, on the kit's live tags. Zone/1601 Kress's pools and Zone/1607 the standard's fire (ticks: 2), 1603 the
        # Firesworn's burst, 1604 Zeth's bomb, 1605 Mazj's portals, 1606 Koro's spear, 1609 Theri's chain, 1610 its
        # pair; group: 1608 the standard's pull, 1615 a brand that found nobody, 1616 a shape past its longest life.
        # Reported: 1600 Kress's marks, 1602 the circle on the marcher. Three iterations: a brand fires three times.
        "gated": {1601: 2, 1603: 1, 1604: 1, 1605: 1, 1606: 1, 1607: 2, 1609: 1, 1610: 1}, "reported": {1600, 1602},
        "cross_specs": None,
        "references": {1601: 2, 1603: 1, 1604: 1, 1605: 1, 1606: 1, 1607: 2, 1609: 1, 1610: 1},
        "group": {1608: 1, 1615: 0, 1616: 0}, "groups": {20}, "cycle_ms": 264000, "default_cycles": 1,
    },
    "molten-core-brands-uncured": {
        # The same brands with nobody able to answer the two that wait for the raid (the Firesworn takes no damage, the
        # standard cannot be pulled): what holds must end by itself. Only the group bars decide, so the standard's
        # missed pull (1608) is not one of them.
        "gated": {}, "reported": {1600, 1601, 1602, 1603, 1604, 1605, 1606, 1607, 1609, 1610}, "cross_specs": None,
        "references": {}, "group": {1615: 0, 1616: 0}, "groups": {20}, "cycle_ms": 264000, "default_cycles": 1,
    },
    "molten-core-shazzrah": {
        # Molten Core G1 (HANDOFF section 4.4 rows 3 to 10; drivers in mod-dungeon-bosses
        # src/MoltenCore/DrillMoltenCoreBosses.cpp, tags in mod-boss-mechanics src/MoltenCoreDrill.h). Row 3, three
        # iterations, 18 casts named at their start and 6 named 4 s late (the control). Group: 1690 a cast that left a
        # player outside the portals, 1691 no tank behind one of the ends, 1692 the control saw nothing. Member: 1681
        # the orb, 1682 the landing, 1683 the curse's burst. Reported: 1680 the bots' way out.
        "gated": {1681: 2, 1682: 3, 1683: 3}, "reported": {1680}, "cross_specs": None,
        "references": {1681: 2, 1682: 3, 1683: 3}, "group": {1690: 2, 1691: 1, 1692: 0},
        "groups": {20}, "cycle_ms": 254000, "default_cycles": 1,
    },
    "molten-core-geddon": {
        # Row 4: bombs passed on every 8 s, two with a third of the floor under lava, then four. Group: 1705 and 1706 a
        # blast that hit anybody but its carrier (about 72 and 144), 1707 a jump to another than the named catcher
        # (about 216), 1708 the control (bombs nobody is told of) saw nothing. Member: 1704 the lava's ticks.
        "gated": {1704: 3}, "reported": {1695, 1696, 1697, 1698}, "cross_specs": None,
        "references": {1704: 3}, "group": {1705: 7, 1706: 21, 1707: 21, 1708: 0},
        "groups": {20}, "cycle_ms": 266000, "default_cycles": 1,
    },
    "molten-core-ragnaros": {
        # Rows 5 to 7, on his own dry ground. Group: 1776 a carrier thrown onto a trap, into the lava or into a burning
        # band (72 throws, less those with no answer in reach), 1777 a Son at the hammer with one group per Son, as the
        # fight has it (24; the wave in the old order and the heroic one are on the log lines alone), 1778 a lined up
        # throw that broke no meteor (at most 15), 1779 a control saw nothing or no throw was lined up. Member: 1762
        # the burning band, 1764 a meteor's fall or touch. Reported: 1757 the lava and the traps, 1759 the Wrath
        # itself, which its carrier always takes.
        "gated": {1762: 4, 1764: 2}, "reported": {1757, 1759}, "cross_specs": None,
        "references": {1762: 4, 1764: 2}, "group": {1776: 7, 1777: 2, 1778: 7, 1779: 0},
        "groups": {20}, "cycle_ms": 437000, "default_cycles": 1,
    },
    "molten-core-golemagg": {
        # Row 8: ten hunts an iteration, four with the fight's 2 s warning on the chains, four without it (they burn at
        # once), two whose prey is told nothing (the control). Group: 1731 a warned hunt whose chain hit somebody (12),
        # 1732 a bite (24), 1733 a dog off its spot as a hunt starts (30), 1734 the control saw nothing. Member: 1726
        # the quake. Reported: 1728 the chains of both kinds together, which are read on the hunt lines.
        "gated": {1726: 2}, "reported": {1728, 1729, 1730}, "cross_specs": None,
        "references": {1726: 2}, "group": {1731: 2, 1732: 2, 1733: 3, 1734: 0},
        "groups": {20}, "cycle_ms": 266000, "default_cycles": 1,
    },
    "molten-core-majordomo": {
        # Row 9: two parked wings trade their shields every 30 s. Group: 1750 a trade with more than a tenth of the
        # raid's damage in the wrong shield (18), 1751 an Elite off its park (24), 1752 a coal not carried to a guard
        # within 15 s of leaving the coals (36), 1753 the control (two trades nobody is told of) saw nothing. No
        # member bar: the carriers are drawn at random.
        "gated": {}, "reported": {1740, 1747, 1748, 1749}, "cross_specs": None,
        "references": {}, "group": {1750: 2, 1751: 2, 1752: 4, 1753: 0},
        "groups": {20}, "cycle_ms": 266000, "default_cycles": 1,
    },
    "molten-core-gehennas": {
        # Row 10: sixteen fires an iteration. Ten Rains, a Zone below 5 stacks and a Soak from there on; three Fists
        # that land in a Drought, a Zone for all from their 3 s warning on; three Rains told to nobody (the control).
        # Group: 1660 a Rain that burned one player twice or a Fist that caught more than one (39), 1661 a Rain that
        # cured under half of those it could (30), 1662 the control saw nothing. Member: 1650 the Rain, 1652 the Fist
        # (nine, all of them warned to everybody).
        "gated": {1650: 4, 1652: 1}, "reported": {1651}, "cross_specs": None,
        "references": {1650: 4, 1652: 1}, "group": {1660: 4, 1661: 3, 1662: 0},
        "groups": {20}, "cycle_ms": 254000, "default_cycles": 1,
    },
}
# The DRILL_BARS entries that are descriptor program drills (mod-boss-mechanics MechanicDescriptorDrills.h), not
# MechanicDrill.h Defs: test_mechanics_sweep.py checks them against that file instead.
PROGRAM_DRILL_BARS = {"zul-gurub-together", "zul-gurub-killspot", "zul-gurub-pass", "stockade-risen",
                      "stockade-duels", "dire-maul-pimgib", "dire-maul-die-together", "dire-maul-kalendris",
                      "dire-maul-kromcrush", "razorfen-kraul-banner", "blackfathom-deeps-static",
                      "molten-core-kite-a", "molten-core-kite-b", "molten-core-pack", "molten-core-brands",
                      "molten-core-pulls",
                      "molten-core-brands-uncured", "molten-core-shazzrah", "molten-core-geddon",
                      "molten-core-ragnaros", "molten-core-golemagg", "molten-core-majordomo", "molten-core-gehennas"}
# Drill::kProgramGapMs: the quiet time after each comma entry of a program
PROGRAM_GAP_MS = 4000


def program_entries(program: str) -> list[tuple[str, int | None]]:
    """The comma entries of one program text (Drill::ParseProgramText): (name, count or None)."""
    out = []
    for item in program.split(","):
        item = item.strip()
        if not item:
            continue
        name, _, count = item.partition(":")
        name = name.split(" ")[0]
        try:
            n = int(count) if count else None
        except ValueError:
            n = None
        out.append((name, n))
    return out


def split_programs(text: str | None) -> list[str]:
    """MECHSIM_PROGRAMS / --programs: ';' separates programs (iteration i runs program i mod n), ',' chains entries
    inside one program (they run one after another in the same iteration)."""
    return [p.strip() for p in (text or "").split(";") if p.strip()]


def program_length_ms(program: str) -> tuple[int, list[tuple[str, int]]] | None:
    """When the program's last entry ends and each entry's start (ms), for a program of barred drills only; None
    when an entry is not a drill this table knows (its length lives in mod-boss-mechanics)."""
    at = 0
    end = 0
    starts = []
    for name, n in program_entries(program):
        bar = DRILL_BARS.get(name)
        if bar is None:
            return None
        cycles = min(max(n or bar["default_cycles"], 1), 20)
        starts.append((name, at))
        end = at + bar["cycle_ms"] * cycles
        at = end + PROGRAM_GAP_MS
    return end, starts


def late_entries(program: str, duration_ms: int) -> list[str] | None:
    """The entries of a program that start at or after the fight's end (they never run), or None when unknown."""
    known = program_length_ms(program)
    if known is None:
        return None
    return [f"{name} at {start / 1000:.0f} s" for name, start in known[1] if start >= duration_ms]


def program_warnings(programs_text: str | None, duration_ms: int, iterations: int | None = None) -> list[str]:
    """Before a launch: each comma program that runs longer than the fight, with the entries that never start, and
    ';' programs that the iterations do not split evenly."""
    out = []
    programs = split_programs(programs_text)
    if iterations and len(programs) > 1 and iterations % len(programs):
        out.append(f"{len(programs)} ';' programs over {iterations} iterations: iteration i runs program i mod "
                   f"{len(programs)}, so they do not run equally often (use a multiple of {len(programs)})")
    for program in split_programs(programs_text):
        known = program_length_ms(program)
        if known is None or known[0] <= duration_ms:
            continue
        late = late_entries(program, duration_ms) or []
        out.append(f"program '{program}' runs {known[0] / 1000:.0f} s, longer than the {duration_ms / 1000:.0f} s "
                   "fight: its comma entries run one after another in each iteration"
                   + (f", so {', '.join(late)} never runs" if late else "")
                   + ". To alternate drills per iteration, separate them with ';' (iteration i runs program i mod n).")
    return out


def program_bar(programs_text: str | None) -> dict | None:
    """The bar of a sweep's programs: every drill of every program must have one, else None (the legacy rule: every
    failure of the member under test is a problem). Several drills: their tags share one ledger key space, so a tag is
    gated if any drill gates it (the strictest limit wins) and reported only if no drill gates it."""
    names = [name for p in split_programs(programs_text) for name, _ in program_entries(p)]
    if not names or any(n not in DRILL_BARS for n in names):
        return None
    out = {"drills": sorted(set(names)), "gated": {}, "reported": set(), "cross_specs": None, "references": {},
           "group": {}, "groups": None}
    for name in names:
        bar = DRILL_BARS[name]
        if bar.get("groups") is not None:
            sizes = set(bar["groups"])
            out["groups"] = sizes if out["groups"] is None else out["groups"] & sizes
        for field in ("gated", "references", "group"):
            for tag, limit in bar[field].items():
                out[field][tag] = min(limit, out[field].get(tag, limit))
        out["reported"] |= bar["reported"]
        if bar["cross_specs"] is not None:
            out["cross_specs"] = bar["cross_specs"] if out["cross_specs"] is None else min(out["cross_specs"],
                                                                                          bar["cross_specs"])
    out["reported"] -= set(out["gated"])
    return out


def group_problems(bar: dict | None, group: int) -> list[str]:
    """A sweep's group size against the drills' `groups` (their counts are fixed to those sizes)."""
    if bar is None or bar.get("groups") is None or group in bar["groups"]:
        return []
    sizes = ", ".join(str(g) for g in sorted(bar["groups"])) or "none in common"
    return [f"--group {group}: {', '.join(bar['drills'])} fix their counts for --group {sizes}, so this sweep does "
            "not judge them at the size they were built for"]


def key_tag(key: str) -> int | None:
    """The tag of a ledger key "<Kind>/<tag>"."""
    _, _, tag = key.rpartition("/")
    return int(tag) if tag.isdigit() else None


def counts_by_key(by_type: dict) -> dict[str, int]:
    """A failure map {type: {key: n}} summed per key over the types."""
    out: dict[str, int] = {}
    for by_key in (by_type or {}).values():
        for key, n in by_key.items():
            out[key] = out.get(key, 0) + int(n)
    return out


def judge_against_bar(bar: dict | None, by_type: dict, limits_field: str = "gated") -> tuple[list[str], dict, dict]:
    """(bar failures as text, gated hits {key: n}, reported hits {key: n}) of one failure map. A key the bar does not
    know is gated at 0 (a tag the drill does not use)."""
    counts = counts_by_key(by_type)
    if bar is None:
        return [], counts, {}
    failures, gated, reported = [], {}, {}
    limits = bar[limits_field]
    for key, n in sorted(counts.items()):
        tag = key_tag(key)
        if limits_field == "gated" and tag in bar["reported"]:
            reported[key] = n
            continue
        if tag not in limits:
            if limits_field != "gated":
                continue    # the reference and group bars only name what they gate
            failures.append(f"{key} x{n} (not a tag of {', '.join(bar['drills'])})")
            gated[key] = n
            continue
        gated[key] = n
        if n > limits[tag]:
            failures.append(f"{key} x{n} (bar {limits[tag]})")
    return failures, gated, reported


def merge_descriptor(lines: list[dict]) -> dict:
    """The descriptor counters of several member lines: summed, a name ending in "Max" as the maximum."""
    out = {name: 0 for name in DESCRIPTOR_COUNTERS}
    for line in lines:
        for name, value in (line.get("descriptor") or {}).items():
            out[name] = max(out.get(name, 0), value) if name.endswith("Max") else out.get(name, 0) + value
    return out


# Every reworked spec (all ten classes, Mage included: STAGE-M4-HANDOFF decision 7.1) and the profile that sims it.
# One profile per spec: the variants (pack, cover, breath, minion, ...) are talent or target setups of the same spec.
SPECS: list[tuple[str, str, str]] = [
    ("Warrior", "Arms", "ArmsWarriorSim"),
    ("Warrior", "Fury", "FuryWarriorSim"),
    ("Warrior", "Protection", "ProtWarriorTankSim"),
    ("Paladin", "Holy", "HolyPaladinHealSim"),
    ("Paladin", "Protection", "ProtPaladinTankSim"),
    ("Paladin", "Retribution", "RetPaladinSim"),
    ("Hunter", "Beast Mastery", "BmHunterSim"),
    ("Hunter", "Marksmanship", "MmHunterSim"),
    ("Hunter", "Survival", "SvHunterSim"),
    ("Rogue", "Assassination", "AssassinationRogueSim"),
    ("Rogue", "Combat", "CombatRogueSim"),
    ("Rogue", "Subtlety", "SubtletyRogueSim"),
    ("Priest", "Discipline", "DiscPriestHealSim"),
    ("Priest", "Holy", "HolyPriestHealSim"),
    ("Priest", "Shadow", "ShadowPriestSim"),
    ("Death Knight", "Blood", "BloodDkTankSim"),
    ("Death Knight", "Frost", "FrostDk2hSim"),
    ("Death Knight", "Unholy", "UnholyDkPlagueSim"),
    ("Shaman", "Elemental", "ShamanEleSim"),
    ("Shaman", "Enhancement", "EnhShamanSim"),
    ("Shaman", "Restoration", "RestoShamanHealSim"),
    ("Mage", "Arcane", "ArcaneMageSim"),
    ("Mage", "Fire", "FireMageSim"),
    ("Mage", "Frost", "FrostMageSim"),
    ("Warlock", "Affliction", "AfflictionWarlockSim"),
    ("Warlock", "Demonology", "DemonologyWarlockSim"),
    ("Warlock", "Destruction", "DestructionWarlockSim"),
    ("Druid", "Balance", "BalanceDruidSim"),
    ("Druid", "Feral", "FeralCatSim"),
    ("Druid", "Guardian", "BearTankSim"),
    ("Druid", "Restoration", "RestoDruidHealSim"),
]

print_lock = threading.Lock()


def log(message: str) -> None:
    with print_lock:
        print(message, file=sys.stderr, flush=True)


def select_specs(args) -> list[tuple[str, str, str]]:
    if args.profiles:
        known = {s[2]: s for s in SPECS}
        return [known.get(p.strip(), ("-", "-", p.strip())) for p in args.profiles.split(",") if p.strip()]
    specs = SPECS
    if args.specs:
        wanted = [w.strip().lower() for w in args.specs.split(",") if w.strip()]
        specs = [s for s in SPECS if any(w in f"{s[0]} {s[1]} {s[2]}".lower() for w in wanted)]
    return specs


def job_env(args, sweep: str, profile: str, kind: str) -> dict[str, str]:
    env = {
        "MECHSIM": "1",
        "MECHSIM_GROUP": str(args.group),
        "DPSSIM_BATCH_TAG": f"{sweep}-{profile}-{kind}",
        "DPSSIM_NO_HTML": "1",
    }
    if kind == "base":
        env["MECHSIM_BASELINE"] = "1"
    elif args.programs:
        env["MECHSIM_PROGRAMS"] = args.programs
    elif args.descriptor:
        env["MECHSIM_PROGRAMS"] = DESCRIPTOR_PROGRAMS
    if args.fallibility:
        env["MECHSIM_FALLIBILITY"] = "1"
    return env


def job_command(args, profile: str) -> list[str]:
    # run-sim.sh <profile> [durationSeconds] [level] [race] [iterations] [stepMs] [targets]; [race] is ignored by a
    # mechanics run (every member is Horde), 2 keeps the line readable
    return [str(args.run_sim), profile, str(args.duration), str(args.level), "2", str(args.iterations), str(args.step),
            "1"]


def shell_line(env: dict[str, str], cmd: list[str]) -> str:
    def quote(v: str) -> str:
        return v if all(c.isalnum() or c in "-_./:,=" for c in v) else "'" + v.replace("'", "'\\''") + "'"
    return " ".join(f"{k}={quote(v)}" for k, v in env.items()) + " " + " ".join(quote(c) for c in cmd)


def run_job(job: dict, out_dir: Path) -> dict:
    log_path = out_dir / f"{job['profile']}.{job['kind']}.log"
    started = time.time()
    env = dict(os.environ)
    env.update(job["env"])
    with open(log_path, "w") as log_file:
        proc = subprocess.run(job["cmd"], env=env, cwd=REPO_ROOT, stdout=subprocess.PIPE, stderr=log_file, text=True)
    stdout = proc.stdout or ""
    with open(log_path, "a") as log_file:
        log_file.write("\n--- stdout ---\n" + stdout)
    report = next((line.strip() for line in reversed(stdout.splitlines()) if line.strip().endswith(".report.json")),
                  None)
    result = dict(job)
    result.update({
        "exitCode": proc.returncode,
        "report": report,
        "log": str(log_path),
        "wallSeconds": round(time.time() - started, 1),
    })
    log(f"[{result['exitCode']}] {job['profile']} {job['kind']} in {result['wallSeconds']} s -> {report}")
    return result


def programs_label(args) -> str:
    if args.programs:
        return args.programs
    return f"descriptor slice ({DESCRIPTOR_PROGRAMS})" if args.descriptor else "default rotation"


def cmd_run(args) -> int:
    if args.programs and args.descriptor:
        print("error: --programs and --descriptor exclude each other", file=sys.stderr)
        return 1
    args.jobs = max(1, min(args.jobs, MAX_JOBS))
    sweep = args.sweep or datetime.datetime.now().strftime("ms%Y%m%d-%H%M%S")
    out_dir = Path(args.out) if args.out else REPORTS_DIR / f"mechsweep-{sweep}"
    specs = select_specs(args)
    if not specs:
        print("error: no spec matches", file=sys.stderr)
        return 1

    jobs: list[dict] = []
    for cls, spec, profile in specs:
        for kind in (("mech",) if args.no_baseline else ("mech", "base")):
            env = job_env(args, sweep, profile, kind)
            cmd = job_command(args, profile)
            jobs.append({"class": cls, "spec": spec, "profile": profile, "kind": kind, "env": env, "cmd": cmd,
                         "shell": shell_line(env, [str(Path(cmd[0]).relative_to(REPO_ROOT))
                                                   if Path(cmd[0]).is_relative_to(REPO_ROOT) else cmd[0]] + cmd[1:])})

    for warning in program_warnings(args.programs, args.duration * 1000, args.iterations):
        log(f"warning: {warning}")
    for warning in group_problems(program_bar(args.programs), args.group):
        log(f"warning: {warning}")

    if args.dry_run:
        print(f"# sweep {sweep}: {len(jobs)} run(s), at most {args.jobs} at once, from {REPO_ROOT}")
        for job in jobs:
            print(job["shell"])
        return 0

    out_dir.mkdir(parents=True, exist_ok=True)
    manifest = {
        "sweep": sweep,
        "started": datetime.datetime.now().isoformat(timespec="seconds"),
        "settings": {"duration": args.duration, "iterations": args.iterations, "step": args.step, "level": args.level,
                     "group": args.group, "jobs": args.jobs, "programs": programs_label(args),
                     "fallibility": args.fallibility},
        "runs": [],
    }
    manifest_path = out_dir / "manifest.json"
    log(f"sweep {sweep}: {len(jobs)} run(s), at most {args.jobs} at once; logs and manifest in {out_dir}")
    with concurrent.futures.ThreadPoolExecutor(max_workers=args.jobs) as pool:
        futures = [pool.submit(run_job, job, out_dir) for job in jobs]
        for future in concurrent.futures.as_completed(futures):
            manifest["runs"].append(future.result())
            manifest_path.write_text(json.dumps(manifest, indent=1))
    manifest["finished"] = datetime.datetime.now().isoformat(timespec="seconds")
    manifest_path.write_text(json.dumps(manifest, indent=1))
    return cmd_index_path(manifest_path)


# ---- index ----------------------------------------------------------------------------------------------------------

def load_aggregate(path: str) -> dict:
    """The aggregated mechanics report of a run (run-sim.sh writes the aggregate for 2+ iterations, the bare report for
    one; the latter is merged here so both read the same)."""
    data = json.loads(Path(path).read_text())
    if data.get("kind") != "mechanics":
        raise ValueError(f"{path} is not a mechanics report")
    if "aggregate" not in data:
        data = aggregate_mechanics([data], [Path(path).name])
    return data


def mean_of(v) -> float:
    return v.get("mean", 0.0) if isinstance(v, dict) else float(v or 0)


def sum_of(v) -> float:
    if isinstance(v, dict):
        return v.get("sum", v.get("mean", 0.0))
    return float(v or 0)


# Cost targets at 10 bots (STAGE-M4-HANDOFF acceptance 4, decision 7.7): recorded for every group size, a target only
# from 10 bots up
SOLVE_US_TARGET = 2000
ROUTE_US_TARGET = 1000
HISTOGRAM_BUCKETS = 16


def bucket_upper(b: int) -> float:
    """MechanicCost.h's UsHistogram::BucketUpper: bucket 0 is [0, 2) us, bucket b [2^b, 2^(b+1)), the last open."""
    return float("inf") if b + 1 >= HISTOGRAM_BUCKETS else float(2 << b)


def histogram(cost: dict, name: str) -> dict | None:
    """count, mean, p50, p90, p99 and max (us) of a flattened UsHistogram (FlattenHistogram() in
    SimBossMechanics.cpp); quantiles are bucket upper bounds capped at the exact max, as UsHistogram::Quantile."""
    count = cost.get(name + "Count", 0)
    if not count:
        return None
    buckets = [cost.get(f"{name}B{b:02d}", 0) for b in range(HISTOGRAM_BUCKETS)]
    peak = cost.get(name + "Max", 0)

    def quantile(q: float) -> float:
        want = q * count
        seen = 0
        for b, n in enumerate(buckets):
            seen += n
            if seen > 0 and seen >= want:
                return min(bucket_upper(b), peak)
        return peak

    return {"count": count, "mean": cost.get(name + "Total", 0) / count, "p50": quantile(0.5),
            "p90": quantile(0.9), "p99": quantile(0.99), "max": peak}


def member_line(mech: dict, base: dict | None) -> dict:
    stats = mech.get("stats", {})
    counters = stats.get("counters", {})
    leaks = stats.get("leaks", {})
    mode = stats.get("modeMs", {})
    dps = mean_of(mech.get("dps"))
    base_dps = mean_of(base.get("dps")) if base else None
    loss = (1.0 - dps / base_dps) * 100.0 if base_dps else None
    per_iteration_loss = []
    if base:
        for m, b in zip(mech["dps"].get("perIteration", []), base["dps"].get("perIteration", [])):
            if b:
                per_iteration_loss.append((1.0 - m / b) * 100.0)
    # Healing output, same pairing (reports from before the heal recorder have no hps and read as 0)
    hps = mean_of(mech.get("hps"))
    base_hps = mean_of(base.get("hps")) if base else None
    hps_loss = (1.0 - hps / base_hps) * 100.0 if base_hps else None
    per_iteration_hps_loss = []
    if base:
        mech_hps = (mech.get("hps") or {}).get("perIteration", [])
        for m, b in zip(mech_hps, (base.get("hps") or {}).get("perIteration", [])):
            if b:
                per_iteration_hps_loss.append((1.0 - m / b) * 100.0)
    return {
        "index": mech["index"],
        "profile": mech["profile"],
        "role": mech["role"],
        "underTest": mech["underTest"],
        "failures": sum_of(mech.get("failureTotal")),
        "failuresByType": mech.get("failures", {}),
        "hits": sum_of(mech.get("hits")),
        "dps": dps,
        "baselineDps": base_dps,
        "dpsLossPct": loss,
        "dpsLossPctMin": min(per_iteration_loss) if per_iteration_loss else None,
        "dpsLossPctMax": max(per_iteration_loss) if per_iteration_loss else None,
        "hps": hps,
        "baselineHps": base_hps,
        "hpsLossPct": hps_loss,
        "hpsLossPctMin": min(per_iteration_hps_loss) if per_iteration_hps_loss else None,
        "hpsLossPctMax": max(per_iteration_hps_loss) if per_iteration_hps_loss else None,
        "healEffective": mean_of(mech.get("healEffective")),
        "healOverheal": mean_of(mech.get("healOverheal")),
        "healAbsorb": mean_of(mech.get("healAbsorb")),
        "movingMs": mean_of(mech.get("movingMs")),
        "baselineMovingMs": mean_of(base.get("movingMs")) if base else None,
        "escapeMs": mean_of(mode.get("escape")),
        "holdMs": mean_of(mode.get("hold")),
        "freezeMs": mean_of(mode.get("freeze")),
        "leaks": {"moves": leaks.get("moves", 0), "casts": leaks.get("casts", 0), "turns": leaks.get("turns", 0),
                  "spells": leaks.get("spells", [])},
        "solves": counters.get("solves", 0),
        "fallbacks": counters.get("outcomeFallback", 0),
        "solveUsMax": max(counters.get("solveUsMax", 0), stats.get("cost", {}).get("solveUsMax", 0)),
        # M5 C4: the allies' refresh before a solve, timed apart (older reports: solveUsMax included it, no refresh)
        "refreshUsMax": counters.get("refreshUsMax", 0),
        "solveRefreshes": counters.get("solveRefreshes", 0),
        "routeUsMax": max(counters.get("routeUsMax", 0), stats.get("cost", {}).get("routeUsMax", 0)),
        "costSummary": {name: histogram(stats.get("cost", {}), name)
                        for name in ("solveUs", "routeUs", "pathUs", "probeUs", "sightUs", "brainUs")},
        "pathCallsPerMechanic": {
            "mechanics": stats.get("cost", {}).get("mechanicsSeen", 0),
            "max": stats.get("cost", {}).get("mechanicPathCallsMax", 0),
            "mean": (stats.get("cost", {}).get("mechanicPathCallsTotal", 0)
                     / stats.get("cost", {}).get("mechanicsSeen", 1)) if stats.get("cost", {}).get("mechanicsSeen")
            else 0,
        },
        # Stratholme SWEEP-2 D6: Moves only the pocket pass found, and its oracle calls (older reports read as 0)
        "pocketMoves": counters.get("pocketMoves", 0),
        "pocketPathChecks": counters.get("pocketPathChecks", 0),
        "fallbackClear": counters.get("fallbackClear", 0),
        "fallbackHot": counters.get("fallbackHot", 0),
        "fallbackKept": counters.get("fallbackKept", 0),
        "regionRoutes": counters.get("regionRoutes", 0),
        "regionRoutesFound": counters.get("regionRoutesFound", 0),
        "msOutOfBand": counters.get("msOutOfBand", 0),
        "msOutOfBandTask": counters.get("msOutOfBandTask", 0),
        "pullBlocks": counters.get("pullBlocks", 0),
        "moverBreaks": counters.get("moverBreaks", 0),
        "pullsEnded": counters.get("pullsEnded", 0),
        "landingBlocks": counters.get("landingBlocks", 0),
        "motionEndStops": counters.get("motionEndStops", 0),
        "msChaseRefused": counters.get("msChaseRefused", 0),
        "chaseReleases": counters.get("chaseReleases", 0),
        "chaseSolves": counters.get("chaseSolves", 0),
        "msChaseStranded": counters.get("msChaseStranded", 0),
        "strandRoutes": counters.get("strandRoutes", 0),
        "escapeFacingBlocks": counters.get("escapeFacingBlocks", 0),
        "descriptorWakes": counters.get("descriptorWakes", 0),
        "forcedLeaks": [counters.get(k, 0) for k in ("forcedMoves", "forcedCasts", "forcedTurns")],
        # M5 boss descriptor (DESCRIPTOR_COUNTERS; reports from before M5 read as 0)
        "descriptor": {name: counters.get(name, 0) for name in DESCRIPTOR_COUNTERS},
        "strategyInstalled": mech.get("strategyInstalledAll", False),
        "deaths": mech.get("deaths", 0),
        "cost": stats.get("cost", {}),
    }


def spec_entry(run_mech: dict | None, run_base: dict | None, bar: dict | None = None) -> dict:
    """One spec's index entry. `bar` is program_bar() of the sweep (None: every failure of the member under test is a
    problem)."""
    any_run = run_mech or run_base
    entry = {"class": any_run["class"], "spec": any_run["spec"], "profile": any_run["profile"], "problems": []}
    mech = base = None
    for run, name in ((run_mech, "mech"), (run_base, "base")):
        if run is None:
            entry["problems"].append(f"no {name} run")
            continue
        if run.get("exitCode") != 0 or not run.get("report"):
            entry["problems"].append(f"{name} run failed (exit {run.get('exitCode')}, log {run.get('log')})")
            continue
        try:
            data = load_aggregate(run["report"])
        except (OSError, ValueError) as exc:
            entry["problems"].append(f"{name} report unreadable: {exc}")
            continue
        if name == "mech":
            mech = data
        else:
            base = data
    if mech is None:
        return entry

    base_members = {m["index"]: m for m in (base or {}).get("members", [])}
    if base and [m["profile"] for m in base["members"]] != [m["profile"] for m in mech["members"]]:
        entry["problems"].append("the baseline's group differs from the mechanics run's")
        base_members = {}
    lines = [member_line(m, base_members.get(m["index"])) for m in mech["members"]]
    entry["actor"] = next((line for line in lines if line["underTest"]), None)
    entry["references"] = [line for line in lines if not line["underTest"]]
    # The group's descriptor counters (every member, the one under test included); listedMissed is only whole here
    entry["descriptorGroup"] = merge_descriptor(lines)
    summary = mech.get("summary", {})
    entry["groupFailures"] = mech.get("groupFailures", {})
    entry["programErrors"] = summary.get("programErrors", [])
    base_summary = (base or {}).get("summary", {})
    entry["groupHps"] = mean_of(summary.get("groupHps"))
    entry["baselineGroupHps"] = mean_of(base_summary.get("groupHps")) if base else None
    entry["tankSaves"] = sum_of(summary.get("tankSaves"))
    entry["strayFailures"] = sum_of(summary.get("strayFailures"))
    entry["iterations"] = mech.get("aggregate", {}).get("iterations")
    entry["reports"] = {"mech": run_mech.get("report") if run_mech else None,
                        "base": run_base.get("report") if run_base else None}

    actor = entry["actor"] or {}
    bar_failures, entry["gatedHits"], entry["reportedHits"] = judge_against_bar(bar, actor.get("failuresByType", {}))
    entry["barFailures"] = bar_failures
    if bar is None:
        if actor.get("failures"):
            entry["problems"].append(f"{int(actor['failures'])} failure(s) of the member under test")
    else:
        if bar_failures:
            entry["problems"].append("bar: " + ", ".join(bar_failures))
        for ref in entry["references"]:
            ref_failures, _, _ = judge_against_bar(bar, ref.get("failuresByType", {}), "references")
            if ref_failures:
                entry["problems"].append(f"reference {ref['profile']} bar: " + ", ".join(ref_failures))
        group_failures, _, _ = judge_against_bar(bar, entry["groupFailures"], "group")
        if group_failures:
            entry["problems"].append("group bar: " + ", ".join(group_failures))
    # Stratholme SWEEP-1 D2: a comma program longer than the fight (its later entries never run)
    config = mech.get("config", {})
    duration_ms = config.get("durationMs") or 0
    lengths = config.get("programLengthsMs")
    late = config.get("programLateEntries")
    if lengths is None or late is None:     # reports from before the sim wrote them: this table's estimate
        lengths, late = [], []
        for program in config.get("programs", []):
            known = program_length_ms(program)
            lengths.append(known[0] if known else 0)
            late.extend(late_entries(program, duration_ms) or [])
    entry["programLengthsMs"] = lengths
    # A single entry longer than the fight is a choice (alexei, 156 s); a chain that runs past it cuts its last entry
    # short or never starts it
    chained_over = [length for program, length in zip(config.get("programs", []), lengths)
                    if duration_ms and length > duration_ms and len(program_entries(program)) > 1]
    if late or chained_over:
        names = ", ".join(late[:5]) + (f" and {len(late) - 5} more" if len(late) > 5 else "")
        entry["problems"].append(f"program longer than the fight ({max(lengths) / 1000:.0f} s of "
                                 f"{duration_ms / 1000:.0f} s)" + (": never runs " + names if late else
                                                                   ": its last entry is cut short"))
    # Stratholme SWEEP-1 D3: the program started on a stale game clock (its later entries run early)
    lag = summary.get("programStartLagMs")
    lag_values = lag.get("perIteration", []) if isinstance(lag, dict) else ([] if lag is None else [lag])
    if any(lag_values):
        entry["problems"].append(f"program start lag up to {max(lag_values, key=abs)} ms (stale game clock: its "
                                 "later entries run early)")
    if any(actor.get("leaks", {}).get(k) for k in ("moves", "casts", "turns")):
        entry["problems"].append("lock leaks")
    if not all(line["strategyInstalled"] for line in lines):
        entry["problems"].append("a member without the boss mechanics strategy")
    if entry["descriptorGroup"]["doNotKickKicks"]:
        entry["problems"].append(f"{entry['descriptorGroup']['doNotKickKicks']} do-not-kick kick(s)")
    if entry["programErrors"]:
        entry["problems"].append(f"{len(entry['programErrors'])} program error(s): {entry['programErrors'][0]}")
    if any(line["deaths"] for line in lines):
        entry["problems"].append("a death")
    if base is None:
        entry["problems"].append("no baseline: no DPS/HPS loss")
    return entry


def fmt(v, digits: int = 0) -> str:
    if v is None:
        return "-"
    return f"{v:,.{digits}f}"


def failures_text(by_type: dict) -> str:
    parts = []
    for ftype, by_key in sorted(by_type.items()):
        parts.append(ftype + " " + ", ".join(f"{k} x{int(n)}" for k, n in sorted(by_key.items())))
    return "; ".join(parts) if parts else "0"


def descriptor_table(manifest: dict, entries: list[dict]) -> list[str]:
    """index.md's boss descriptor table (M5): the group's counters per spec, the member under test's in brackets where
    they tell specs apart. Left out when no run has a descriptor counter and the sweep did not run the slice."""
    programs = str((manifest.get("settings") or {}).get("programs", ""))
    shown = "descriptor" in programs or any(any((e.get("descriptorGroup") or {}).values()) for e in entries)
    if not shown:
        return []
    lines = [
        "## Boss descriptor",
        "",
        "Group totals over every iteration (the member under test in brackets). Kicks: landed / wasted (an unlisted "
        "cast while a listed one was due) / missed (listed casts that completed). Do-not-kick kicks and duplicates "
        "should stay 0. Urgent dispels with the longest application-to-cure latency; deadline misses are deadline "
        "auras that ran out; ignored damage is the bots' own / their pets'; lower target is the time spent on "
        "something else while the pick lived; break-out max is the longest a prison held its player.",
        "",
        "| Spec | Kicks L / W / M | Do-not-kick | Dup | Holds | Urgent dispels, max latency | Deadline ok / miss | "
        "Listed dispels | Purges | Ignored dmg bot / pet | Focus switches | Lower target s | Break-out max s |",
        "| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |",
    ]
    for e in entries:
        g = e.get("descriptorGroup")
        if g is None:
            continue
        a = (e.get("actor") or {}).get("descriptor") or {}

        def both(name: str, scale: float = 1.0, digits: int = 0) -> str:
            return f"{fmt(g.get(name, 0) / scale, digits)} ({fmt(a.get(name, 0) / scale, digits)})"

        lines.append(" | ".join([
            f"| {e['class']} {e['spec']}",
            f"{both('kicksLanded')} / {both('kicksWasted')} / {fmt(g['listedMissed'])}",
            fmt(g["doNotKickKicks"]), fmt(g["duplicateKicks"]), fmt(g["overloadHolds"]),
            f"{both('urgentDispels')}, {fmt(g['urgentLatencyMsMax'])} ms",
            f"{fmt(g['deadlineDispels'])} / {fmt(g['deadlineMisses'])}",
            both("listedDispels"), both("purges"),
            f"{fmt(g['ignoredDamage'])} / {fmt(g['petIgnoredDamage'])}",
            both("focusSwitches"), both("msLowerTarget", 1000.0, 1), fmt(g["breakOutMsMax"] / 1000.0, 1),
        ]) + " |")
    lines.append("")
    return lines


def cross_spec_problems(bar: dict | None, entries: list[dict]) -> list[str]:
    """The bar's sweep-wide rule: no gated tag hits the member under test on more than `cross_specs` specs."""
    if bar is None or bar["cross_specs"] is None:
        return []
    specs_by_key: dict[str, list[str]] = {}
    for e in entries:
        for key, n in (e.get("gatedHits") or {}).items():
            if n:
                specs_by_key.setdefault(key, []).append(f"{e['class']} {e['spec']}")
    return [f"{key} hits the member under test on {len(specs)} specs (bar {bar['cross_specs']}): "
            + ", ".join(specs) for key, specs in sorted(specs_by_key.items()) if len(specs) > bar["cross_specs"]]


def bar_json(bar: dict | None) -> dict | None:
    if bar is None:
        return None
    return {"drills": bar["drills"], "gated": {str(t): n for t, n in sorted(bar["gated"].items())},
            "reported": sorted(bar["reported"]), "crossSpecs": bar["cross_specs"],
            "references": {str(t): n for t, n in sorted(bar["references"].items())},
            "group": {str(t): n for t, n in sorted(bar["group"].items())},
            "groups": sorted(bar["groups"]) if bar.get("groups") is not None else None}


def bar_text(bar: dict | None, sweep_problems: list[str]) -> list[str]:
    """index.md's lines on the pass bar the problems were judged against."""
    if bar is None:
        return ["Bar: none known for these programs, so every failure of the member under test is a problem.", ""]

    def limits(d: dict) -> str:
        return ", ".join(f"{t} at most {n}" for t, n in sorted(d.items())) or "none"

    lines = [
        f"Bar ({', '.join(bar['drills'])}; per spec run, every iteration summed): gated tags {limits(bar['gated'])}; "
        f"reported only {', '.join(str(t) for t in sorted(bar['reported'])) or 'none'}"
        + (f"; no gated tag on more than {bar['cross_specs']} specs" if bar["cross_specs"] is not None else "")
        + (f"; each reference member: {limits(bar['references'])}" if bar["references"] else "")
        + (f"; group failures: {limits(bar['group'])}" if bar["group"] else "") + ".",
        "",
    ]
    if len(bar["drills"]) > 1:
        lines[0:0] = ["Several drills share the ledger's tags here: a tag is gated if any of them gates it.", ""]
    if sweep_problems:
        lines.extend(["Sweep problems:", ""] + [f"- {p}" for p in sweep_problems] + [""])
    return lines


def write_index(manifest: dict, out_dir: Path) -> tuple[Path, Path]:
    by_profile: dict[str, dict] = {}
    for run in manifest.get("runs", []):
        by_profile.setdefault(run["profile"], {})[run["kind"]] = run
    settings = manifest.get("settings") or {}
    bar = program_bar(settings.get("programs"))
    entries = [spec_entry(runs.get("mech"), runs.get("base"), bar) for runs in by_profile.values()]
    sweep_problems = cross_spec_problems(bar, entries) + group_problems(bar, settings.get("group", 5))
    order = {s[2]: i for i, s in enumerate(SPECS)}
    entries.sort(key=lambda e: (0 if e["problems"] else 1, -(e.get("actor") or {}).get("failures", 0),
                                order.get(e["profile"], 999)))

    worst_solve = max((line["solveUsMax"] for e in entries for line in ([e["actor"]] if e.get("actor") else [])
                       + e.get("references", [])), default=0)
    worst_route = max((line["routeUsMax"] for e in entries for line in ([e["actor"]] if e.get("actor") else [])
                       + e.get("references", [])), default=0)
    group = (manifest.get("settings") or {}).get("group", 5)
    index = {
        "sweep": manifest.get("sweep"),
        "settings": manifest.get("settings"),
        "specs": len(entries),
        "specsWithProblems": sum(1 for e in entries if e["problems"]),
        "bar": bar_json(bar),
        "sweepProblems": sweep_problems,
        "solveUsMax": worst_solve,
        "routeUsMax": worst_route,
        "costTargets": {
            "solveUsTarget": SOLVE_US_TARGET,
            "routeUsTarget": ROUTE_US_TARGET,
            "applies": group >= 10,
            "solveOk": worst_solve < SOLVE_US_TARGET,
            "routeOk": worst_route < ROUTE_US_TARGET,
        },
        "entries": entries,
    }
    json_path = out_dir / "index.json"
    json_path.write_text(json.dumps(index, indent=1))

    lines = [
        f"# Mechanics sweep {manifest.get('sweep')}",
        "",
        f"Settings: {json.dumps(manifest.get('settings'))}. {index['specs']} spec(s), "
        f"{index['specsWithProblems']} with problems (listed first). Worst solve {worst_solve} µs (target "
        f"{SOLVE_US_TARGET}), worst route {worst_route} µs (target {ROUTE_US_TARGET}) over every member; the targets "
        f"hold from 10 bots up, this group has {group}.",
        "",
    ]
    lines.extend(bar_text(bar, sweep_problems))
    lines.extend([
        "| Spec | Profile | Problems | Failures (under test) | Reported (not gated) | Output | Mech | Base | "
        "Loss % (min-max) | Group HPS mech / base | Moving s (base) | Escape / hold / freeze s | Leaks m/c/t | "
        "Solve / route max µs | Reference failures |",
        "| --- | --- | --- | --- | --- | --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | --- |",
    ])
    for e in entries:
        a = e.get("actor") or {}
        refs = "; ".join(f"{r['profile']} {int(r['failures'])}" for r in e.get("references", []) if r["failures"])
        # A healer under test is judged on healing output (HPS), everyone else on DPS
        pre = "hps" if a.get("role") == "healer" else "dps"
        loss = (f"{fmt(a.get(pre + 'LossPct'), 1)} ({fmt(a.get(pre + 'LossPctMin'), 1)} to "
                f"{fmt(a.get(pre + 'LossPctMax'), 1)})") if a else "-"
        lk = a.get("leaks", {})
        lines.append(" | ".join([
            f"| {e['class']} {e['spec']}", e["profile"], "; ".join(e["problems"]) or "clean",
            failures_text(a.get("failuresByType", {})) if a else "-",
            ", ".join(f"{k} x{n}" for k, n in sorted((e.get("reportedHits") or {}).items())) or "-",
            pre.upper() if a else "-", fmt(a.get(pre)), fmt(a.get("baselineHps" if pre == "hps" else "baselineDps")),
            loss, f"{fmt(e.get('groupHps'))} / {fmt(e.get('baselineGroupHps'))}",
            f"{fmt((a.get('movingMs') or 0) / 1000, 1)} ({fmt((a.get('baselineMovingMs') or 0) / 1000, 1)})"
            if a else "-",
            f"{fmt(a.get('escapeMs', 0) / 1000, 1)} / {fmt(a.get('holdMs', 0) / 1000, 1)} / "
            f"{fmt(a.get('freezeMs', 0) / 1000, 1)}" if a else "-",
            f"{lk.get('moves', 0)}/{lk.get('casts', 0)}/{lk.get('turns', 0)}" if a else "-",
            f"{a.get('solveUsMax', 0)} / {a.get('routeUsMax', 0)}" if a else "-",
            refs or "0",
        ]) + " |")
    lines.append("")
    lines.extend(descriptor_table(manifest, entries))
    md_path = out_dir / "index.md"
    md_path.write_text("\n".join(lines))
    return json_path, md_path


def cmd_index_path(path: Path) -> int:
    manifest_path = path / "manifest.json" if path.is_dir() else path
    manifest = json.loads(manifest_path.read_text())
    json_path, md_path = write_index(manifest, manifest_path.parent)
    print(json_path)
    print(md_path)
    return 0


def cmd_index(args) -> int:
    return cmd_index_path(Path(args.path))


def cmd_list(_args) -> int:
    for cls, spec, profile in SPECS:
        print(f"{cls:13} {spec:14} {profile}")
    return 0


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    sub = parser.add_subparsers(dest="command", required=True)

    run = sub.add_parser("run", help="launch the sweep")
    run.add_argument("--out", help="output directory (default modules/mod-dpssim/reports/mechsweep-<sweep>)")
    run.add_argument("--sweep", help="sweep id used in the batch tags (default ms<timestamp>)")
    run.add_argument("--specs", help="comma-separated filters on '<class> <spec> <profile>' (case-insensitive)")
    run.add_argument("--profiles", help="comma-separated profiles instead of the reworked-spec matrix")
    run.add_argument("--duration", type=int, default=120)
    run.add_argument("--iterations", type=int, default=5)
    run.add_argument("--step", type=int, default=100)
    run.add_argument("--level", type=int, default=60)
    run.add_argument("--group", type=int, default=5)
    run.add_argument("--jobs", type=int, default=MAX_JOBS, help=f"parallel sims, at most {MAX_JOBS}")
    run.add_argument("--programs",
                     help="MECHSIM_PROGRAMS for the mechanics runs (default: the rotation). ';' alternates programs "
                          "per iteration; ',' chains entries one after another inside every iteration (a chain "
                          "longer than --duration never reaches its later entries)")
    run.add_argument("--descriptor", action="store_true",
                     help=f"run the boss descriptor slice ({DESCRIPTOR_PROGRAMS}) instead of the rotation")
    run.add_argument("--fallibility", action="store_true", help="BossMechanics.Bots.Fallibility.Enable = 1")
    run.add_argument("--no-baseline", action="store_true", help="skip the paired baseline runs (no DPS loss)")
    run.add_argument("--dry-run", action="store_true", help="print the run-sim.sh lines and exit")
    run.add_argument("--run-sim", type=Path, default=RUN_SIM, help=argparse.SUPPRESS)
    run.set_defaults(func=cmd_run)

    index = sub.add_parser("index", help="pair the runs of a sweep and write index.json / index.md")
    index.add_argument("path", help="the sweep's output directory or its manifest.json")
    index.set_defaults(func=cmd_index)

    lister = sub.add_parser("list", help="print the reworked-spec matrix")
    lister.set_defaults(func=cmd_list)

    args = parser.parse_args()
    return args.func(args)


if __name__ == "__main__":
    raise SystemExit(main())
