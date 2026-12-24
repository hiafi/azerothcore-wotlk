"""
Molten Core's raid heroic (Molten Core build WP H): source/world/dungeons/molten_core.py as generate.py loads it,
data/sql/updates/pending_db_world/rev_heroic_molten_core.sql, and the three conf dists, pinned against the reports
that asked for them (HANDOFF 3.3, 3.4, 3.5, 3.6, 4.2 H, s7 #3, #4, #22; ORCH-NOTES F-1 QUEUE lines "-> H").

Covered: the declaration (MapDifficulty 1020 Difficulty 2 and the stock row 34 re-issued, both 40 players and
RaidDuration 604,800 with the raid refusal; dungeon_access_template 142 and the stock 24 both at level 60;
DungeonEncounter 1201-1210; every trash kind a heroic template; the generated block's cuts (the Flamewaker Protector,
the Lava Spawn) and the five `extra=` adds); the predicted heroic ids (`_HEROIC_ID`: the lock's lines for map 409 once
minted, else the next ids after the lock's last line in normal-entry order, so the test passes before and after the
deploy's write run); the rev (every spawn on map 409 that survives the trash cut carries bit 4 and nothing else, the
two immunity sets against the live masks, the guarded UPDATEs, the Fire 50 list, no clash with a package that sets the
same column, the lint rules); the conf dists (BossMechanics MapTiers and marker budget carry 409, DungeonDifficulties
Heroic.Maps and ContentGate Open.Instances.Raids do not); and the expansion against the live replay: no ERROR or
WARNING, ten heroic encounters paired in OrderIndex order with their credits, INSTANCE_BIND on every boss, a heroic
template and `difficulty_entry_2` for every kind (never `_1`), heroic rows at the normal row's level and modifiers,
the Fire resistance and the new immunity sets on the heroic copies, no spawn left without bit 4, and the patch-Z
MapDifficulty.dbc / DungeonEncounter.dbc merge.

Run directly:

    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_mcore_heroic.py
"""

from __future__ import annotations

import ast
import re
import sys
import tempfile
import unittest
from pathlib import Path

TOOL_ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(TOOL_ROOT))

import generate  # noqa: E402
from lib import dbcfile, dbcfmt, dungeon_checks, dungeon_encounters, dungeon_heroic, heroic_templates  # noqa: E402
from lib import source, spawn_state, spell_tables, sqlcorpus, state  # noqa: E402
from lib import test_mcore_trash_packs as packs  # noqa: E402
from lib.dsl import registry  # noqa: E402

REPO_ROOT = TOOL_ROOT.parents[1]
MC_FILE = TOOL_ROOT / "source" / "world" / "dungeons" / "molten_core.py"
KIT_DIR = TOOL_ROOT / "source" / "npcs" / "molten_core"
PENDING = REPO_ROOT / "data" / "sql" / "updates" / "pending_db_world"
REV_FILE = PENDING / "rev_heroic_molten_core.sql"
BM_CONF = REPO_ROOT / "modules" / "mod-boss-mechanics" / "conf" / "mod_boss_mechanics.conf.dist"
DD_CONF = REPO_ROOT / "modules" / "mod-dungeon-difficulties" / "conf" / "mod_dungeon_difficulties.conf.dist"
CG_CONF = REPO_ROOT / "modules" / "mod-content-gate" / "conf" / "content_gate.conf.dist"
IDS = source.load_ids(TOOL_ROOT / "source" / "ids.yaml")

MAP_ID = 409
WEEK = 604_800
RAID_MESSAGE = "You must be level 60 and in a raid group to enter."
INSTANCE_BIND = 0x1
HEROIC_BIT = 4
HEROIC_ENCOUNTER_IDS = tuple(range(1201, 1211))

# The ten bosses, in the stock encounters' OrderIndex order (663-672): the order the heroic copies take 1201-1210.
BOSSES_IN_ORDER = (12118, 11982, 12259, 12057, 12264, 12056, 12098, 11988, 12018, 11502)
BOSSES = set(BOSSES_IN_ORDER)
# every kind: the ten bosses, the twelve trash kinds, the Firesworn, the Flamewakers and priests, the Core Rager,
# the Majordomo household and the Firelord's Lava Spawn
KINDS = {
    11502, 11658, 11659, 11661, 11662, 11663, 11664, 11665, 11666, 11667, 11668, 11669, 11671, 11672, 11673, 11982,
    11988, 12018, 12056, 12057, 12076, 12098, 12099, 12100, 12101, 12118, 12259, 12264, 302340, 302341, 302385,
}
EXTRAS = {11663, 11664, 302340, 302341, 302385}
# the kit adds that declare their own full creature_template row (D9 and T1): the row names difficulty_entry_2
KIT_ADDS = {302340, 302341, 302385}
# SFR-1 (STAGE-L-REPORT): the nine bosses whose heroic body drops from its own lootid
LOOT_CARRIERS = {12118, 11982, 12259, 12057, 12264, 12056, 12098, 11988, 11502}
SKIPPED = {12119, 12265}
# The Protector (D1) and the Lava Spawn the Firelord used to summon (T1) have no spawn or summoner after the revs
CUT = {12119, 12265}
DOWNSCALE = {0: 0, 1: 0, 2: 2, 3: 0}

# The spawn bit's expected set. Trash: the 102 kept spawns (test_mcore_trash_packs). Everything else is named here.
BOSS_SPAWNS = {12118: 56605, 11982: 56683, 12259: 56737, 12057: 56609, 12264: 56608, 12056: 56655, 12098: 56677,
               11988: 56684}
ADD_SPAWNS = {
    11661: (56738, 56739),
    11662: (56678, 56679, 56681, 56682),
    11672: (56685, 56699),
    12099: (16399, 56610, 56616, 56619, 56620, 56622, 56626, 56628),
}
OBJECT_SPAWNS = {
    165658: tuple(range(43166, 43176)), 176951: (56280,), 176952: (56281,), 176953: (56282,), 176954: (56283,),
    176955: (56284,), 176956: (56285,), 176957: (56286,), 177000: (56287,), 178107: (2135424,), 178108: (2135423,),
    178164: (247,), 179703: (67870,),
}

# Live masks (SELECT 2026-12-23): the sets the new rows are built from
MASK_409 = 2039905974   # -409: Fire + the Firewalker's control set
MASK_21 = 32            # -21: Fire + fear
MASK_311 = 1292271294   # -311 = -312 without its Fire school
FIRE = 4
NEW_SETS = {1983: MASK_409, 1984: MASK_21}
# creature_template.CreatureImmunitiesId changes this rev makes: entry -> (old, new)
IMMUNITY_MOVES = {11502: (-312, -311), 11667: (-312, -311), 11668: (-312, -311), 11666: (-409, 1983),
                  12143: (-21, 1984)}
# Fire 50 on everything in the raid (HANDOFF section 7 #22 A) that was immune or had a Fire row
FIRE_50 = {11502, 11658, 11659, 11661, 11662, 11664, 11665, 11666, 11667, 11668, 11669, 11671, 11672, 11673, 11988,
           12018, 12056, 12076, 12098, 12099, 12100, 12101, 12143, 12259, 12264}
KICKABLE = 1981


def _source_table(name: str) -> dict:
    text = MC_FILE.read_text(encoding="utf-8")
    found = re.search(rf"^{name} = (\{{.*?^\}}|\{{[^\n]*\}})", text, re.M | re.S)
    assert found, name
    return ast.literal_eval(re.sub(r"#[^\n]*", "", found[1]))


def _downscale(pairs: set[tuple[int, int]], map_id: int, difficulty: int) -> int | None:
    """The engine's GetDownscaledMapDifficultyData: the difficulty a request for `difficulty` enters (None: none)."""
    if (map_id, difficulty) in pairs:
        return difficulty
    difficulty = difficulty - 2 if difficulty > 1 else difficulty - 1
    if (map_id, difficulty) in pairs:
        return difficulty
    difficulty -= 1
    return difficulty if (map_id, difficulty) in pairs else None


def _statements(text: str) -> list[str]:
    """The rev's statements, comments dropped, whitespace collapsed."""
    body = "\n".join(line for line in text.splitlines() if not line.strip().startswith("--"))
    return [re.sub(r"\s+", " ", s).strip() for s in body.split(";") if s.strip()]


def _rev_spawns(table: str) -> dict[int, list[int]]:
    """id -> the guids of the rev's `UPDATE <table> SET spawnMask = spawnMask | 4 WHERE id = E AND guid IN (...)`."""
    found: dict[int, list[int]] = {}
    pattern = re.compile(rf"^UPDATE `{table}` SET `spawnMask` = `spawnMask` \| 4 WHERE `id` = (\d+) AND `guid` IN "
                         rf"\(([\d, ]+)\)$")
    for statement in _statements(REV_FILE.read_text(encoding="utf-8")):
        match = pattern.match(statement)
        if match:
            assert int(match[1]) not in found, f"{table} {match[1]} updated twice"
            found[int(match[1])] = [int(g) for g in match[2].split(",")]
    return found


def _conf_value(path: Path, key: str) -> str:
    found = re.findall(rf'^{re.escape(key)}\s*=\s*"([^"]*)"\s*$', path.read_text(encoding="utf-8"), re.M)
    assert len(found) == 1, (path.name, key, found)
    return found[0]


def _expected_creature_spawns() -> dict[int, int]:
    expected = {guid: packs.STOCK[guid] for guid in packs.KEPT}
    expected.update({guid: entry for entry, guid in BOSS_SPAWNS.items()})
    for entry, guids in ADD_SPAWNS.items():
        expected.update({guid: entry for guid in guids})
    return expected


class DeclarationTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.reg = registry.load_class_file(MC_FILE, ids_cfg=IDS)
        cls.entry = {e["map_id"]: e for e in cls.reg.dungeons}[MAP_ID]
        cls.heroic = cls.entry["heroic"]

    def test_the_ids(self):
        self.assertEqual((self.heroic["map_difficulty_id"], self.heroic["access_id"]), (1020, 142))
        self.assertEqual(self.heroic["encounter_ids"], HEROIC_ENCOUNTER_IDS)
        self.assertEqual((self.heroic["normal"]["map_difficulty_id"], self.heroic["normal"]["access_id"]), (34, 24))
        for block, values in (("mapdifficulty", (1020,)), ("dungeon_access", (142,)),
                              ("dungeonencounter", HEROIC_ENCOUNTER_IDS)):
            for value in values:
                self.assertTrue(IDS[block]["start"] <= value <= IDS[block]["end"], (block, value))

    def test_both_rows_are_40_players_and_weekly(self):
        md = {r["ID"]: r for r in self.reg.map_difficulties}
        self.assertEqual(sorted(md), [34, 1020])
        expect = {1020: (2, "RAID_DIFFICULTY_10PLAYER_HEROIC"), 34: (0, "RAID_DIFFICULTY_40PLAYER")}
        for row_id, (difficulty, string) in expect.items():
            with self.subTest(row=row_id):
                row = md[row_id]
                self.assertEqual((row["MapID"], row["Difficulty"], row["MaxPlayers"], row["RaidDuration"]),
                                 (MAP_ID, difficulty, 40, WEEK))
                self.assertEqual((row["Difficultystring"], row["Message_Lang_enUS"]), (string, RAID_MESSAGE))

    def test_both_access_rows_at_level_60(self):
        access = {r["id"]: r for r in self.reg.dungeon_access}
        self.assertEqual({i: (r["map_id"], r["difficulty"], r["min_level"], r["max_level"]) for i, r in access.items()},
                         {24: (MAP_ID, 0, 60, 0), 142: (MAP_ID, 2, 60, 0)})

    def test_the_raid_heroic_switches(self):
        self.assertEqual((self.heroic["difficulty"], self.heroic["tier"]), (2, "raid"))
        self.assertIs(self.heroic["trash_templates"], True)
        self.assertIs(self.heroic["spawn_mask"], True)
        self.assertIs(self.heroic["event_spawns"], False)
        self.assertEqual((self.heroic["normal_only_creatures"], self.heroic["normal_only_spawns"],
                          self.heroic["no_credit"]), ((), (), ()))
        # SFR-1: the nine killable bosses' heroic bodies carry their own lootid (Majordomo has lootid 0)
        predicted = _source_table("_HEROIC_ID")
        self.assertEqual({entry: dict(pairs) for entry, pairs in self.heroic["overrides"]},
                         {boss: {"columns": (("lootid", predicted[boss]),)} for boss in LOOT_CARRIERS})
        self.assertNotIn(12018, LOOT_CARRIERS)
        text = MC_FILE.read_text(encoding="utf-8")
        self.assertEqual(re.findall(r"^_HEROIC_BOSS_OWN_LOOT\s*=\s*(True|False)\s*$", text, re.M), ["True"])

    def test_the_menu_downscale(self):
        pairs = {(int(r["MapID"]), int(r["Difficulty"])) for r in self.reg.map_difficulties}
        self.assertEqual({d: _downscale(pairs, MAP_ID, d) for d in range(4)}, DOWNSCALE)

    def test_the_kinds(self):
        creatures = {c["entry"]: c for c in self.entry["creatures"]}
        self.assertEqual(set(creatures), KINDS)
        self.assertEqual({e for e, c in creatures.items() if c["role"] == "boss"}, BOSSES)
        self.assertEqual({e for e, c in creatures.items() if c["source"] == "extra"}, EXTRAS)
        # D1 and T1 retired the Protector and the Lava Spawn the Firelord used to summon: nothing of theirs is listed
        self.assertFalse(CUT & set(creatures))
        self.assertEqual(set(self.entry.get("skip") or ()), SKIPPED)

    def test_the_cut_summoners_are_not_stale(self):
        """D9 named the stale `summoned_by` of the Flamewaker Healer and Elite (the extractor's old 12018 summon
        group); the declaration now says who summons them."""
        creatures = {c["entry"]: c for c in self.entry["creatures"]}
        for entry in (11663, 11664):
            self.assertEqual(creatures[entry]["source"], "extra", entry)
            self.assertTrue(any("boss_majordomo_rework" in s for s in creatures[entry]["summoned_by"]), entry)
            self.assertFalse(any("summon group" in s for s in creatures[entry]["summoned_by"]), entry)

    def test_the_kit_adds_name_the_predicted_heroic_ids(self):
        """The three kit rows carry `difficulty_entry_2` as a literal (a kit file never imports the dungeon file):
        it must equal `_HEROIC_ID`, so the CHECK's reconcile moves both together."""
        predicted = _source_table("_HEROIC_ID")
        rows = {
            302340: (KIT_DIR / "majordomo.py", r"_guard\(NPC_FLAME_CASTER, [^)]*?(\d{6})\)"),
            302341: (KIT_DIR / "majordomo.py", r"_guard\(NPC_SHADOW_WEAVER, [^)]*?(\d{6})\)"),
            302385: (KIT_DIR / "trash_a.py", r"'difficulty_entry_2': (\d{6})"),
        }
        for entry, (path, pattern) in rows.items():
            with self.subTest(entry=entry):
                found = re.findall(pattern, path.read_text(encoding="utf-8"))
                self.assertEqual([int(f) for f in found], [predicted[entry]])

    def test_the_predicted_heroic_ids(self):
        """The lock's lines for map 409 once a write run minted them; before that the next ids after the lock's last
        line, in normal-entry order (heroic_templates.assign_ids). The test passes in both states: a lock that moved
        for another map before the deploy is a skip (the CHECK reconciles `_HEROIC_ID`)."""
        predicted = _source_table("_HEROIC_ID")
        self.assertEqual(sorted(predicted), sorted(KINDS))
        block = IDS[heroic_templates.LOCK_BLOCK]
        self.assertTrue(all(block["start"] <= h <= block["end"] for h in predicted.values()))
        self.assertEqual(len(set(predicted.values())), len(predicted))
        lock = heroic_templates.parse_lock(heroic_templates.LOCK_PATH.read_text(), IDS[heroic_templates.LOCK_BLOCK])
        minted = {n: h for n, h in lock.pairs.items() if lock.maps.get(n) == MAP_ID}
        if minted:
            self.assertEqual({n: minted[n] for n in predicted if n in minted}, {n: predicted[n] for n in minted})
        else:
            start = max(lock.pairs.values()) + 1
            expected = {n: start + i for i, n in enumerate(sorted(predicted))}
            if predicted != expected:
                self.skipTest(f"the lock moved since 2026-12-23 (next id {start}): the CHECK reconciles _HEROIC_ID")


class RevTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.text = REV_FILE.read_text(encoding="utf-8")
        cls.statements = _statements(cls.text)

    def test_the_creature_spawn_bit_covers_every_surviving_spawn(self):
        got = {guid: entry for entry, guids in _rev_spawns("creature").items() for guid in guids}
        expected = _expected_creature_spawns()
        self.assertEqual(len(expected), 126)
        self.assertEqual(got, expected)
        listed = sum(len(g) for g in _rev_spawns("creature").values())
        self.assertEqual(listed, len(got), "a guid listed twice")

    def test_the_trash_spawns_are_the_102_kept_ones(self):
        trash = {guid for entry, guids in _rev_spawns("creature").items() if entry in packs.KIND_NAME
                 for guid in guids}
        self.assertEqual(len(packs.KEPT), 102)
        self.assertEqual(trash, packs.KEPT)

    def test_the_object_spawn_bit(self):
        got = {entry: tuple(guids) for entry, guids in _rev_spawns("gameobject").items()}
        self.assertEqual(got, OBJECT_SPAWNS)
        self.assertEqual(sum(len(g) for g in got.values()), 22)

    def test_the_bit_is_the_raid_heroic_one(self):
        """A raid's Difficulty 2 is bit 4 (both modes 5): never 2, never an event flag 4 (SmartAI heroic is 0x08)."""
        self.assertNotIn("spawnMask` | 2", self.text)
        self.assertNotIn("spawnMask` = 3", self.text)
        self.assertNotRegex(self.text, r"event_flags")
        for statement in self.statements:
            if "`spawnMask`" in statement:
                self.assertRegex(statement, r"SET `spawnMask` = `spawnMask` \| 4 WHERE `id` = \d+ AND `guid` IN ")

    def test_the_two_new_immunity_sets(self):
        inserts = re.search(r"INSERT INTO `creature_immunities` \([^)]*\) VALUES (.*)$",
                            next(s for s in self.statements if s.startswith("INSERT INTO `creature_immunities`")))
        rows = re.findall(r"\((\d+), (\d+), (\d+), (\d+), '([^']*)', '([^']*)', (\d+), (\d+), '([^']*)'\)",
                          inserts[1])
        self.assertEqual([int(r[0]) for r in rows], [1983, 1984])
        for row in rows:
            with self.subTest(row=row[0]):
                self.assertEqual((int(row[1]), int(row[2]), row[4], row[5], row[6], row[7]),
                                 (0, 0, "", "", "0", "0"))
                self.assertEqual(int(row[3]), NEW_SETS[int(row[0])])
                self.assertFalse(int(row[1]) & FIRE)
                # the Comment's hex is the mask >> 1 (the stored mask is 1 << mechanic), as every curated row
                self.assertIn(f"mech=0x{NEW_SETS[int(row[0])] >> 1:X}", row[8])
        self.assertEqual(NEW_SETS[1983] >> 1, 0x3CCB3F5B)
        self.assertEqual(MASK_311, 1292271294)
        self.assertIn("DELETE FROM `creature_immunities` WHERE `ID` IN (1983, 1984)", self.statements)

    def test_the_new_ids_are_inside_the_h_range(self):
        # HANDOFF 3.3: creature_immunities 1983 on is H's (live max 1982 on 2026-12-23); test_mcore_ids pins the start
        ids_text = (TOOL_ROOT / "lib" / "test_mcore_ids.py").read_text(encoding="utf-8")
        self.assertIn("1983", ids_text)
        for other in PENDING.glob("rev_*.sql"):
            if other.name == REV_FILE.name:
                continue
            text = other.read_text(encoding="utf-8")
            self.assertNotRegex(text, r"INSERT INTO `creature_immunities`[^;]*\(\s*198[34],", other.name)

    def test_the_immunity_moves_are_guarded_by_their_old_value(self):
        found = {}
        pattern = re.compile(r"^UPDATE `creature_template` SET `CreatureImmunitiesId` = (-?\d+) WHERE `entry` "
                             r"(?:= (\d+)|IN \(([\d, ]+)\)) AND `CreatureImmunitiesId` = (-?\d+)$")
        for statement in self.statements:
            match = pattern.match(statement)
            if match:
                entries = [int(match[2])] if match[2] else [int(e) for e in match[3].split(",")]
                for entry in entries:
                    self.assertNotIn(entry, found)
                    found[entry] = (int(match[4]), int(match[1]))
        self.assertEqual(found, IMMUNITY_MOVES)
        self.assertEqual(sum(1 for s in self.statements if "SET `CreatureImmunitiesId`" in s), 3)

    def test_the_fire_school_leaves_every_set_it_touches(self):
        # -312 -> -311 is the same mechanics without the Fire school; 1983 and 1984 likewise (masks above)
        self.assertEqual({new for _old, new in IMMUNITY_MOVES.values()}, {-311, 1983, 1984})
        self.assertEqual(NEW_SETS, {1983: MASK_409, 1984: MASK_21})

    def test_fire_resistance_50(self):
        deletes = [s for s in self.statements if s.startswith("DELETE FROM `creature_template_resistance`")]
        ids: list[int] = []
        for statement in deletes:
            match = re.fullmatch(r"DELETE FROM `creature_template_resistance` WHERE `School` = 2 AND `CreatureID` "
                                 r"IN \(([\d, ]+)\)", statement)
            self.assertIsNotNone(match, statement)
            ids += [int(i) for i in match[1].split(",")]
        self.assertEqual(sorted(ids), sorted(FIRE_50))
        insert = next(s for s in self.statements if s.startswith("INSERT INTO `creature_template_resistance`"))
        rows = re.findall(r"\((\d+), (\d+), (\d+), (\d+)\)", insert)
        self.assertEqual(sorted((int(r[0]), int(r[1]), int(r[2]), int(r[3])) for r in rows),
                         sorted((i, 2, 50, 0) for i in FIRE_50))
        # Garr and Magmadar have no Fire row and get none (their reports do not ask for one)
        self.assertFalse({12057, 11982} & FIRE_50)

    def test_every_insert_follows_its_delete(self):
        lines = [line for line in self.text.splitlines() if not line.strip().startswith("--")]
        for number, line in enumerate(lines):
            if line.startswith("INSERT"):
                self.assertIn("DELETE", lines[number - 1], line)

    def test_no_other_package_sets_the_same_column_differently(self):
        """The columns this rev writes are written by no other file: the creature_template CreatureImmunitiesId of
        its entries, the Fire resistance rows, immunity ids 1983 and 1984, spawnMask."""
        mine = set(IMMUNITY_MOVES)
        for other in sorted(PENDING.glob("rev_*molten_core.sql")):
            if other.name == REV_FILE.name:
                continue
            text = other.read_text(encoding="utf-8")
            for statement in _statements(text):
                self.assertNotIn("spawnMask", statement, other.name)
                self.assertNotIn("creature_template_resistance", statement, other.name)
                if "`CreatureImmunitiesId`" in statement and statement.startswith("UPDATE"):
                    entries = {int(e) for e in re.findall(r"\b\d{4,6}\b", statement.split("WHERE")[-1])}
                    self.assertFalse(entries & mine, (other.name, statement))
        for path in sorted(KIT_DIR.glob("*.py")) + [MC_FILE]:
            text = path.read_text(encoding="utf-8")
            self.assertNotRegex(text, r"creature_template_resistance\(", path.name)
        # the two declared sets this rev relies on: geddon.py's -311 and majordomo.py's 1981
        geddon = (KIT_DIR / "geddon.py").read_text(encoding="utf-8")
        self.assertRegex(geddon, r"(?m)^IMMUNITY_ROW\s*=\s*-311\b")
        majordomo = (KIT_DIR / "majordomo.py").read_text(encoding="utf-8")
        self.assertRegex(majordomo, rf"(?m)^_IMMUNITY_KICKABLE\s*=\s*{KICKABLE}\b")

    def test_the_file_style(self):
        for number, line in enumerate(self.text.splitlines(), start=1):
            self.assertLessEqual(len(line), 120, number)
            self.assertEqual(line, line.rstrip(), number)
        self.assertTrue(self.text.endswith(";\n"))
        self.assertNotIn("\n\n\n", self.text)
        self.assertNotIn("\u2014", self.text)
        self.assertNotIn("can" + "cel", self.text.lower())


class ConfTest(unittest.TestCase):
    def test_boss_mechanics_tiers_carry_the_raid(self):
        tiers = _conf_value(BM_CONF, "BossMechanics.ReferenceHealth.MapTiers").split()
        self.assertEqual(tiers, ["309:60h", "309h:60h", "409:60h", "409h:60h"])

    def test_boss_mechanics_marker_budget_carries_the_raid(self):
        budget = _conf_value(BM_CONF, "BossMechanics.Telegraph.ZoneSetMarkerBudget.Maps").split()
        self.assertEqual(budget, ["309:300", "409:300"])

    def test_the_dungeon_difficulties_rule_leaves_the_raid_out(self):
        maps = _conf_value(DD_CONF, "DungeonDifficulties.Heroic.Maps").split()
        self.assertNotIn("409", maps)
        self.assertNotIn("309", maps)

    def test_the_raid_stays_closed(self):
        self.assertNotIn("409", _conf_value(CG_CONF, "ContentGate.Open.Instances.Raids"))

    def test_the_conf_dists_style(self):
        for path in (BM_CONF, DD_CONF):
            text = path.read_text(encoding="utf-8")
            self.assertNotIn("\u2014", text)
            self.assertTrue(text.endswith("\n") and not text.endswith("\n\n"))
            for number, line in enumerate(text.splitlines(), start=1):
                self.assertEqual(line, line.rstrip(), (path.name, number))


class ExpansionTest(unittest.TestCase):
    """The declaration against the live replay (warm cache: about a minute; cold: a few minutes)."""

    @classmethod
    def setUpClass(cls):
        sqlcorpus.activate(generate.CACHE_DIR, generate.cache_code_version())
        try:
            creature_index = spell_tables.load_creature_table_index()
            existing = {int(r["entry"]): r for r in creature_index.live_rows("creature_template")}
            cls.dsl = {
                k: list(v) if isinstance(v, list) else v for k, v in registry.load_classes_dir(
                    generate.SOURCE_DIR / "world" / "dungeons", ids_cfg=IDS, existing_creature_rows=existing,
                    creature_columns=spell_tables.CREATURE_TEMPLATE_COLUMNS, live_data={},
                ).items()
            }
            kit = registry.load_class_package(
                KIT_DIR, ids_cfg=IDS, existing_creature_rows=existing,
                creature_columns=spell_tables.CREATURE_TEMPLATE_COLUMNS,
                creature_defaults=spell_tables.CREATURE_TEMPLATE_DEFAULTS, live_data={},
            )
            for key in ("creature_templates", "creature_template_models", "creature_template_edits"):
                cls.dsl[key] = cls.dsl.get(key, []) + list(getattr(kit, key))
            cls.spell_ids = {int(e["id"]) for e in getattr(kit, "spells", []) if isinstance(e, dict)}
            cls.dsl["dungeons"] = [e if e["map_id"] == MAP_ID else dict(e, heroic=None) for e in cls.dsl["dungeons"]]
            normal_ids = set(range(663, 673))
            cls.dsl["encounter_declarations"] = [d for d in cls.dsl["encounter_declarations"]
                                                 if d["id"] in normal_ids]
            cls.dsl["map_difficulties"] = [r for r in cls.dsl["map_difficulties"] if r["MapID"] == MAP_ID]
            cls.dsl["dungeon_access"] = [r for r in cls.dsl["dungeon_access"] if r["map_id"] == MAP_ID]
            cls.index = spell_tables.load_spell_table_index()
            cls.encounters = dungeon_encounters.expand(cls.dsl, lambda: dungeon_encounters.load_inputs(
                cls.index, {*existing, *(int(r["entry"]) for r in cls.dsl.get("creature_templates", []))},
                spell_ids=cls.spell_ids, ids_cfg=IDS))
            cls.live = dungeon_heroic.load_live_world(existing, cls.index)
            cls.out = dungeon_heroic.expand(cls.dsl, lambda: cls.live, ids_cfg=IDS)
            cls.check = dungeon_checks.errors_for_run(cls.dsl, cls.index, expansion=cls.out)
            cls.edited = dungeon_heroic.with_declared_templates(cls.live, cls.dsl).creature_templates
        finally:
            sqlcorpus.deactivate()
        cls.entry = next(e for e in cls.dsl["dungeons"] if e["map_id"] == MAP_ID)
        cls.heroic_rows = {int(r["entry"]): r for r in cls.dsl["creature_templates"] if r.get(dungeon_heroic.DERIVED)}

    def test_it_is_clean(self):
        self.assertEqual(self.encounters.errors, [])
        self.assertEqual(self.encounters.warnings, [])
        self.assertEqual(self.out.errors, [])
        self.assertEqual(self.out.warnings, [])
        self.assertEqual([e for e in self.check if e not in self.out.errors], [])

    def test_ten_heroic_encounters_in_order_with_their_credit(self):
        heroic = {r["ID"]: r for r in self.dsl["dungeon_encounters"] if r["MapID"] == MAP_ID and r["Difficulty"] == 2}
        self.assertEqual(sorted(heroic), list(HEROIC_ENCOUNTER_IDS))
        credits = {int(r["entry"]): r for r in self.dsl["instance_encounters"]}
        orders = [heroic[i]["OrderIndex"] for i in HEROIC_ENCOUNTER_IDS]
        self.assertEqual(orders, sorted(orders))
        self.assertEqual([heroic[i]["Bit"] for i in HEROIC_ENCOUNTER_IDS], list(range(10)))
        for heroic_id, boss in zip(HEROIC_ENCOUNTER_IDS, BOSSES_IN_ORDER):
            with self.subTest(heroic=heroic_id):
                self.assertEqual((credits[heroic_id]["creditType"], credits[heroic_id]["creditEntry"]), (0, boss))
                self.assertEqual(credits[heroic_id]["lastEncounterDungeon"], 0)

    def test_every_kind_has_a_heroic_template(self):
        mapping = self.entry["heroic_entries"]
        self.assertEqual(sorted(mapping), sorted(KINDS))
        predicted = _source_table("_HEROIC_ID")
        self.assertEqual(sorted(self.heroic_rows), sorted(mapping.values()))
        self.assertEqual(len(self.heroic_rows), 31)
        self.assertEqual({r["name"] for e, r in self.heroic_rows.items()},
                         {self.edited[n]["name"] for n in mapping})
        self.assertEqual(len(predicted), 31)

    def test_instance_bind_on_every_bosss_normal_and_heroic_template(self):
        mapping = self.entry["heroic_entries"]
        for boss in BOSSES:
            with self.subTest(boss=boss):
                normal = int(self.edited[boss].get("flags_extra") or 0)
                self.assertTrue(normal & INSTANCE_BIND, f"normal {boss} flags_extra {normal}")
                heroic = int(self.heroic_rows[mapping[boss]]["flags_extra"])
                self.assertTrue(heroic & INSTANCE_BIND, f"heroic {mapping[boss]} flags_extra {heroic}")

    def test_the_heroic_templates_keep_the_normal_level_and_modifiers(self):
        for kind, heroic_entry in self.entry["heroic_entries"].items():
            with self.subTest(kind=kind):
                row, normal = self.heroic_rows[heroic_entry], self.edited[kind]
                for column in ("minlevel", "maxlevel", "exp", "HealthModifier", "DamageModifier", "rank",
                               "unit_class", "npcflag"):
                    self.assertEqual(float(row[column]), float(normal[column]), column)
                self.assertEqual(int(row["lootid"]), heroic_entry if kind in LOOT_CARRIERS else int(normal["lootid"]))
                self.assertEqual((row["ScriptName"], row["AIName"]), ("", ""))

    def test_difficulty_entry_2_on_every_kind_and_never_1(self):
        """The 28 live kinds take a one-column edit; the three kit adds (302340, 302341, 302385) name it in their own
        creature_template() row (the generator refuses a one-column edit of a declared row)."""
        mapping = self.entry["heroic_entries"]
        edits = {int(r["entry"]): r for r in self.dsl["creature_template_edits"]
                 if "difficulty_entry_2" in r.get("_update_columns", ())}
        self.assertEqual(sorted(edits), sorted(KINDS - KIT_ADDS))
        for kind, row in edits.items():
            self.assertEqual(int(row["difficulty_entry_2"]), mapping[kind])
        declared = {int(r["entry"]): r for r in self.dsl["creature_templates"] if not r.get(dungeon_heroic.DERIVED)}
        for kind in KIT_ADDS:
            with self.subTest(kit_add=kind):
                self.assertEqual(int(declared[kind]["difficulty_entry_2"]), mapping[kind])
        self.assertFalse(any("difficulty_entry_1" in r.get("_update_columns", ()) and
                             int(r["entry"]) in mapping for r in self.dsl["creature_template_edits"]))

    def test_the_heroic_copies_carry_the_fire_resistance_and_the_new_sets(self):
        mapping = self.entry["heroic_entries"]
        resist = {}
        for row in self.dsl.get("heroic_template_resistances", []):
            resist[(int(row["CreatureID"]), int(row["School"]))] = int(row["Resistance"])
        for kind in FIRE_50 & set(mapping):
            with self.subTest(kind=kind):
                self.assertEqual(resist.get((mapping[kind], 2)), 50)
        self.assertEqual(FIRE_50 - set(mapping), {12143})  # the Son of Flame: a normal row only (D10)
        for kind, (_old, new) in IMMUNITY_MOVES.items():
            if kind in mapping:
                with self.subTest(immunity=kind):
                    self.assertEqual(int(self.heroic_rows[mapping[kind]]["CreatureImmunitiesId"]), new)
        # 12143 (the Son of Flame) has no heroic template of its own: D10 declares no row for it, the rev's set
        # reaches it by its normal row alone
        self.assertNotIn(12143, mapping)
        self.assertNotIn(12119, mapping)

    def test_the_write_run_adds_no_spawn_bit_for_a_row_the_rev_set(self):
        """The replay sees the rev, so the generated blocks are empty: a creature or object it would still set is a
        spawn the rev missed (or a spawn another rev added after this one)."""
        self.assertEqual(self.out.spawn_blocks, [])
        for table in spawn_state.SPAWN_TABLES:
            with self.subTest(table=table):
                rows = {g: r for g, r in self.live.spawns.get(table, {}).items() if int(r.get("map") or 0) == MAP_ID}
                events = self.live.event_guids.get(table, set())
                lacking = {g for g, r in rows.items() if g not in events
                           and (spawn_state.spawn_mask(r) & 5) != 5}
                self.assertEqual(lacking, set())

    def test_the_replayed_spawns_after_the_cut(self):
        creatures = {g: r for g, r in self.live.spawns.get("creature", {}).items() if int(r.get("map") or 0) == MAP_ID}
        expected = _expected_creature_spawns()
        # the 126 spawns the rev lists, plus the Flamewakers' siblings an event or a later rev may own: none
        self.assertEqual(set(creatures) - set(expected), set())
        self.assertEqual(len(creatures), 126)  # 233 live - 105 cut by T0 - 2 Protectors (D1)
        self.assertEqual({g: int(r["id"]) for g, r in creatures.items() if g in expected},
                         {g: e for g, e in expected.items() if g in creatures})
        objects = {g: r for g, r in self.live.spawns.get("gameobject", {}).items() if int(r.get("map") or 0) == MAP_ID}
        self.assertEqual(len(objects), 22)

    def test_the_patch_z_rows_merge_over_the_stock_rows(self):
        md_path = state.BASE_DBC_DIR / dbcfmt.MAPDIFFICULTY.dbc_filename
        base = dbcfile.read_dbc(md_path, dbcfmt.MAPDIFFICULTY)
        merged = {r["ID"]: r for r in base}
        merged.update(dungeon_checks.map_difficulty_client_rows(self.dsl["map_difficulties"]))
        with tempfile.TemporaryDirectory() as d:
            path = Path(d) / dbcfmt.MAPDIFFICULTY.dbc_filename
            path.write_bytes(dbcfile.pack_client_dbc(dbcfmt.MAPDIFFICULTY, list(merged.values()), base))
            back = dbcfile.read_dbc(path, dbcfmt.MAPDIFFICULTY)
        by_id = {r["ID"]: r for r in back}
        self.assertEqual(len(back), len(base) + 1)
        for row_id, difficulty in ((34, 0), (1020, 2)):
            self.assertEqual((by_id[row_id]["MapID"], by_id[row_id]["Difficulty"], by_id[row_id]["MaxPlayers"],
                              by_id[row_id]["RaidDuration"]), (MAP_ID, difficulty, 40, WEEK))
        self.assertEqual({k: v for k, v in by_id.items() if k not in (34, 1020)},
                         {r["ID"]: r for r in base if r["ID"] != 34})
        pairs = {(r["MapID"], r["Difficulty"]) for r in back}
        self.assertEqual({d: _downscale(pairs, MAP_ID, d) for d in range(4)}, DOWNSCALE)

        de_path = state.BASE_DBC_DIR / dbcfmt.DUNGEONENCOUNTER.dbc_filename
        base_de = dbcfile.read_dbc(de_path, dbcfmt.DUNGEONENCOUNTER)
        merged_de = {r["ID"]: r for r in base_de}
        merged_de.update(dungeon_heroic.client_encounter_rows(self.dsl["dungeon_encounters"]))
        with tempfile.TemporaryDirectory() as d:
            path = Path(d) / dbcfmt.DUNGEONENCOUNTER.dbc_filename
            path.write_bytes(dbcfile.pack_client_dbc(dbcfmt.DUNGEONENCOUNTER, list(merged_de.values()), base_de))
            back_de = dbcfile.read_dbc(path, dbcfmt.DUNGEONENCOUNTER)
        self.assertEqual(len(back_de), len(base_de) + 10)
        self.assertEqual(sorted(r["ID"] for r in back_de if r["MapID"] == MAP_ID and r["Difficulty"] == 2),
                         list(HEROIC_ENCOUNTER_IDS))


if __name__ == "__main__":
    unittest.main()
