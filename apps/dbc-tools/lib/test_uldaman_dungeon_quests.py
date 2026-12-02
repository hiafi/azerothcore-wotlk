"""
Uldaman build, the quests WP (handoff 4.Q, section 7 #12 and #30-#34): the Explorers' League quest giver, the seven new
reward items, the three stock rewards raised in quest_rewards.lock and the hand SQL rev_quests_uldaman.sql (the
F-Q fixes of 2026-11-27 included: An'Alleum inside only, the Medal at Haste + Versatility, four more caps and the cap
count 8, the second giver at the section 2 start, the fifth blue of The Hidden Chamber).

Checks:
  - Prospector Durga Copperdig 301290: a civilian quest giver (npcflag 2, flags_extra 2), faction 35, level 40, subname
    "Explorers' League", no AI, the two stock Explorers' League displays (1665 and 1650), in the `uldaman` creature
    reservation, named in the heroic call's `normal_only_creatures`, and the id the instance summons (`NPC_EXPLORER`
    of UldamanRework.h) at the designer's End spot on normal only;
  - the SQL: the entrance spawn is exactly the designer's spot on map 70 with spawnMask 1 (the End spot is the
    instance's) and a second static spawn at the section 2 start; he starts and ends 2398, 2240, 2418, 704, 709, 1360
    and 17 and not 2342 / 2202; the five faction quests are neutral with their reputation cleared, 2418 and 709
    untouched; 17 comes down to the Finder band; the chains of #32 A (739's RewardNextQuest, 704's and 17's
    prerequisites, the two exclusive groups, 17's NextQuestID 2203); the open-world quests take XP difficulty 9;
    An'Alleum drops at 80% on the entries that stand inside; the 20 moved quest objects (8 urns, Krom's chest, the
    Ancient Chest, 10 cap clusters) are stock templates on map 70, in section 1, outside the boss arenas and off each
    other; every UPDATE is guarded; the new text has no faction voice;
  - the items: eight `ulq_` declarations on the one-tier `quest_reward` ladder with the handoff's qualities, item
    levels (quest level + 5), armor types and roles (ruling 24, every healer piece cloth), every shape stat rounds to a
    point on the tier, and each quest's choices are its own items in order: the ids of item_ids.lock once the write
    run minted them, before that the next eight ids in declaration order;
  - the reward UPDATEs keep the literal ids and each also carries a fail-closed name guard;
  - quest_rewards.lock: 9626 and 9627 are blue at item level 45, the Medal of Courage 6723 epic at 50 (Haste +
    Versatility, shape 35), and the stock
    greens this dungeon keeps (4980, 4746, 9522, 10358, 10359) are untouched.

THE DEPLOY GATE. CHECK runs this between the generate.py write run and db-import, from the repo root of the tree being
deployed, with the minted-ids check made mandatory (without the variable it is skipped while item_ids.lock has no
`ulq_` line, and a skip must not pass the gate):

    ULQ_REQUIRE_MINTED=1 apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_uldaman_dungeon_quests.py

It must print OK with no skip. A failure in test_the_choices_are_the_minted_ids means the ids moved: put the ids of
item_ids.lock into rev_quests_uldaman.sql (the reward ids and the EXISTS guard ids) and run it again before db-import.

Run directly:

    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_uldaman_dungeon_quests.py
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

EXPLORER = 301290
SQL = REPO_ROOT / "data" / "sql" / "updates" / "pending_db_world" / "rev_quests_uldaman.sql"
LOCK = TOOL_ROOT / "source" / "items" / "quest_rewards.lock"
ID_LOCK = TOOL_ROOT / "source" / "items" / "item_ids.lock"
NPC_DIR = TOOL_ROOT / "source" / "npcs" / "uldaman"
DUNGEON_FILE = TOOL_ROOT / "source" / "world" / "dungeons" / "uldaman.py"
HEADER = REPO_ROOT / "modules" / "mod-dungeon-bosses" / "src" / "Uldaman" / "UldamanRework.h"

# the quests the Explorer starts and ends; the Horde copies stay Horde's stock quests
EXPLORER_QUESTS = (2398, 2240, 2418, 704, 709, 1360, 17)
NEUTRALIZED = (2398, 2240, 704, 1360, 17)
GREEN, BLUE, EPIC = 2, 3, 4

# key: (name, quality, item level, like, primary shape, secondary shape, share)
ITEMS = {
    "ulq_khazmul_wardens_pauldrons": ("Khaz'mul Warden's Pauldrons", BLUE, 45, 9971, "Strength (Solo)", "Parry/Mastery",
                                      6000),
    "ulq_chamberwalkers_jerkin": ("Chamberwalker's Jerkin", BLUE, 45, 7477, "Agility (Solo)", "Crit/Proc", 6000),
    "ulq_treasure_guards_girdle": ("Treasure-guard's Girdle", GREEN, 48, 8277, "Strength (Solo)", "Parry (Solo)", 8000),
    "ulq_cartographers_slippers": ("Tomb Cartographer's Slippers", GREEN, 48, 14250, "Intellect (Solo)",
                                   "Mastery (Solo)", 8000),
    "ulq_reagent_runners_legplates": ("Reagent Runner's Legplates", GREEN, 47, 10091, "Strength (Solo)", "Crit (Solo)",
                                      8000),
    "ulq_sporewalkers_cap": ("Sporewalker's Cap", GREEN, 47, 9921, "Agility (Solo)", "Haste (Solo)", 8000),
    "ulq_platinum_disc_signet": ("Platinum Disc Signet", EPIC, 52, 10710, None, "Haste/Mastery/Versatility", 0),
    # declared last: the fifth blue of 2240 (ruling 2026-11-27, 9 A), so the seven ids above keep their order
    "ulq_chamberscribes_drape": ("Chamberscribe's Drape", BLUE, 45, 9938, "Intellect (Solo)", "Haste/Mastery", 6000),
}
# quest -> its new choice items in slot order. 2240 keeps the stock 9626 and 9627 in slots 1 and 2, so its three new
# items take slots 3 to 5; 2279 and 2280 share the one ring.
CHOICES = {
    2240: (3, ("ulq_khazmul_wardens_pauldrons", "ulq_chamberwalkers_jerkin", "ulq_chamberscribes_drape")),
    1360: (1, ("ulq_treasure_guards_girdle", "ulq_cartographers_slippers")),
    17: (1, ("ulq_reagent_runners_legplates", "ulq_sporewalkers_cap")),
    2279: (1, ("ulq_platinum_disc_signet",)),
    2280: (1, ("ulq_platinum_disc_signet",)),
}
# quest -> the item level its choices take (quest level + 5)
QUEST_ILEVEL = {2240: 45, 1360: 48, 17: 47, 2279: 52, 2280: 52}
# lock entry -> (quality, item level) this WP sets (the stock items raised) or leaves as they were
LOCK_RAISED = {9626: (BLUE, 45), 9627: (BLUE, 45), 6723: (EPIC, 50)}
LOCK_KEPT = {4980: (GREEN, 43), 4746: (GREEN, 45), 9522: (GREEN, 41), 10358: (GREEN, 41), 10359: (GREEN, 41)}

# the armor type and slot each `like` item has (class 4: subclass 1 cloth, 2 leather, 4 plate; jewelry none)
LIKE_SLOT = {
    9971: ("plate", "shoulders"), 7477: ("leather", "chest"), 8277: ("plate", "waist"), 14250: ("cloth", "feet"),
    10091: ("plate", "legs"), 9921: ("leather", "head"), 10710: (None, "ring"), 9938: ("cloth", "back"),
}
FACTION_VOICE = ("Horde", "Alliance", "Thrall", "Warchief", "Forsaken", "Stormwind", "Orgrimmar", "Ironforge",
                 "Dun Morogh", "Loch Modan", "Thelsamar", "Stormpike", "Ironband")

# the statements that rewrite quest text
TEXT_UPDATES = ("UPDATE `quest_template` SET `LogDescription`", "UPDATE `quest_template` SET `QuestDescription`",
                "UPDATE `quest_template` SET `QuestCompletionLog`", "UPDATE `quest_offer_reward`")

# the fail-closed name guard of a reward UPDATE
NAME_GUARD = re.compile(r"AND EXISTS \(SELECT 1 FROM `item_template` WHERE `entry` = (\d+) AND `name` = "
                        r"'((?:[^']|'')*)'\)")

# the entrance spot (HANDOFF 4.Q, the designer 2026-11-24) and the End spot (the instance's kEndNpcSpot)
ENTRANCE = (-235.77, 52.09, -46.04, 0.24)
END_SPOT = (75.69, 252.78, -52.20, 1.09)
# the section 2 start landing (areatrigger 902) and its giver spot
S2_LANDING = (-214.02, 383.607, -38.77, 0.5)
# the quest objects: entry -> count, the template's faction 0 and loot are the stock rows
OBJECTS = {2743: 8, 124389: 1, 126260: 1, 126049: 10}
LAST_GO_GUID = 3014119
# caps needed (it was 12): 17 and its Horde copy 2202
CAPS_NEEDED = 8
CAP_QUESTS = (17, 2202)
SHAPE_NOTE = {2743: "urn", 124389: "Krom", 126260: "Ancient", 126049: "cap"}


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
        m = re.match(r"(\d+) (ulq_\w+) normal\b", line)
        if m:
            assert m.group(2) not in minted, m.group(2)
            minted[m.group(2)] = int(m.group(1))
    return minted


def _room_boxes() -> dict[str, tuple[float, float, float, float]]:
    """kReveloshRoom, kDwarvesRoom, kIronayaRoom of the header: (x0, x1, y0, y1)."""
    text = HEADER.read_text(encoding="utf-8")
    boxes = {}
    for name in ("kReveloshRoom", "kDwarvesRoom", "kIronayaRoom"):
        m = re.search(rf"RoomBox constexpr {name}\{{\s*(-?[\d.]+)f,\s*(-?[\d.]+)f,\s*(-?[\d.]+)f,\s*(-?[\d.]+)f", text)
        assert m, name
        boxes[name] = tuple(float(g) for g in m.groups())
    return boxes


class TestExplorer(unittest.TestCase):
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
        cls.row = next(r for r in cls.reg.creature_templates if int(r["entry"]) == EXPLORER)

    def test_a_civilian_quest_giver_friendly_to_both_factions(self):
        row = self.row
        self.assertEqual(row["name"], "Prospector Durga Copperdig")
        self.assertEqual(row["subname"], "Explorers' League")
        self.assertEqual(int(row["faction"]), 35)
        self.assertEqual(int(row["npcflag"]), 2)
        self.assertEqual(int(row["flags_extra"]), 2)
        self.assertEqual((int(row["minlevel"]), int(row["maxlevel"])), (40, 40))
        self.assertEqual(row["AIName"], "")
        self.assertEqual(row["ScriptName"], "")
        self.assertEqual(int(row["lootid"]), 0)
        self.assertEqual(int(row["gossip_menu_id"]), 0)
        self.assertEqual(int(row["MovementType"]), 0)
        self.assertEqual(int(row["difficulty_entry_1"] or 0), 0, "no heroic body: he is normal only")

    def test_the_look_is_two_stock_explorers_league_dwarves(self):
        models = [m for m in self.reg.creature_template_models if int(m["CreatureID"]) == EXPLORER]
        self.assertEqual([int(m["CreatureDisplayID"]) for m in models], [1665, 1650])
        self.assertEqual([int(m["Idx"]) for m in models], [0, 1])
        self.assertEqual({float(m["Probability"]) for m in models}, {1.0})

    def test_the_heroic_call_keeps_him_normal_only(self):
        self.assertRegex(DUNGEON_FILE.read_text(encoding="utf-8"), r"normal_only_creatures=\(301290,\)")

    def test_he_sits_in_the_dungeons_creature_reservation(self):
        self.assertEqual(id_blocks.out_of_reservation("uldaman", {"creature": [EXPLORER]}), [])

    def test_the_instance_summons_this_entry_at_the_end_spot_on_normal_only(self):
        text = HEADER.read_text(encoding="utf-8")
        self.assertRegex(text, r"NPC_EXPLORER\s*=\s*301290")
        num = r"\s*([-\d.]+)f"
        m = re.search(rf"Point3 constexpr kEndNpcSpot\{{{num},{num},{num},{num}\s*\}}", text)
        self.assertIsNotNone(m)
        self.assertEqual(tuple(float(g) for g in m.groups()), END_SPOT)
        self.assertRegex(text, r"EndNpcStands\(bool heroic, std::uint32_t archaedasSlot\)\s*\{\s*return !heroic &&")

    def test_the_quests_file_declares_only_him(self):
        declared = {int(r["entry"]) for r in self.reg.creature_templates}
        self.assertIn(EXPLORER, declared)
        file_text = (NPC_DIR / "dungeon_quests.py").read_text(encoding="utf-8")
        self.assertEqual(re.findall(r"creature_template\(\s*(\w+)", file_text), ["EXPLORER"])
        self.assertEqual(re.findall(r"^EXPLORER = (\d+)", file_text, re.M), [str(EXPLORER)])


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
        self.assertEqual(len(rows), 2, "the entrance and the section 2 start; the End spot is the instance's")
        out = {}
        for row in rows:
            fields = [f.strip() for f in row.split(",")]
            # guid, id, map, zoneId, areaId, spawnMask, phaseMask, equipment_id, x, y, z, o, respawn, MovementType
            self.assertEqual(fields[1:3], [str(EXPLORER), "70"])
            self.assertEqual(fields[5], "1", "spawnMask 1: normal only")
            self.assertEqual(fields[13], "0", "standing still")
            out[int(fields[0])] = tuple(float(v) for v in fields[8:12])
        return out

    def test_the_entrance_spawn_is_the_designers_spot(self):
        self.assertEqual(self._spawn_rows()[3012900], ENTRANCE)

    def test_the_second_spawn_stands_in_the_section_2_start_pocket_facing_the_landing(self):
        spots = self._spawn_rows()
        self.assertEqual(sorted(spots), [3012900, 3012901])
        x, y, z, o = spots[3012901]
        dist = math.hypot(x - S2_LANDING[0], y - S2_LANDING[1])
        self.assertTrue(3.0 <= dist <= 8.0, f"a few yards off the Finder start: {dist:.1f}")
        self.assertLess(abs(z - S2_LANDING[2]), 0.5, "on the landing's floor")
        # the pocket of the NAVMESH report: x -221 to -190, y 375 to 408
        self.assertTrue(-221 <= x <= -190 and 375 <= y <= 408, (x, y))
        # he faces the landing (orientation 0 is +x, counter-clockwise toward +y)
        want = math.atan2(S2_LANDING[1] - y, S2_LANDING[0] - x) % (2 * math.pi)
        self.assertLess(abs((o - want + math.pi) % (2 * math.pi) - math.pi), 0.1, (o, want))
        self.assertIn("DELETE FROM `creature` WHERE `id` = 301290 AND `guid` IN (3012900, 3012901)", self.code)

    def test_the_guids_are_free_of_the_builds_other_spawns(self):
        others = ""
        for path in (REPO_ROOT / "data" / "sql" / "updates" / "pending_db_world").glob("rev_*.sql"):
            if path != SQL:
                others += path.read_text(encoding="utf-8", errors="replace")
        for guid in ["3012900", "3012901"] + [str(g) for g in range(3014100, LAST_GO_GUID + 1)]:
            self.assertNotRegex(others, rf"\(\s*{guid}\s*,", f"guid {guid} is another file's")

    def test_starters_and_enders(self):
        def rows(table):
            m = re.search(rf"INSERT INTO `{table}` \(`id`, `quest`\) VALUES\s*(.*?);", self.text, re.S)
            self.assertIsNotNone(m, table)
            return {(int(a), int(b)) for a, b in re.findall(r"\((\d+),\s*(\d+)\)", m.group(1))}
        self.assertEqual(rows("creature_queststarter"), {(EXPLORER, q) for q in EXPLORER_QUESTS})
        self.assertEqual(rows("creature_questender"), {(EXPLORER, q) for q in EXPLORER_QUESTS})
        self.assertNotRegex(self.code, r"\(301290,\s*(2342|2202)\)", "the Horde copies stay the city givers'")

    def test_the_five_faction_quests_become_neutral_with_no_reputation(self):
        stmt = self._stmt("UPDATE `quest_template` SET `AllowableRaces` = 0", r"`ID` IN")
        where = stmt[_where_at(stmt):]
        for quest in NEUTRALIZED:
            self.assertRegex(where, rf"\b{quest}\b")
        self.assertIn("`AllowableRaces` = 1101", where)
        for quest in (709, 2418, 2342, 2202):
            self.assertNotRegex(where, rf"\b{quest}\b")
        cleared = [s for s in self.stmts if "`RewardFactionID1` = 0" in s]
        quests = set()
        for s in cleared:
            where = s[_where_at(s):]
            quests |= {int(q) for q in re.findall(r"\b(\d{1,4})\b", where.split("AND")[0])}
            for slot in range(1, 6):
                for col in ("RewardFactionID", "RewardFactionValue", "RewardFactionOverride"):
                    self.assertIn(f"`{col}{slot}` = 0", s)
        self.assertEqual(quests, {2240, 704, 1360, 17}, "2398 gives none; 709 and 2418 keep theirs")

    def test_the_finder_band_minimum_level(self):
        stmt = self._stmt("UPDATE `quest_template` SET `MinLevel`", r"`ID` = 17")
        self.assertIn("`MinLevel` = 35", stmt)
        self.assertIn("`MinLevel` = 38", stmt[_where_at(stmt):])

    def test_the_chains(self):
        s = self._stmt("UPDATE `quest_template` SET `RewardNextQuest`", r"`ID` = 739")
        self.assertRegex(s, r"`RewardNextQuest` = 0 WHERE `ID` = 739 AND `RewardNextQuest` = 704$")
        s = self._stmt("UPDATE `quest_template_addon` SET `PrevQuestID`", r"`ID` = 704")
        self.assertIn("`PrevQuestID` = 739", s[_where_at(s):])
        s = self._stmt("UPDATE `quest_template_addon` SET `PrevQuestID`", r"`ID` = 17")
        self.assertIn("`PrevQuestID` = 2500", s[_where_at(s):])
        g1 = self._stmt("UPDATE `quest_template_addon` SET `ExclusiveGroup`", r"1360")
        self.assertRegex(g1, r"`ExclusiveGroup` = 1360 WHERE `ID` IN \(1360, 2342\) AND `ExclusiveGroup` = 0$")
        g2 = self._stmt("UPDATE `quest_template_addon` SET `ExclusiveGroup`", r"2202")
        self.assertRegex(g2, r"`ExclusiveGroup` = 17 WHERE `ID` IN \(17, 2202\) AND `ExclusiveGroup` = 0$")
        s = self._stmt("UPDATE `quest_template_addon` SET `NextQuestID`", r"`ID` = 17")
        self.assertRegex(s, r"`NextQuestID` = 2203 WHERE `ID` = 17 AND `NextQuestID` = 0$")
        # the open-world quests and 2398 / 2240 keep their stock chain; 2278 is untouched
        self.assertNotRegex(self.code, r"`ID` = 2398 AND `(?:Prev|Next)|`ID` = 2240 AND `(?:Prev|Next)")

    def test_open_world_quests_take_xp_difficulty_9(self):
        a = self._stmt("UPDATE `quest_template` SET `RewardXPDifficulty`", r"`ID` = 1139")
        self.assertRegex(a, r"`RewardXPDifficulty` = 9 WHERE `ID` = 1139 AND `RewardXPDifficulty` = 7$")
        b = self._stmt("UPDATE `quest_template` SET `RewardXPDifficulty`", r"`ID` IN")
        self.assertRegex(b, r"`RewardXPDifficulty` = 9 WHERE `ID` IN \(2279, 2280\) AND `RewardXPDifficulty` = 6$")
        self.assertNotRegex(self.code, r"`ID` = 2278 ")

    def test_an_alleum_drops_at_eighty_percent_only_from_the_entries_that_stand_inside(self):
        stmt = self._stmt("UPDATE `creature_loot_template`", r"`Item` = 8052")
        self.assertIn("`Chance` = 80", stmt)
        where = stmt[_where_at(stmt):]
        self.assertIn("`Chance` = 55", where)
        entries = {int(e) for e in re.search(r"`Entry` IN \(([^)]*)\)", where).group(1).split(",")}
        # R-Q-M1: 4844 Surveyor, 4845 Ruffian and 4846 Digger stand only in the Badlands (live, 77 spawns, none on map
        # 70): "outside stays stock" (s7 #30 A) means they are not in the list; 7091 has no spawn at all and may stay
        self.assertEqual(entries, {4847, 4848, 4849, 7030, 7091, 7290})
        self.assertFalse(entries & {4844, 4845, 4846})
        self.assertNotIn("8009", stmt, "Dentrium is 80% already")

    def _objects(self):
        m = re.search(r"INSERT INTO `gameobject`.*?VALUES\s*(.*?);\s*$", self.code, re.S | re.M)
        self.assertIsNotNone(m)
        rows = re.findall(r"\(([^()]*(?:'[^']*(?:''[^']*)*'[^()]*)*)\)", m.group(1))
        out = []
        for row in rows:
            fields = [f.strip() for f in re.split(r",(?=(?:[^']*'[^']*')*[^']*$)", row)]
            out.append(dict(guid=int(fields[0]), id=int(fields[1]), map=int(fields[2]), mask=int(fields[5]),
                            phase=int(fields[6]), x=float(fields[7]), y=float(fields[8]), z=float(fields[9]),
                            respawn=int(fields[15])))
        return out

    def test_the_moved_quest_objects(self):
        objs = self._objects()
        self.assertEqual(len(objs), 20)
        counts = {}
        for o in objs:
            counts[o["id"]] = counts.get(o["id"], 0) + 1
            self.assertEqual((o["map"], o["phase"]), (70, 1))
            self.assertIn(o["mask"], (1, 3))
        self.assertEqual(counts, OBJECTS)
        self.assertEqual(sorted(o["guid"] for o in objs), list(range(3014100, LAST_GO_GUID + 1)))
        self.assertIn("DELETE FROM `gameobject` WHERE `id` IN (2743, 124389, 126260, 126049) AND `guid` BETWEEN "
                      f"3014100 AND {LAST_GO_GUID}", self.code)
        # R-Q-m1 / decision 10 B: every new object is spawnMask 3 (the heroic write run puts the stock ones there too)
        self.assertEqual({o["mask"] for o in objs}, {3})

    def test_the_caps_needed_drop_to_eight_and_every_text_agrees(self):
        """17 and its Horde copy 2202 ask for 8 caps (was 12): the count, the log line and the description."""
        for quest in CAP_QUESTS:
            stmt = next(s for s in self.stmts if s.startswith("UPDATE `quest_template` SET")
                        and re.search(rf"WHERE `ID` = {quest}\b", s) and "RequiredItemCount1" in s[:_where_at(s)])
            new, where = stmt[:_where_at(stmt)], stmt[_where_at(stmt):]
            self.assertIn(f"`RequiredItemCount1` = {CAPS_NEEDED}", new, quest)
            self.assertIn("`RequiredItemId1` = 8047 AND `RequiredItemCount1` = 12", where, quest)
            self.assertIn(f"Bring {CAPS_NEEDED} Magenta Fungus Caps", new, quest)
            self.assertIn("Bring 12 Magenta Fungus Caps", where, quest)
            self.assertIn("bring me eight caps", new, quest)
            self.assertIn("bring me a dozen caps", where, quest)
            for word in ("12", "dozen", "twelve"):
                self.assertNotIn(word, new, f"{quest}: the old count survives in the new text ({word})")

    def test_a_section_one_run_alone_can_finish_the_caps(self):
        """R-Q view 2: the new clusters alone give the caps needed (two stock ones in section 1 come on top)."""
        caps = [o for o in self._objects() if o["id"] == 126049]
        self.assertGreaterEqual(len(caps), CAPS_NEEDED)
        self.assertEqual(len(caps) + 2, 12, "10 new and the 2 stock section 1 clusters: 12 for a need of 8")

    def test_the_spots_are_in_section_one_outside_the_boss_arenas_and_apart(self):
        objs = self._objects()
        boxes = _room_boxes()
        for o in objs:
            self.assertTrue(o["x"] <= -195 and o["y"] <= 295, f"{o['guid']}: section 1 (front door to Ironaya)")
            for name, (x0, x1, y0, y1) in boxes.items():
                dx = max(x0 - o["x"], 0, o["x"] - x1)
                dy = max(y0 - o["y"], 0, o["y"] - y1)
                self.assertGreaterEqual(math.hypot(dx, dy), 4.0, f"{o['guid']} is inside {name}'s arena guard")
        for i, a in enumerate(objs):
            for b in objs[i + 1:]:
                self.assertGreaterEqual(math.hypot(a["x"] - b["x"], a["y"] - b["y"]), 5.0,
                                        f"{a['guid']} and {b['guid']} stand on each other")
        self.assertGreaterEqual(min(math.hypot(o["x"] - ENTRANCE[0], o["y"] - ENTRANCE[1]) for o in objs), 5.0)

    def test_every_update_is_guarded(self):
        for s in self.stmts:
            if s.startswith("UPDATE"):
                where = s[_where_at(s):]
                self.assertRegex(where, r"`\w+` (?:=|IN) ", s[:80])
                self.assertIn(" AND `", where, "needs a stock-value guard: " + s[:80])

    def test_deletes_come_before_their_inserts(self):
        for table, key in (("creature", "guid` IN (3012900, 3012901)"), ("gameobject", "guid` BETWEEN 3014100"),
                           ("creature_queststarter", "id` = 301290"), ("creature_questender", "id` = 301290")):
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

    def test_log_lines_name_the_explorer(self):
        seen = set()
        for s in self.stmts:
            if not s.startswith("UPDATE `quest_template` SET"):
                continue
            new = s[:_where_at(s)]
            m = re.search(r"`QuestCompletionLog` = '((?:[^']|'')*)'", new)
            if not m:
                continue
            quest = int(re.search(r"WHERE `ID` = (\d+)\b", s).group(1))
            self.assertIn("Prospector Durga Copperdig", m.group(1), quest)
            seen.add(quest)
        self.assertEqual(seen, set(EXPLORER_QUESTS) - {2398}, "2398 has no completion log (a talk step)")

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
            where_ids = re.search(r"WHERE `ID` (?:= (\d+)|IN \(([\d, ]+)\))", s)
            quests = ([int(where_ids.group(1))] if where_ids.group(1)
                      else [int(q) for q in where_ids.group(2).split(",")])
            for quest in quests:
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
            if quest == 2280:
                continue   # 2279 and 2280 are one UPDATE
            stmt = next(s for s in self.stmts if s.startswith("UPDATE `quest_template` SET")
                        and re.search(rf"WHERE `ID` (?:= {quest}\b|IN \([\d, ]*{quest}\b)", s)
                        and "RewardChoiceItemID" in s[:_where_at(s)])
            guards = NAME_GUARD.findall(stmt[_where_at(stmt):])
            want = [(str(choices[quest][first + i]), ITEMS[key][0].replace("'", "''")) for i, key in enumerate(keys)]
            self.assertEqual(guards, want, f"{quest}: one guard per new item, in slot order")
            self.assertNotIn("OR ", stmt[_where_at(stmt):], f"{quest}: the guards are ANDed")
            self.assertEqual(stmt.count("SELECT"), len(keys), quest)

    def test_each_quest_gives_its_own_slots(self):
        choices = self._choices()
        self.assertEqual(set(choices), set(CHOICES))
        for quest, (first, keys) in CHOICES.items():
            self.assertEqual(sorted(choices[quest]), list(range(first, first + len(keys))), quest)
        # 2240 keeps the stock 9626 and 9627 in slots 1 and 2: the UPDATE is guarded on them and on the free slots
        stmt = next(s for s in self.stmts if re.search(r"WHERE `ID` = 2240\b", s) and "RewardChoiceItemID3" in s)
        self.assertRegex(stmt[_where_at(stmt):], r"`RewardChoiceItemID1` = 9626 AND `RewardChoiceItemID2` = 9627 AND "
                                                 r"`RewardChoiceItemID3` = 0\s+AND `RewardChoiceItemID4` = 0 AND "
                                                 r"`RewardChoiceItemID5` = 0")
        self.assertEqual(choices[2279], choices[2280], "one ring for both endings")

    def test_the_choice_ids_follow_the_declaration_order(self):
        choices = self._choices()
        by_key = {key: choices[quest][first + i] for quest, (first, keys) in CHOICES.items() if quest != 2280
                  for i, key in enumerate(keys)}
        self.assertEqual(sorted(by_key), sorted(ITEMS))
        ids = [by_key[key] for key in ITEMS]   # declaration order
        self.assertEqual(len(set(ids)), len(ids))
        self.assertEqual(ids, list(range(ids[0], ids[0] + len(ids))), "the write run mints in declaration order")
        self.assertEqual(ids[-1], by_key["ulq_chamberscribes_drape"], "the fifth blue is declared (and minted) last")

    def test_the_choices_are_the_minted_ids(self):
        minted = _minted()
        if not minted and os.environ.get("ULQ_REQUIRE_MINTED"):
            self.fail("ULQ_REQUIRE_MINTED is set and item_ids.lock has no ulq_ line: run the write run first")
        if not minted:
            self.skipTest("item_ids.lock has no ulq_ line yet: the write run has not minted the quest rewards")
        self.assertEqual(sorted(minted), sorted(ITEMS))
        choices = self._choices()
        for quest, (first, keys) in CHOICES.items():
            self.assertEqual([choices[quest][first + i] for i in range(len(keys))], [minted[k] for k in keys],
                             f"{quest}: deploy step: set the ids of item_ids.lock into the SQL")

    def test_stock_rewards_money_and_the_other_quests_are_not_touched(self):
        self.assertNotRegex(self.code, r"RewardMoney|RewardItem\d|RewardOrRequiredMoney")
        for stmt in self.stmts:
            if stmt.startswith("UPDATE"):
                self.assertNotRegex(stmt[:_where_at(stmt)],
                                    r"`RewardChoiceItemID\d` = (9522|10358|10359|4980|4746|9626|9627)\b")
        self.assertNotIn("INSERT INTO `quest_template`", self.text)
        self.assertEqual(re.findall(r"\b901[0-9]{2}\b", self.code), [], "no id of the 90100-90199 quest block")


class TestItems(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.reg = _load_items_registry()
        cls.decls = {e["id"]: e["_decl"] for e in cls.reg.item_declarations if e["id"].startswith("ulq_")}

    def test_the_eight_items(self):
        self.assertEqual(list(self.decls), list(ITEMS), "declaration order is the mint order")
        for key, (name, quality, ilvl, like, primary, secondary, share) in ITEMS.items():
            d = self.decls[key]
            self.assertEqual((d.name, d.quality, d.ilvl, d.like, d.primary, d.secondary, d.primary_share),
                             (name, quality, ilvl, like, primary, secondary, share), key)
            self.assertEqual(d.required_level, 0, key)
            self.assertEqual(d.ladder.name, "quest_reward", key)

    def test_levels_follow_the_quest_levels(self):
        for quest, (_first, keys) in CHOICES.items():
            for key in keys:
                self.assertEqual(self.decls[key].ilvl, QUEST_ILEVEL[quest], f"{quest} {key}: quest level + 5")
        self.assertTrue(all(d.ilvl <= 55 for d in self.decls.values() if d.quality == GREEN))
        self.assertTrue(all(d.ilvl <= 60 for d in self.decls.values()))

    def test_qualities_follow_the_quests(self):
        quality = {2240: BLUE, 1360: GREEN, 17: GREEN, 2279: EPIC, 2280: EPIC}
        for quest, (_first, keys) in CHOICES.items():
            for key in keys:
                self.assertEqual(self.decls[key].quality, quality[quest], f"{quest} {key}")

    def test_the_roles_the_handoff_names(self):
        def primaries(quest):
            return [(self.decls[k].primary or "none").split()[0] for k in CHOICES[quest][1]]
        self.assertEqual(primaries(2240), ["Strength", "Agility", "Intellect"],
                         "a plate tank piece, a leather Agility piece and the Intellect cloak for the caster")
        self.assertEqual(primaries(1360), ["Strength", "Intellect"], "tank, Intellect caster")
        self.assertEqual(primaries(17), ["Strength", "Agility"])
        self.assertEqual(primaries(2279), ["none"], "a ring takes no primary (ruling 18)")
        self.assertEqual(self.decls["ulq_khazmul_wardens_pauldrons"].secondary, "Parry/Mastery")  # ruling 12
        self.assertEqual(self.decls["ulq_treasure_guards_girdle"].secondary, "Parry (Solo)")

    def test_slots_and_armor_types(self):
        by_primary = {"Strength": "plate", "Agility": "leather", "Intellect": "cloth", "Spirit": "cloth"}
        for key, d in self.decls.items():
            if d.primary:
                self.assertEqual(LIKE_SLOT[d.like][0], by_primary[d.primary.split()[0]], f"{key}: the armor type")
        self.assertEqual(LIKE_SLOT[self.decls["ulq_cartographers_slippers"].like], ("cloth", "feet"))
        # the two blues of The Hidden Chamber and each green pair are different slots
        for quest in (2240, 1360, 17):
            slots = [LIKE_SLOT[self.decls[k].like][1] for k in CHOICES[quest][1]]
            self.assertEqual(len(set(slots)), len(slots), quest)

    def test_ruling_24_no_tank_stat_on_a_ring_or_an_intellect_item(self):
        for key, d in self.decls.items():
            tank = any(word in d.secondary for word in ("Dodge", "Parry", "Block"))
            if tank:
                self.assertIn(d.primary.split()[0], ("Strength", "Agility"), f"{key}: ruling 24")
            if LIKE_SLOT[d.like][1] == "ring":
                self.assertFalse(tank, key)
                self.assertIsNone(d.primary, key)
                self.assertIn("Versatility", d.secondary, "a ring takes Versatility plus others")

    def test_roles_are_distinct_within_each_quest(self):
        for quest, (_first, keys) in CHOICES.items():
            pairs = [(self.decls[k].primary, self.decls[k].secondary) for k in keys]
            self.assertEqual(len(set(pairs)), len(pairs), quest)

    def test_shape_size_follows_quality(self):
        for key, d in self.decls.items():
            if d.quality == GREEN:
                self.assertIn("(Solo)", d.secondary, key)
                self.assertEqual(d.primary_share, 8000, key)
            elif d.primary:
                self.assertNotIn("(Solo)", d.secondary, key)
                self.assertEqual(d.primary_share, 6000, key)
            else:
                self.assertEqual(d.primary_share, 0, key)
                self.assertEqual(d.secondary.count("/"), 2, "the epic ring: three secondaries")

    def test_every_shape_stat_rounds_to_a_point(self):
        stats = materialized_tier_stats(self.decls)
        self.assertEqual(sorted(stats), sorted(ITEMS))
        for key, tiers in stats.items():
            d = self.decls[key]
            for tier, got in tiers.items():
                for stat, value in got.items():
                    self.assertGreaterEqual(value, 1, f"{key} {tier}: stat {stat} rounds to 0 ({got})")
                want = (1 if d.primary else 0) + (1 if d.quality == GREEN else 3 if not d.primary else 2)
                self.assertEqual(len(got), want, f"{key} {tier}: {got}")

    def test_names_are_unique_across_the_declarations(self):
        names = [e["_decl"].name for e in self.reg.item_declarations if e["_decl"].name]
        for key, (name, *_rest) in ITEMS.items():
            self.assertEqual(names.count(name), 1, f"{key}: the name {name!r} is declared once")


class TestLock(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.lines = {}
        for line in LOCK.read_text(encoding="utf-8").splitlines():
            if line and not line.startswith("#"):
                fields = line.split("#")[0].split()
                cls.lines[int(fields[0])] = fields

    def test_the_raised_stock_rewards(self):
        for entry, (quality, ilvl) in LOCK_RAISED.items():
            fields = self.lines[entry]
            self.assertEqual((int(fields[2]), int(fields[3])), (quality, ilvl), entry)
        # the two Hidden Chamber blues keep their primaries (Strength 22, Spirit 71) and a pair of secondaries at 60%
        self.assertEqual((self.lines[9626][4], self.lines[9626][6]), ("22", "6000"))
        self.assertEqual((self.lines[9627][4], self.lines[9627][6]), ("71", "6000"))
        # the Medal is a neck: no primary, and Haste + Versatility (shape 35, the Lodestar's; R-Q-m2: it keeps the stock
        # Haste)
        self.assertEqual((self.lines[6723][4], self.lines[6723][6]), ("0", "0"))
        self.assertEqual(int(self.lines[6723][5]), 35)

    def test_the_kept_stock_rewards_are_untouched(self):
        for entry, (quality, ilvl) in LOCK_KEPT.items():
            fields = self.lines[entry]
            self.assertEqual((int(fields[2]), int(fields[3])), (quality, ilvl), entry)

    def test_the_new_items_are_not_lock_lines(self):
        """quest_rewards.lock is for stock items (`item(base=)`); the new ones are declarations."""
        self.assertEqual(set(self.lines) & set(_minted().values()), set())


if __name__ == "__main__":
    unittest.main()
