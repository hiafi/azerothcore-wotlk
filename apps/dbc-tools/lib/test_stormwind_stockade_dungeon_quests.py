"""
Stormwind Stockade build, the quests WP (handoff 4.Q, section 7 #32 A): the entrance quest giver, the eleven new
reward items, the stock rewards restated in quest_rewards.lock and the hand SQL
rev_dungeon_quests_stormwind_stockade.sql.

Checks:
  - Guard Sergeant Marlowe 301535: a civilian quest giver (npcflag 2, flags_extra 2), faction 35, level 30, the Stockade
    Guard look 2989, no AI, no heroic body, in the `stormwind_stockade` creature reservation, named in the heroic call's
    `normal_only_creatures`, and the id and the spot of the instance header (`NPC_MARLOWE`, `kMarloweSpot`);
  - the SQL: his spawn is the designer's spot on map 34 with spawnMask 1 (no end NPC: the dungeon has none); he starts
    and ends 386, 377, 378, 387 and 388 and not 391 / 396; the five quests are neutral with their reputation cleared and
    the Finder minimum level 20; 378 loses its Wetlands prerequisite; 387 asks for 6 Insurgents and keeps its other
    objectives; 391 and 396 take XP difficulty 9 and stay Alliance with their reputation; no chain link, exclusive group
    or breadcrumb is touched; every UPDATE is guarded; the new text has no faction voice;
  - kill credit and supply: the objective entries are the stock normal ones (heroic bodies credit through the normal
    entry, Bazil is summoned with 1716), the quest drops stay in the loot, the new units carry no loot, and the trash
    that remains holds the 10 / 8 / 6 kills and the bandanas for five players;
  - the items: eleven `stkq_` declarations on the one-tier `quest_reward` ladder with the handoff's qualities, item
    levels (quest level + 5), armor types and roles (ruling 24, healer pieces cloth), every shape stat rounds to a
    point on the tier, and each quest's choices are its own items in order: the ids of item_ids.lock once the write run
    minted them, before that the next eleven ids in declaration order;
  - the reward UPDATEs keep the literal ids and each also carries a fail-closed name guard;
  - quest_rewards.lock: the six stock greens of 386, 377 and 378 carry the doc's stats at the doc's item levels, the
    Seal of Wrynn is an epic item level 40 with Crit / Haste / Mastery, and no other line moved.

THE DEPLOY GATE. CHECK runs this between the generate.py write run and db-import, from the repo root of the tree being
deployed, with the minted-ids check made mandatory (without the variable it is skipped while item_ids.lock has no
`stkq_` line, and a skip must not pass the gate):

    STKQ_REQUIRE_MINTED=1 apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_stormwind_stockade_dungeon_quests.py

It must print OK with no skip. A failure in test_the_choices_are_the_minted_ids means the ids moved: put the ids of
item_ids.lock into rev_dungeon_quests_stormwind_stockade.sql (the reward ids and the EXISTS guard ids) and run it
again before db-import.

Run directly:

    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_stormwind_stockade_dungeon_quests.py
"""

from __future__ import annotations

import math
import os
import re
import sys
import unittest
from pathlib import Path

TOOL_ROOT = Path(__file__).resolve().parents[1]
REPO_ROOT = TOOL_ROOT.parents[1]
sys.path.insert(0, str(TOOL_ROOT))

from lib import test_id_blocks as id_blocks  # noqa: E402
from lib.dsl import registry  # noqa: E402
from lib.test_hard_mode_item_effects import _load_items_registry, materialized_tier_stats  # noqa: E402

MARLOWE = 301535
PENDING = REPO_ROOT / "data" / "sql" / "updates" / "pending_db_world"
SQL = PENDING / "rev_dungeon_quests_stormwind_stockade.sql"
S0_REV = PENDING / "rev_skeleton_stormwind_stockade.sql"
LOCK = TOOL_ROOT / "source" / "items" / "quest_rewards.lock"
ID_LOCK = TOOL_ROOT / "source" / "items" / "item_ids.lock"
NPC_DIR = TOOL_ROOT / "source" / "npcs" / "stormwind_stockade"
DUNGEON_FILE = TOOL_ROOT / "source" / "world" / "dungeons" / "stormwind_stockade.py"
LOOT_FILE = TOOL_ROOT / "source" / "items" / "stormwind_stockade_loot.py"
HEADER = REPO_ROOT / "modules" / "mod-dungeon-bosses" / "src" / "Stockade" / "StockadeRework.h"
INSTANCE_CPP = REPO_ROOT / "modules" / "mod-dungeon-bosses" / "src" / "Stockade" / "instance_the_stockade_rework.cpp"
CREATURE_CPP = REPO_ROOT / "src" / "server" / "game" / "Entities" / "Creature" / "Creature.cpp"
PLAYER_QUEST_CPP = REPO_ROOT / "src" / "server" / "game" / "Entities" / "Player" / "PlayerQuest.cpp"

# the quests Marlowe starts and ends; 391 and 396 stay the stock givers' (open world, Alliance)
MARLOWE_QUESTS = (386, 377, 378, 387, 388)
OPEN_WORLD = (391, 396)
GREEN, BLUE, EPIC = 2, 3, 4

# the designer's spot (2026-11-30, HANDOFF 4.Q): z is the floor
SPOT = (59.207, 4.457, -20.240, 3.563)
FINDER_LANDING = (54.23, 0.28, -18.34)

# key: (name, quality, item level, like, primary shape, secondary shape, share)
ITEMS = {
    "stkq_wardens_warcloak": ("Warden's Warcloak", BLUE, 34, 2059, "Strength (Solo)", "Crit/Mastery", 6000),
    "stkq_wardens_nightcloak": ("Warden's Nightcloak", BLUE, 34, 4447, "Agility (Solo)", "Crit/Haste", 6000),
    "stkq_wardens_spellcloak": ("Warden's Spellcloak", BLUE, 34, 4713, "Intellect (Solo)", "Haste/Mastery", 6000),
    "stkq_wardens_mercy": ("Warden's Mercy", BLUE, 34, 5969, "Spirit (Solo)", "Crit/Versatility", 6000),
    "stkq_riot_wardens_cloak": ("Riot Warden's Cloak", BLUE, 31, 4715, "Strength (Solo)", "Dodge/Versatility", 6000),
    "stkq_thelwaters_mending_gloves": ("Thelwater's Mending Gloves", BLUE, 31, 6393, "Spirit (Solo)", "Crit/Haste",
                                       6000),
    "stkq_turnkeys_cuffs": ("Turnkey's Cuffs", BLUE, 31, 14375, "Intellect (Solo)", "Crit/Mastery", 6000),
    "stkq_quelled_rioters_band": ("Quelled Rioter's Band", BLUE, 31, 4999, None, "Crit/Haste", 0),
    "stkq_red_wool_sash": ("Red Wool Sash", GREEN, 31, 14373, "Intellect (Solo)", "Haste (Solo)", 8000),
    "stkq_bandana_wrapped_grips": ("Bandana-wrapped Grips", GREEN, 31, 7358, "Agility (Solo)", "Mastery (Solo)", 8000),
    "stkq_raskols_wristguards": ("Raskol's Wristguards", GREEN, 31, 3212, "Strength (Solo)", "Parry (Solo)", 8000),
}
# quest -> its new choice items in slot order (all slots new: the stock rows of 391, 387 and 388 had none)
CHOICES = {
    391: (1, ("stkq_wardens_warcloak", "stkq_wardens_nightcloak", "stkq_wardens_spellcloak", "stkq_wardens_mercy")),
    387: (1, ("stkq_riot_wardens_cloak", "stkq_thelwaters_mending_gloves", "stkq_turnkeys_cuffs",
              "stkq_quelled_rioters_band")),
    388: (1, ("stkq_red_wool_sash", "stkq_bandana_wrapped_grips", "stkq_raskols_wristguards")),
}
# quest -> the item level its choices take (quest level + 5)
QUEST_ILEVEL = {391: 34, 387: 31, 388: 31}
QUEST_LEVEL = {386: 25, 377: 26, 378: 27, 387: 26, 388: 26, 391: 29, 396: 31}

# the armor type and slot each `like` item has (class 4: subclass 1 cloth, 2 leather, 3 mail; jewelry none)
LIKE_SLOT = {
    2059: ("cloth", "back"), 4447: ("cloth", "back"), 4713: ("cloth", "back"), 5969: ("cloth", "back"),
    4715: ("cloth", "back"), 6393: ("cloth", "hands"), 14375: ("cloth", "wrists"), 4999: (None, "ring"),
    14373: ("cloth", "waist"), 7358: ("leather", "hands"), 3212: ("mail", "wrists"),
}
# the armor type each primary takes; Strength is plate except the one ruled mail piece (designer question 1)
BY_PRIMARY = {"Strength": "plate", "Agility": "leather", "Intellect": "cloth", "Spirit": "cloth"}
RULED_MAIL = {"stkq_raskols_wristguards": "mail"}   # the doc says "mail, Strength, Parry; tank"
TANK_WORDS = ("Dodge", "Parry", "Block")

# lock entry -> (quality, item level, primary shape, secondary shape, share): the doc's six stock greens and the Seal
LOCK_SET = {
    3400: (GREEN, 30, 22, 25, 8000),    # Lucine Longsword: Strength, Crit
    1317: (GREEN, 30, 71, 26, 8000),    # Hardened Root Staff: Spirit, Haste
    2033: (GREEN, 31, 23, 26, 8000),    # Ambassador's Boots: Agility, Haste
    2906: (GREEN, 31, 24, 25, 8000),    # Darkshire Mail Leggings: Intellect, Crit
    3562: (GREEN, 32, 23, 25, 8000),    # Belt of Vindication: Agility, Crit
    1264: (GREEN, 32, 22, 26, 8000),    # Headbasher: Strength, Haste
    2933: (EPIC, 40, 0, 42, 0),         # Seal of Wrynn: Crit / Haste / Mastery, no primary
}
# a few stock lines this WP must not have touched (their stock shapes, from the lock before this WP)
LOCK_KEPT = {1270: (2, 20, 0, 72, 0), 1273: (2, 31, 71, 26, 8000), 2037: (2, 23, 71, 28, 8000)}

# the stock objectives, SELECT 2026-12-06: quest -> ((required npc entry, count), ...) and the quest items
OBJECTIVES = {386: ((), 3630), 377: ((), 3628), 378: ((), 3640), 387: (((1706, 10), (1711, 8), (1715, 6)), None),
              388: ((), 2909), 391: ((), 2926)}
HEAD_DROPS = {1696: 3630, 1663: 3628, 1666: 3640, 1716: 2926}
FACTION_VOICE = ("Horde", "Alliance", "Thrall", "Warchief", "Forsaken", "Ironforge", "King Magni", "Dwarven",
                 "Human bureaucracy", "orc standards", "Dark Iron scum", "my grandson", "my Mac", "Kingdom")

# the statements that rewrite quest text
TEXT_UPDATES = ("UPDATE `quest_template` SET `LogDescription`", "UPDATE `quest_template` SET `QuestDescription`",
                "UPDATE `quest_template` SET `QuestCompletionLog`", "UPDATE `quest_offer_reward`",
                "UPDATE `quest_request_items`")

# the fail-closed name guard of a reward UPDATE
NAME_GUARD = re.compile(r"AND EXISTS \(SELECT 1 FROM `item_template` WHERE `entry` = (\d+) AND `name` = "
                        r"'((?:[^']|'')*)'\)")


def _sql() -> str:
    return SQL.read_text(encoding="utf-8")


def _where_at(stmt: str) -> int:
    """Index of the statement's own WHERE: the last one before any `EXISTS (SELECT` guard (its subquery has one)."""
    cut = stmt.find("EXISTS (SELECT")
    return (stmt if cut < 0 else stmt[:cut]).rindex("WHERE")


def _code(text: str) -> str:
    return "\n".join(line for line in text.splitlines() if not line.lstrip().startswith("--"))


def _statements(text: str) -> list[str]:
    return [s.strip() for s in re.split(r";\s*\n", _code(text) + "\n") if s.strip()]


def _minted() -> dict[str, int]:
    minted: dict[str, int] = {}
    for line in ID_LOCK.read_text(encoding="utf-8").splitlines():
        m = re.match(r"(\d+) (stkq_\w+) normal\b", line)
        if m:
            assert m.group(2) not in minted, m.group(2)
            minted[m.group(2)] = int(m.group(1))
    return minted


def _spawn_counts() -> dict[int, int]:
    """entry -> spawns= of the dungeon file's creature(...) lines (the live counts, stock)."""
    text = DUNGEON_FILE.read_text(encoding="utf-8")
    return {int(e): int(n) for e, n in re.findall(r"creature\((\d+), \"[^\"]*\", \"[a-z]+\", spawns=(\d+)\)", text)}


def _deleted_spawns() -> dict[int, int]:
    """entry -> how many stock spawns the S0 rev deletes."""
    out: dict[int, int] = {}
    for m in re.finditer(r"DELETE FROM `creature` WHERE `id` = (\d+) AND `guid` (?:= (\d+)|IN \(([\d, ]+)\));",
                         S0_REV.read_text(encoding="utf-8")):
        guids = [m.group(2)] if m.group(2) else [g.strip() for g in m.group(3).split(",")]
        out[int(m.group(1))] = out.get(int(m.group(1)), 0) + len(guids)
    return out


class TestMarlowe(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        t = id_blocks
        cls.reg = registry.load_class_package(
            NPC_DIR, ids_cfg=t.IDS, trainer_index=t._AnyTrainer(), existing_group_ids=t._AnySet(), shapeshift_index={},
            existing_creature_rows=t._AnyRows(), creature_columns=t.spell_tables.CREATURE_TEMPLATE_COLUMNS,
            creature_defaults=t.spell_tables.CREATURE_TEMPLATE_DEFAULTS,
            live_data=t.spell_tables.dsl_live_data(
                {}, t.spell_tables.load_live_item_template_rows,
                lambda: t.state.load_existing_rows(t.dbcfmt.SKILLLINEABILITY),
                lambda: t.state.load_stock_rows(t.dbcfmt.CHRCLASSES),
                lambda: t.state.load_stock_rows(t.dbcfmt.SKILLLINEABILITY),
            ),
        )
        cls.row = next(r for r in cls.reg.creature_templates if int(r["entry"]) == MARLOWE)

    def test_a_civilian_quest_giver_friendly_to_both_factions(self):
        row = self.row
        self.assertEqual(row["name"], "Guard Sergeant Marlowe")
        self.assertEqual(int(row["faction"]), 35)
        self.assertEqual(int(row["npcflag"]), 2)
        self.assertEqual(int(row["flags_extra"]), 2)
        self.assertEqual((int(row["minlevel"]), int(row["maxlevel"])), (30, 30))
        self.assertEqual(row["AIName"], "")
        self.assertEqual(row["ScriptName"], "")
        self.assertEqual(int(row["lootid"]), 0)
        self.assertEqual(int(row["gossip_menu_id"]), 0)
        self.assertEqual(int(row["MovementType"]), 0)
        self.assertEqual(int(row["difficulty_entry_1"] or 0), 0, "no heroic body: he is normal only")

    def test_the_look_is_the_stockade_guards_first_display(self):
        models = [m for m in self.reg.creature_template_models if int(m["CreatureID"]) == MARLOWE]
        self.assertEqual([int(m["CreatureDisplayID"]) for m in models], [2989])
        self.assertEqual([int(m["Idx"]) for m in models], [0])

    def test_the_heroic_call_keeps_him_normal_only(self):
        self.assertRegex(DUNGEON_FILE.read_text(encoding="utf-8"), r"normal_only_creatures=\(301535,\)")

    def test_he_sits_in_the_dungeons_creature_reservation(self):
        self.assertEqual(id_blocks.out_of_reservation("stormwind_stockade", {"creature": [MARLOWE]}), [])

    def test_the_header_names_this_entry_and_this_spot(self):
        text = HEADER.read_text(encoding="utf-8")
        self.assertRegex(text, r"NPC_MARLOWE\s*=\s*301535")
        num = r"\s*([-\d.]+)f"
        m = re.search(rf"Point3 constexpr kMarloweSpot\{{{num},{num},{num},{num}\s*\}}", text)
        self.assertIsNotNone(m)
        self.assertEqual(tuple(float(g) for g in m.groups()), SPOT)

    def test_the_quests_file_declares_only_him(self):
        file_text = (NPC_DIR / "dungeon_quests.py").read_text(encoding="utf-8")
        self.assertEqual(re.findall(r"creature_template\(\s*(\w+)", file_text), ["MARLOWE"])
        self.assertEqual(re.findall(r"^MARLOWE = (\d+)", file_text, re.M), [str(MARLOWE)])
        self.assertNotRegex(file_text, r"\bspell\(", "no spell: the quests WP owns no spell slice")


class TestSql(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.text = _sql()
        cls.code = _code(cls.text)
        cls.stmts = _statements(cls.text)

    def _stmt(self, prefix: str, where: str) -> str:
        return next(s for s in self.stmts if s.startswith(prefix) and re.search(where, s[_where_at(s):]))

    def _spawn_rows(self):
        m = re.search(r"INSERT INTO `creature`.*?VALUES\s*(.*?);", self.text, re.S)
        self.assertIsNotNone(m)
        rows = re.findall(r"\(([^()]*)\)", m.group(1))
        self.assertEqual(len(rows), 1, "one static spawn: the Stockade has no end NPC")
        fields = [f.strip() for f in rows[0].split(",")]
        # guid, id, map, zoneId, areaId, spawnMask, phaseMask, equipment_id, x, y, z, o, respawn, MovementType
        self.assertEqual(fields[1:3], [str(MARLOWE), "34"])
        self.assertEqual(fields[5], "1", "spawnMask 1: normal only")
        self.assertEqual(fields[6], "1")
        self.assertEqual(fields[13], "0", "standing still")
        return int(fields[0]), tuple(float(v) for v in fields[8:12])

    def test_the_spawn_is_the_designers_spot(self):
        guid, spot = self._spawn_rows()
        self.assertEqual(guid, 3015350, "guid = 10 x entry")
        self.assertEqual(spot, SPOT)
        self.assertIn("DELETE FROM `creature` WHERE `id` = 301535 AND `guid` = 3015350", self.code)

    def test_the_spot_is_a_few_yards_from_the_finder_landing(self):
        _guid, (x, y, z, _o) = self._spawn_rows()
        dist = math.hypot(x - FINDER_LANDING[0], y - FINDER_LANDING[1])
        self.assertTrue(3.0 <= dist <= 8.0, f"6.5 yd from areatrigger 101's target: {dist:.1f}")
        self.assertLess(abs(z - FINDER_LANDING[2]), 3.0)

    def test_marlowe_wears_the_stockade_guards_equipment(self):
        """F-Q n1: the look he copies (4995) is armed (creature_equip_template 4995 ID 1: sword 5305, shield 1984), so
        his own row is the same items and his spawn points at it."""
        m = re.search(r"INSERT INTO `creature_equip_template` \(`CreatureID`, `ID`, `ItemID1`, `ItemID2`, `ItemID3`, "
                      r"`VerifiedBuild`\) VALUES\s*(.*?);", self.text, re.S)
        self.assertIsNotNone(m)
        rows = re.findall(r"\(([^()]*)\)", m.group(1))
        self.assertEqual([[int(f) for f in r.split(",")] for r in rows], [[MARLOWE, 1, 5305, 1984, 0, 0]])
        d = self.code.index("DELETE FROM `creature_equip_template`")
        self.assertLess(d, self.code.index("INSERT INTO `creature_equip_template`"))
        self.assertIn("`CreatureID` = 301535 AND `ID` = 1", self.code[d:d + 120])
        fields = [f.strip() for f in re.search(r"INSERT INTO `creature` .*?VALUES\s*\(([^()]*)\)", self.text,
                                                re.S).group(1).split(",")]
        self.assertEqual(fields[7], "1", "equipment_id 1: the row above")

    def test_the_guid_is_free_of_the_builds_other_spawns(self):
        others = ""
        for path in PENDING.glob("rev_*.sql"):
            if path != SQL:
                others += path.read_text(encoding="utf-8", errors="replace")
        self.assertNotRegex(others, r"\(\s*3015350\s*,")
        # The write run's rev carries Marlowe's own template and model rows (dungeon_quests.py declares them); every
        # other statement must leave the entry alone.
        statements = re.sub(r"--[^\n]*", "", others).split(";")
        own = re.compile(r"^\s*(INSERT INTO|DELETE FROM) `creature_template(_model)?` ")
        rest = ";".join(s for s in statements if not own.match(s))
        self.assertNotIn("301535", rest, "no other rev names the quest NPC's entry")

    def test_starters_and_enders(self):
        def rows(table):
            m = re.search(rf"INSERT INTO `{table}` \(`id`, `quest`\) VALUES\s*(.*?);", self.text, re.S)
            self.assertIsNotNone(m, table)
            return {(int(a), int(b)) for a, b in re.findall(r"\((\d+),\s*(\d+)\)", m.group(1))}
        self.assertEqual(rows("creature_queststarter"), {(MARLOWE, q) for q in MARLOWE_QUESTS})
        self.assertEqual(rows("creature_questender"), {(MARLOWE, q) for q in MARLOWE_QUESTS})
        self.assertNotRegex(self.code, r"\(301535,\s*(391|396)\)", "the open-world quests stay their stock givers'")
        # the stock givers and enders stay: nothing deletes or inserts for them
        for stock in (859, 270, 1074, 1719, 1721, 1646, 29611, 1749):
            self.assertNotRegex(self.code, rf"`id` = {stock}\b")

    def test_the_five_quests_become_neutral_with_no_reputation(self):
        stmt = self._stmt("UPDATE `quest_template` SET `AllowableRaces` = 0", r"`ID` IN")
        where = stmt[_where_at(stmt):]
        for quest in MARLOWE_QUESTS:
            self.assertRegex(where, rf"\b{quest}\b")
        self.assertIn("`AllowableRaces` = 1101", where)
        for quest in OPEN_WORLD:
            self.assertNotRegex(where, rf"\b{quest}\b")
        cleared = [s for s in self.stmts if "`RewardFactionID1` = 0" in s]
        quests = set()
        for s in cleared:
            where = s[_where_at(s):]
            quests |= {int(q) for q in re.findall(r"\b(\d{3})\b", where.split("AND")[0])}
            for slot in range(1, 6):
                for col in ("RewardFactionID", "RewardFactionValue", "RewardFactionOverride"):
                    self.assertIn(f"`{col}{slot}` = 0", s)
        self.assertEqual(quests, set(MARLOWE_QUESTS), "391 and 396 keep their Stormwind reputation")
        stormwind = next(s for s in cleared if "`ID` IN (386, 377, 387, 388)" in s)
        self.assertIn("`RewardFactionID1` = 72 AND `RewardFactionValue1` = 7", stormwind[_where_at(stormwind):])
        ironforge = next(s for s in cleared if "`ID` = 378" in s)
        self.assertIn("`RewardFactionID1` = 47 AND `RewardFactionValue1` = 7", ironforge[_where_at(ironforge):])

    def test_the_finder_band_minimum_level(self):
        stmt = self._stmt("UPDATE `quest_template` SET `MinLevel`", r"`ID` IN")
        self.assertIn("`MinLevel` = 20", stmt)
        self.assertIn("`MinLevel` = 22", stmt[_where_at(stmt):])
        for quest in MARLOWE_QUESTS:
            self.assertRegex(stmt[_where_at(stmt):], rf"\b{quest}\b")
        self.assertNotRegex(self.code, r"`QuestLevel`", "the quest levels stay (25, 26, 27, 26, 26)")

    def test_378_loses_its_wetlands_prerequisite_and_no_chain_is_touched(self):
        s = self._stmt("UPDATE `quest_template_addon` SET `PrevQuestID`", r"`ID` = 378")
        self.assertRegex(s, r"`PrevQuestID` = 0 WHERE `ID` = 378 AND `PrevQuestID` = 303$")
        for column in ("RewardNextQuest", "NextQuestID", "ExclusiveGroup", "BreadcrumbForQuestId"):
            self.assertNotIn(column, self.code, f"{column}: no chain link, group or breadcrumb of the five is touched")
        self.assertEqual(len([x for x in self.stmts if "`PrevQuestID`" in x]), 1, "only 378's prerequisite")

    def test_387_asks_for_six_insurgents_and_keeps_its_other_objectives(self):
        s = self._stmt("UPDATE `quest_template` SET `RequiredNpcOrGoCount3`", r"`ID` = 387")
        self.assertRegex(s, r"^UPDATE `quest_template` SET `RequiredNpcOrGoCount3` = 6\s+WHERE `ID` = 387 ")
        where = s[_where_at(s):]
        for column, value in (("RequiredNpcOrGo1", 1706), ("RequiredNpcOrGoCount1", 10), ("RequiredNpcOrGo2", 1711),
                              ("RequiredNpcOrGoCount2", 8), ("RequiredNpcOrGo3", 1715), ("RequiredNpcOrGoCount3", 8)):
            self.assertIn(f"`{column}` = {value}", where)
        for stmt in self.stmts:
            if stmt.startswith("UPDATE"):
                new = stmt[:_where_at(stmt)]
                self.assertNotRegex(new, r"`RequiredNpcOrGo\d`|`RequiredItem",
                                    "the objective entries and items are stock: only the Insurgent count moves")
                self.assertNotRegex(new, r"`RequiredNpcOrGoCount[12]`")

    def test_the_open_world_quests_take_xp_difficulty_9(self):
        s = self._stmt("UPDATE `quest_template` SET `RewardXPDifficulty`", r"`ID` IN")
        self.assertRegex(s, r"`RewardXPDifficulty` = 9 WHERE `ID` IN \(391, 396\) AND `RewardXPDifficulty` = 7$")
        self.assertEqual(len(re.findall(r"`RewardXPDifficulty`", self.code)), 2, "one SET and one guard")

    def test_the_open_world_quests_stay_alliance_with_their_reputation(self):
        for stmt in self.stmts:
            if stmt.startswith("UPDATE"):
                new = stmt[:_where_at(stmt)]
                if "AllowableRaces" in new or "RewardFactionID" in new:
                    self.assertNotRegex(stmt[_where_at(stmt):], r"\b(391|396)\b")

    def test_every_update_is_guarded(self):
        for s in self.stmts:
            if s.startswith("UPDATE"):
                where = s[_where_at(s):]
                self.assertRegex(where, r"`\w+` (?:=|IN) ", s[:80])
                self.assertIn(" AND `", where, "needs a stock-value guard: " + s[:80])

    def test_deletes_come_before_their_inserts(self):
        for table, key in (("creature", "id` = 301535 AND `guid` = 3015350"), ("creature_queststarter", "id` = 301535"),
                           ("creature_questender", "id` = 301535")):
            d = self.code.index(f"DELETE FROM `{table}`")
            i = self.code.index(f"INSERT INTO `{table}`")
            self.assertLess(d, i, table)
            self.assertIn(key, self.code[d:i])

    def test_the_new_text_has_no_faction_voice(self):
        for s in self.stmts:
            if not s.startswith(TEXT_UPDATES):
                continue
            new = s[:_where_at(s)]
            for word in FACTION_VOICE:
                self.assertNotIn(word, new, f"{word!r} in the new text of {s[:70]!r}")

    def test_388_reads_right_from_both_givers_and_has_no_dash(self):
        """F-Q n2 / n3: one text row serves Raskol (Old Town) and Marlowe, so the description names neither the old
        woman nor Raskol, and the new 388 lines use no dash."""
        for s in self.stmts:
            if not s.startswith(TEXT_UPDATES) or not re.search(r"WHERE `ID` = 388\b", s[_where_at(s):]):
                continue
            new = s[:_where_at(s)]
            for dash in (" -- ", "\u2013", "\u2014"):
                self.assertNotIn(dash, new, repr(dash))
            for column, body in re.findall(r"`(\w+)` = '((?:[^']|'')*)'", new):
                if column == "QuestDescription":
                    for word in ("old woman", "Raskol", "grandson", "His family", " my ", " I "):
                        self.assertNotIn(word, body, f"{word!r} in 388's description")

    def test_no_city_is_named_outside_the_log_lines(self):
        """A description, a request or an offer never sends a player to a city: only the log and completion lines
        name the stock ender (beside Marlowe) and only the descriptions name the Stormwind Stockade."""
        for s in self.stmts:
            if not s.startswith(TEXT_UPDATES):
                continue
            new = s[:_where_at(s)]
            for column, body in re.findall(r"`(\w+)` = '((?:[^']|'')*)'", new):
                text = body.replace("Stormwind Stockade", "")
                if column in ("LogDescription", "QuestCompletionLog"):
                    continue
                self.assertNotIn("Stormwind", text, f"{column}: {s[:60]!r}")
                for city in ("Darkshire", "Lakeshire", "Dun Modr", "Old Town"):
                    self.assertNotIn(city, text, f"{column}: {s[:60]!r}")

    def test_log_lines_name_marlowe(self):
        seen = set()
        for s in self.stmts:
            if not s.startswith("UPDATE `quest_template` SET"):
                continue
            new = s[:_where_at(s)]
            m = re.search(r"`QuestCompletionLog` = '((?:[^']|'')*)'", new)
            if not m:
                continue
            quest = int(re.search(r"WHERE `ID` = (\d+)\b", s).group(1))
            self.assertIn("Guard Sergeant Marlowe", m.group(1), quest)
            seen.add(quest)
            log = re.search(r"`LogDescription` = '((?:[^']|'')*)'", new)
            self.assertIsNotNone(log, quest)
            self.assertIn("Guard Sergeant Marlowe", log.group(1), quest)
        self.assertEqual(seen, set(MARLOWE_QUESTS))

    def test_387_text_says_six_insurgents(self):
        s = self._stmt("UPDATE `quest_template` SET `LogDescription`", r"`ID` = 387")
        new, where = s[:_where_at(s)], s[_where_at(s):]
        self.assertIn("6 Defias Insurgents", new)
        self.assertIn("8 Defias Insurgents", where)
        self.assertIn("10 Defias Prisoners, 8 Defias Convicts", new)

    def test_text_guards_are_the_stock_text(self):
        """Every text UPDATE guards each column it sets on its stock value, so a second run changes nothing."""
        for s in self.stmts:
            if not s.startswith(TEXT_UPDATES):
                continue
            new, where = s[:_where_at(s)], s[_where_at(s):]
            cols = re.findall(r"`(\w+)` = '", new)
            self.assertTrue(cols, s[:60])
            for col in cols:
                self.assertEqual(where.count(f"`{col}` = '"), 1, f"{col}: guarded on its stock value in {s[:60]!r}")

    def test_only_the_five_quests_get_new_text(self):
        for s in self.stmts:
            if s.startswith(TEXT_UPDATES):
                self.assertRegex(s[_where_at(s):], r"WHERE `ID` = (386|377|378|387|388) AND ")

    def _choices(self) -> dict[int, dict[int, int]]:
        """quest -> {slot: item id}; a name lookup is a failure (Ragefire Chasm R-Q-m1)."""
        found = {}
        for s in self.stmts:
            if not s.startswith("UPDATE `quest_template`") or "`RewardChoiceItemID" not in s[:_where_at(s)]:
                continue
            new = s[:_where_at(s)]
            self.assertNotIn("SELECT", new, "reward ids are literal, never looked up by name (R-Q-m1)")
            slots = {int(slot): int(item) for slot, item in re.findall(r"`RewardChoiceItemID(\d)` = (\d+)", new)}
            quantities = re.findall(r"`RewardChoiceItemQuantity(\d)` = (\d+)", new)
            self.assertEqual({int(a) for a, _ in quantities}, set(slots), s[:60])
            self.assertEqual({int(b) for _, b in quantities}, {1}, s[:60])
            quest = int(re.search(r"WHERE `ID` = (\d+)\b", s).group(1))
            self.assertNotIn(quest, found)
            found[quest] = slots
        return found

    def test_no_reward_is_looked_up_by_name(self):
        """The only SELECT is the fail-closed EXISTS guard: a check of the literal id, never a lookup of it."""
        rest = NAME_GUARD.sub("", self.code)
        self.assertNotIn("SELECT", rest)
        self.assertNotIn("LIMIT 1", rest)
        self.assertNotRegex(rest, r"`name` = ")
        self.assertEqual(len(NAME_GUARD.findall(self.code)), len(ITEMS))

    def test_every_reward_update_carries_its_name_guard(self):
        """Each id the SQL sets is guarded on the declaration's name (a shifted id changes nothing)."""
        choices = self._choices()
        for quest, (first, keys) in CHOICES.items():
            stmt = next(s for s in self.stmts if s.startswith("UPDATE `quest_template` SET")
                        and re.search(rf"WHERE `ID` = {quest}\b", s) and "RewardChoiceItemID" in s[:_where_at(s)])
            guards = NAME_GUARD.findall(stmt[_where_at(stmt):])
            want = [(str(choices[quest][first + i]), ITEMS[key][0].replace("'", "''")) for i, key in enumerate(keys)]
            self.assertEqual(guards, want, f"{quest}: one guard per new item, in slot order")
            self.assertNotIn("OR ", stmt[_where_at(stmt):], f"{quest}: the guards are ANDed")
            self.assertEqual(stmt.count("SELECT"), len(keys), quest)

    def test_each_quest_gives_its_own_free_slots(self):
        choices = self._choices()
        self.assertEqual(set(choices), set(CHOICES))
        for quest, (first, keys) in CHOICES.items():
            self.assertEqual(sorted(choices[quest]), list(range(first, first + len(keys))), quest)
            stmt = next(s for s in self.stmts if re.search(rf"WHERE `ID` = {quest}\b", s)
                        and "RewardChoiceItemID" in s[:_where_at(s)])
            for slot in choices[quest]:
                self.assertIn(f"`RewardChoiceItemID{slot}` = 0", stmt[_where_at(stmt):], "guarded on the free slot")

    def test_the_choice_ids_follow_the_declaration_order(self):
        choices = self._choices()
        by_key = {key: choices[quest][first + i] for quest, (first, keys) in CHOICES.items()
                  for i, key in enumerate(keys)}
        self.assertEqual(sorted(by_key), sorted(ITEMS))
        ids = [by_key[key] for key in ITEMS]   # declaration order
        self.assertEqual(len(set(ids)), len(ids))
        self.assertEqual(ids, list(range(ids[0], ids[0] + len(ids))), "the write run mints in declaration order")

    def test_the_choices_are_the_minted_ids(self):
        minted = _minted()
        if not minted and os.environ.get("STKQ_REQUIRE_MINTED"):
            self.fail("STKQ_REQUIRE_MINTED is set and item_ids.lock has no stkq_ line: run the write run first")
        if not minted:
            self.skipTest("item_ids.lock has no stkq_ line yet: the write run has not minted the quest rewards")
        self.assertEqual(sorted(minted), sorted(ITEMS))
        choices = self._choices()
        for quest, (first, keys) in CHOICES.items():
            self.assertEqual([choices[quest][first + i] for i in range(len(keys))], [minted[k] for k in keys],
                             f"{quest}: deploy step: set the ids of item_ids.lock into the SQL")

    def test_stock_rewards_money_and_the_other_quests_are_not_touched(self):
        self.assertNotRegex(self.code, r"RewardMoney|RewardItem\d|RewardOrRequiredMoney")
        for stmt in self.stmts:
            if stmt.startswith("UPDATE"):
                new = stmt[:_where_at(stmt)]
                self.assertNotRegex(new, r"`RewardChoiceItemID\d` = (3400|1317|2033|2906|3562|1264|2933)\b")
        self.assertNotIn("INSERT INTO `quest_template`", self.text)
        self.assertEqual(re.findall(r"\b901[0-9]{2}\b", self.code), [], "no id of the 90100-90199 quest block")
        # the stock greens of 386, 377 and 378 and 396's fixed Seal are lock lines, not SQL
        for quest in (386, 377, 378, 396):
            for stmt in self.stmts:
                if stmt.startswith("UPDATE `quest_template` SET") and re.search(rf"WHERE `ID` = {quest}\b", stmt):
                    self.assertNotIn("RewardChoiceItemID", stmt[:_where_at(stmt)], quest)


class TestKillCreditAndSupply(unittest.TestCase):
    """The objectives name stock normal entries and nothing changes them; heroic bodies and the summoned Bazil credit
    through those entries; the quest drops stay; the five players' supply holds."""

    def test_the_objectives_are_the_stock_entries(self):
        sql = _code(_sql())
        # every entry the objectives and the heads name stays a stock entry of this dungeon's declaration
        declared = DUNGEON_FILE.read_text(encoding="utf-8")
        for entry in (1696, 1663, 1666, 1716, 1706, 1711, 1715):
            self.assertRegex(declared, rf"creature\({entry}, ")
            self.assertNotRegex(sql, rf"`creature_template`[^;]*\b{entry}\b")
        for quest, (npcs, _item) in OBJECTIVES.items():
            if npcs:
                self.assertEqual(len(npcs), 3, quest)

    def test_the_core_credits_a_heroic_body_through_the_normal_entry(self):
        """Creature::InitEntry keeps the normal entry on the object; a kill credits `GetEntry()` (REVIEW-Q3 #4)."""
        init = CREATURE_CPP.read_text(encoding="utf-8")
        self.assertIn("SetEntry(Entry);                                        // normal entry always", init)
        quest = PLAYER_QUEST_CPP.read_text(encoding="utf-8")
        self.assertRegex(quest, r"Creature\* killed = GetMap\(\)->GetCreature\(guid\);\s*"
                                r"if \(killed && killed->GetEntry\(\)\)\s*real_entry = killed->GetEntry\(\);")

    def test_bazil_is_summoned_with_his_normal_entry(self):
        self.assertRegex(HEADER.read_text(encoding="utf-8"), r"NPC_BAZIL\s*=\s*1716")
        self.assertIn("SummonUnit(NPC_BAZIL,", INSTANCE_CPP.read_text(encoding="utf-8"))

    def test_the_bosses_die_by_damage_not_by_script(self):
        """A scripted kill without a player killer (KillSelf) would give no credit; no boss unit uses one."""
        for name in ("boss_targorr_rework", "boss_dextren_ward_rework", "boss_kam_deepfury_rework",
                     "boss_bazil_thredd_rework"):
            path = HEADER.parent / f"{name}.cpp"
            if not path.is_file():
                continue
            text = path.read_text(encoding="utf-8")
            for m in re.finditer(r"(\w+)->KillSelf\(", text):
                self.assertNotIn(m.group(1), ("me", "boss"), f"{name}: the boss kills himself")

    def test_the_quest_drops_are_kept_and_the_new_units_carry_no_loot(self):
        loot = LOOT_FILE.read_text(encoding="utf-8")
        removed = re.findall(r"remove_loot_rows\((\d+), \(([\d, ]+)\)", loot)
        self.assertTrue(removed, "the loot WP removes Kam's Walking Stick row only")
        for _entry, items in removed:
            for item in re.findall(r"\d+", items):
                self.assertNotIn(int(item), (3630, 3628, 3640, 2926, 2909), "a quest drop is removed")
        t = id_blocks
        reg = registry.load_class_package(
            NPC_DIR, ids_cfg=t.IDS, trainer_index=t._AnyTrainer(), existing_group_ids=t._AnySet(), shapeshift_index={},
            existing_creature_rows=t._AnyRows(), creature_columns=t.spell_tables.CREATURE_TEMPLATE_COLUMNS,
            creature_defaults=t.spell_tables.CREATURE_TEMPLATE_DEFAULTS,
            live_data=t.spell_tables.dsl_live_data(
                {}, t.spell_tables.load_live_item_template_rows,
                lambda: t.state.load_existing_rows(t.dbcfmt.SKILLLINEABILITY),
                lambda: t.state.load_stock_rows(t.dbcfmt.CHRCLASSES),
                lambda: t.state.load_stock_rows(t.dbcfmt.SKILLLINEABILITY),
            ),
        )
        for row in reg.creature_templates:
            entry = int(row["entry"])
            if 301520 <= entry <= 301619:
                self.assertEqual(int(row.get("lootid") or 0), 0, f"{entry}: rioters, Risen, hostages and the rest drop "
                                                                 "no bandana")

    def test_the_trash_that_remains_holds_every_count(self):
        spawns = _spawn_counts()
        deleted = _deleted_spawns()
        left = {entry: spawns[entry] - deleted.get(entry, 0) for entry in (1706, 1707, 1708, 1711, 1715)}
        self.assertEqual(deleted, {1716: 1, 1715: 3, 1711: 1}, "the S0 rev's five deletions")
        # 387: the counts needed against the spawns that remain (Hamhock's two and Bazil's Insurgent are gone)
        self.assertGreaterEqual(left[1706], 10)
        self.assertGreaterEqual(left[1711], 8)
        self.assertEqual(left[1715], 7)
        self.assertGreaterEqual(left[1715], 6, "6 Insurgents of the 7 that stand (and Bazil's summoned companion)")
        self.assertLess(left[1715], 8, "the stock 8 could not be finished: the count came down to 6")

    def test_the_bandanas_hold_for_five_players(self):
        """388 needs 10 bandanas. The five trash entries drop one at 80% (quest required); mod-quest-loot-party hands
        a quest drop to every member, so each of five holds the whole supply; even without it the clear's expected
        drops cover five players' 10."""
        spawns = _spawn_counts()
        deleted = _deleted_spawns()
        trash = sum(spawns[e] - deleted.get(e, 0) for e in (1706, 1707, 1708, 1711, 1715))
        expected = trash * 0.8
        self.assertGreaterEqual(expected, 5 * 10, f"{trash} trash spawns at 80% give {expected:.1f}")
        self.assertEqual(trash, 83)

    def test_the_heads_are_one_hundred_percent_boss_drops_that_this_wp_does_not_touch(self):
        sql = _code(_sql())
        for head in HEAD_DROPS.values():
            self.assertNotRegex(sql, rf"{head}\b", f"item {head} is not touched by the quests SQL")
        self.assertNotIn("loot_template", sql)
        self.assertNotIn("2909", sql)


class TestItems(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.reg = _load_items_registry()
        cls.decls = {e["id"]: e["_decl"] for e in cls.reg.item_declarations if e["id"].startswith("stkq_")}

    def test_the_eleven_items(self):
        self.assertEqual(list(self.decls), list(ITEMS), "declaration order is the mint order")
        for key, (name, quality, ilvl, like, primary, secondary, share) in ITEMS.items():
            d = self.decls[key]
            self.assertEqual((d.name, d.quality, d.ilvl, d.like, d.primary, d.secondary, d.primary_share),
                             (name, quality, ilvl, like, primary, secondary, share), key)
            self.assertEqual(d.required_level, 0, key)
            self.assertEqual(d.ladder.name, "quest_reward", key)

    def test_levels_follow_the_quest_levels(self):
        for quest, (_first, keys) in CHOICES.items():
            self.assertEqual(QUEST_ILEVEL[quest], QUEST_LEVEL[quest] + 5)
            for key in keys:
                self.assertEqual(self.decls[key].ilvl, QUEST_ILEVEL[quest], f"{quest} {key}: quest level + 5")
        self.assertTrue(all(d.ilvl <= 55 for d in self.decls.values() if d.quality == GREEN))
        self.assertTrue(all(d.ilvl <= 60 for d in self.decls.values()))

    def test_qualities_follow_the_quests(self):
        quality = {391: BLUE, 387: BLUE, 388: GREEN}
        for quest, (_first, keys) in CHOICES.items():
            for key in keys:
                self.assertEqual(self.decls[key].quality, quality[quest], f"{quest} {key}")

    def test_the_roles_the_doc_names(self):
        def primaries(quest):
            return [(self.decls[k].primary or "none").split()[0] for k in CHOICES[quest][1]]
        self.assertEqual(primaries(391), ["Strength", "Agility", "Intellect", "Spirit"], "one cloak per role")
        self.assertEqual(primaries(387), ["Strength", "Spirit", "Intellect", "none"],
                         "a tank cloak, the healer's gloves, the caster's cuffs and a ring with no primary")
        self.assertEqual(primaries(388), ["Intellect", "Agility", "Strength"], "caster, Agility, tank")
        self.assertEqual(self.decls["stkq_riot_wardens_cloak"].secondary, "Dodge/Versatility")
        self.assertEqual(self.decls["stkq_raskols_wristguards"].secondary, "Parry (Solo)")

    def test_slots_and_armor_types(self):
        for key, d in self.decls.items():
            if d.primary:
                want = RULED_MAIL.get(key, BY_PRIMARY[d.primary.split()[0]])
                if LIKE_SLOT[d.like][1] == "back":
                    want = "cloth"   # a cloak is cloth whatever its primary
                self.assertEqual(LIKE_SLOT[d.like][0], want, f"{key}: the armor type")
        # 387's four and 388's three are four and three different slots; 391's four are all cloaks, one role each
        for quest in (387, 388):
            slots = [LIKE_SLOT[self.decls[k].like][1] for k in CHOICES[quest][1]]
            self.assertEqual(len(set(slots)), len(slots), quest)
        self.assertEqual({LIKE_SLOT[self.decls[k].like][1] for k in CHOICES[391][1]}, {"back"})

    def test_the_four_cloaks_of_391_and_the_cloak_of_387_look_different(self):
        likes = [self.decls[k].like for k in CHOICES[391][1] + ("stkq_riot_wardens_cloak",)]
        self.assertEqual(len(set(likes)), 5)

    def test_ruling_24_no_tank_stat_on_a_ring_or_an_intellect_or_spirit_item(self):
        for key, d in self.decls.items():
            tank = any(word in d.secondary for word in TANK_WORDS)
            if tank:
                self.assertIn(d.primary.split()[0], ("Strength", "Agility"), f"{key}: ruling 24")
            if LIKE_SLOT[d.like][1] == "ring":
                self.assertFalse(tank, key)
                self.assertIsNone(d.primary, key)

    def test_no_leather_healer_piece(self):
        for key, d in self.decls.items():
            if d.primary and d.primary.startswith("Spirit"):
                self.assertEqual(LIKE_SLOT[d.like][0], "cloth", f"{key}: a Spirit piece is cloth")

    def test_roles_are_distinct_within_each_quest(self):
        for quest, (_first, keys) in CHOICES.items():
            pairs = [(self.decls[k].primary, self.decls[k].secondary) for k in keys]
            self.assertEqual(len(set(pairs)), len(pairs), quest)

    def test_every_primary_the_dungeon_misses_is_covered(self):
        """The five dungeon quests' rewards (the stock greens included) cover every role: Strength, Agility, Intellect
        and Spirit all appear among the choices of 386, 377, 378, 387 and 388."""
        primaries = {self.decls[k].primary.split()[0] for q in (387, 388) for k in CHOICES[q][1]
                     if self.decls[k].primary}
        self.assertEqual(primaries, {"Strength", "Agility", "Intellect", "Spirit"})

    def test_shape_size_follows_quality(self):
        for key, d in self.decls.items():
            if d.quality == GREEN:
                self.assertIn("(Solo)", d.secondary, key)
                self.assertEqual(d.primary_share, 8000, key)
            elif d.primary:
                self.assertNotIn("(Solo)", d.secondary, key)
                self.assertEqual(d.secondary.count("/"), 1, f"{key}: a blue has two secondaries")
                self.assertEqual(d.primary_share, 6000, key)
            else:
                self.assertEqual(d.primary_share, 0, key)
                self.assertEqual(d.secondary.count("/"), 1, "the blue ring: two secondaries")

    def test_every_shape_stat_rounds_to_a_point(self):
        stats = materialized_tier_stats(self.decls)
        self.assertEqual(sorted(stats), sorted(ITEMS))
        for key, tiers in stats.items():
            d = self.decls[key]
            for tier, got in tiers.items():
                for stat, value in got.items():
                    self.assertGreaterEqual(value, 1, f"{key} {tier}: stat {stat} rounds to 0 ({got})")
                want = (1 if d.primary else 0) + (1 if d.quality == GREEN else 2)
                self.assertEqual(len(got), want, f"{key} {tier}: {got}")

    def test_names_are_unique_across_the_declarations(self):
        names = [e["_decl"].name for e in self.reg.item_declarations if e["_decl"].name]
        for key, (name, *_rest) in ITEMS.items():
            self.assertEqual(names.count(name), 1, f"{key}: the name {name!r} is declared once")

    def test_the_declarations_do_not_take_a_stock_entry(self):
        self.assertEqual(set(self.decls) & {f"qr_{e}" for e in LOCK_SET}, set())


class TestLock(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.lines = {}
        for line in LOCK.read_text(encoding="utf-8").splitlines():
            if line and not line.startswith("#"):
                fields = line.split("#")[0].split()
                cls.lines[int(fields[0])] = fields

    def test_the_stock_greens_and_the_seal(self):
        for entry, (quality, ilvl, primary, secondary, share) in LOCK_SET.items():
            fields = self.lines[entry]
            self.assertEqual((int(fields[2]), int(fields[3]), int(fields[4]), int(fields[5]), int(fields[6])),
                             (quality, ilvl, primary, secondary, share), entry)
            self.assertEqual(fields[7], "-", f"{entry}: the stock stat spells fold into the budget")

    def test_item_levels_are_quest_level_plus_five(self):
        quest_of = {3400: 386, 1317: 386, 2033: 377, 2906: 377, 3562: 378, 1264: 378, 2933: 396}
        for entry, quest in quest_of.items():
            level = int(self.lines[entry][1])
            self.assertEqual(level, QUEST_LEVEL[quest], f"{entry}: the lock's quest level")
        for entry in (3400, 1317, 2033, 2906, 3562, 1264):
            self.assertEqual(int(self.lines[entry][3]), int(self.lines[entry][1]) + 5, entry)
        self.assertEqual(int(self.lines[2933][3]), 40, "ruling 6 sets the Seal at 40, not quest level 31 + 5")

    def test_the_greens_have_one_secondary_and_the_seal_three(self):
        for entry in (3400, 1317, 2033, 2906, 3562, 1264):
            self.assertIn(int(self.lines[entry][5]), (25, 26, 27, 28, 72, 73), f"{entry}: a Solo shape")
        self.assertEqual(int(self.lines[2933][5]), 42, "Crit / Haste / Mastery")
        self.assertEqual(int(self.lines[2933][4]), 0, "no primary (jewelry)")

    def test_the_doc_stats(self):
        # Lucine Longsword Strength, Crit; Hardened Root Staff Spirit, Haste; Ambassador's Boots Agility, Haste;
        # Darkshire Mail Leggings Intellect, Crit; Belt of Vindication Agility, Crit; Headbasher Strength, Haste
        primary = {22: "Strength", 23: "Agility", 24: "Intellect", 71: "Spirit"}
        secondary = {25: "Crit", 26: "Haste"}
        got = {entry: (primary[int(self.lines[entry][4])], secondary[int(self.lines[entry][5])])
               for entry in (3400, 1317, 2033, 2906, 3562, 1264)}
        self.assertEqual(got, {3400: ("Strength", "Crit"), 1317: ("Spirit", "Haste"), 2033: ("Agility", "Haste"),
                               2906: ("Intellect", "Crit"), 3562: ("Agility", "Crit"), 1264: ("Strength", "Haste")})

    def test_the_other_lines_are_untouched(self):
        for entry, (quality, ilvl, primary, secondary, share) in LOCK_KEPT.items():
            fields = self.lines[entry]
            self.assertEqual((int(fields[2]), int(fields[3]), int(fields[4]), int(fields[5]), int(fields[6])),
                             (quality, ilvl, primary, secondary, share), entry)

    def test_the_new_items_are_not_lock_lines(self):
        """quest_rewards.lock is for stock items (`item(base=)`); the new ones are declarations."""
        self.assertEqual(set(self.lines) & set(_minted().values()), set())


if __name__ == "__main__":
    unittest.main()
