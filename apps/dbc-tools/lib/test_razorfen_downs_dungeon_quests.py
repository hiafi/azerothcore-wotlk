"""
Razorfen Downs build, the dungeon quests WP (HANDOFF 4.Q, section 7 #39 to #42 A; the dungeon doc's Dungeon quests
walkthrough, rulings 5, 17 and 31 to 35): the two quest NPCs, Malcin's template, Belnistrasz's flag, the seven reward
items, the four stock reward lock lines and the hand SQL rev_dungeon_quests_razorfen_downs.sql.

Checks:
  - the SQL: 3341 goes neutral without its Undercity reputation at minimum 32, its stock sword becomes choice slot 1
    and slots 2-5 the new blues (a separate name-guarded UPDATE: split guards), and it shares an ExclusiveGroup with
    3636; 3525 loses its 3523 prerequisite and keeps its event flag; 3523 loses its Oathstone; 6521 goes neutral at 32
    and loses its 6522 prerequisite; 90124 (Den of Evil) by upsert with its fail-closed clear; the text UPDATEs are
    guarded on the stock text; Belnistrasz's gossip (two texts, the second once the Idol is DONE) and the entrance
    greeting; the starters and enders per the walkthrough (Belnistrasz gives and ends nothing); the entrance spawn at
    the designer's spot with spawnMask 1; no reward is looked up by name; every reward item's AllowableRace is all and
    no quest drop or reward is faction flagged (LS B28, live);
  - kill credit: 3341's skull drops from Amnennar's normal entry (his heroic body copies it), 90124's four objectives
    are normal entries, Mordresh's two skeletons carry KillCredit1 7343, and the Idol credits 3525 at Plaguemaw's death
    for every map player holding it (C++ source);
  - the NPCs: faction 35 civilians at level 40 in Q's slice with no AI, script or loot and V's looks; the entrance NPC
    npcflag 3 with its greeting menu, the end NPC npcflag 2; Malcin level 37 elite with two elite trash's health;
    Belnistrasz npcflag 1; the entrance NPC and Malcin normal only, the end NPC not;
  - the items: `rfdq_` declarations in mint order with the walkthrough's names, slots, roles and shapes; ruling 24; the
    stock lock lines (the walkthrough's shapes); the seven ids are the next mint ids after the gear's, and once the
    write run has minted them the SQL's literals are exactly the lock's.

Run directly:

    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_razorfen_downs_dungeon_quests.py

After the deploy's write run, with the minted-ids check made mandatory (without the variable it is skipped while
item_ids.lock has no rfdq_ line):

    RFDQ_REQUIRE_MINTED=1 apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_razorfen_downs_dungeon_quests.py

It must print OK with no skip. A failure in test_the_choices_are_the_minted_ids means the ids moved: put the ids of
item_ids.lock into the SQL (and its name guards).
"""

from __future__ import annotations

import os
import re
import sys
import unittest
from pathlib import Path

TOOL_ROOT = Path(__file__).resolve().parents[1]
REPO_ROOT = TOOL_ROOT.parents[1]
sys.path.insert(0, str(TOOL_ROOT))

from lib.test_hard_mode_item_effects import _load_items_registry, materialized_tier_stats  # noqa: E402

PENDING = REPO_ROOT / "data" / "sql" / "updates" / "pending_db_world"
SQL = PENDING / "rev_dungeon_quests_razorfen_downs.sql"
LOCK = TOOL_ROOT / "source" / "items" / "quest_rewards.lock"
ID_LOCK = TOOL_ROOT / "source" / "items" / "item_ids.lock"
ITEMS_DIR = TOOL_ROOT / "source" / "items"
DUNGEON_FILE = TOOL_ROOT / "source" / "world" / "dungeons" / "razorfen_downs.py"
MODULE_DIR = REPO_ROOT / "modules" / "mod-dungeon-bosses" / "src" / "RazorfenDowns"
HEADER = MODULE_DIR / "RazorfenDownsRework.h"

ENTRANCE, END, MALCIN, BELNISTRASZ = 301996, 301997, 12865, 8516
DEN = 90124
END_QUEST, IDOL_QUEST, SCOURGE, ALLIANCE = 3341, 3525, 3523, 6521
LIGHT = 3636
DUNGEON_QUESTS = (END_QUEST, IDOL_QUEST, ALLIANCE, DEN)
AMNENNAR, PLAGUEMAW = 7358, 7356
DEN_OBJECTIVES = ((7346, 10), (7343, 10), (7329, 6), (7347, 6))
FLOCK = (301979, 301980)
SPAWN_GUID = 3019960

# key: (name, like, quality, item level, primary shape, secondary shape): declaration order is the mint order, and the
# order the SQL's slots take them (3341 slots 2-5, 90124 slots 1-3)
NEW_ITEMS = {
    "rfdq_bulwark_of_the_vanquisher": ("Bulwark of the Vanquisher", 7465, 3, 42, "Strength (Solo)", "Block/Mastery"),
    "rfdq_thawed_chain_leggings": ("Thawed Chain Leggings", 7455, 3, 42, "Agility (Solo)", "Haste/Mastery"),
    "rfdq_mantle_of_the_broken_link": ("Mantle of the Broken Link", 14243, 3, 42, "Intellect (Solo)", "Crit/Mastery"),
    "rfdq_wraps_of_the_quiet_downs": ("Wraps of the Quiet Downs", 4042, 3, 42, "Spirit (Solo)", "Haste/Versatility"),
    "rfdq_gravewardens_legguards": ("Gravewarden's Legguards", 14840, 2, 42, "Strength (Solo)", "Dodge (Solo)"),
    "rfdq_barrowbreaker_gauntlets": ("Barrowbreaker Gauntlets", 10087, 2, 42, "Strength (Solo)", "Mastery (Solo)"),
    "rfdq_band_of_the_quiet_dead": ("Band of the Quiet Dead", 5008, 2, 42, None, "Versatility (Solo)"),
}
# the slot each `like` item has (live item_template, SELECT 2026-12-13): armor kind, slot
LIKE_SLOT = {
    7465: ("shield", "off-hand"), 7455: ("mail", "legs"), 14243: ("cloth", "shoulders"), 4042: ("cloth", "hands"),
    14840: ("plate", "legs"), 10087: ("plate", "hands"), 5008: ("ring", "finger"),
}
FIRST_ID = 76994   # the gear mints up to 76993 (rfd_hand_of_the_coldbringer empowered_3); these seven follow
LAST_ID = FIRST_ID + len(NEW_ITEMS) - 1
QUEST_SLOTS = {   # quest: {slot: item id}
    END_QUEST: {2: FIRST_ID, 3: FIRST_ID + 1, 4: FIRST_ID + 2, 5: FIRST_ID + 3},
    DEN: {1: FIRST_ID + 4, 2: FIRST_ID + 5, 3: FIRST_ID + 6},
}
TANK_WORDS = ("Dodge", "Parry", "Block")
NAME_GUARD = re.compile(r"EXISTS \(SELECT 1 FROM `item_template` WHERE `entry` = (\d+) AND `name` = '((?:[^']|'')*)'\)")
ENDER_TEXT = "Rhenstrasz at the entrance of Razorfen Downs, or to Selastrasz at the summit"


def _code(text: str) -> str:
    return "\n".join(line for line in text.splitlines() if not line.lstrip().startswith("--"))


def _statements(text: str) -> list[str]:
    return [s.strip() for s in re.split(r";\s*\n", _code(text) + "\n") if s.strip()]


def _where_at(stmt: str) -> int:
    """Index of the statement's own WHERE: the last one before any `EXISTS (SELECT` guard (its subquery has one)."""
    cut = stmt.find("EXISTS (SELECT")
    return (stmt if cut < 0 else stmt[:cut]).rindex("WHERE")


def _minted() -> dict[str, int]:
    minted: dict[str, int] = {}
    for line in ID_LOCK.read_text(encoding="utf-8").splitlines():
        m = re.match(r"(\d+) (rfdq_\w+) normal\b", line)
        if m:
            assert m.group(2) not in minted, m.group(2)
            minted[m.group(2)] = int(m.group(1))
    return minted


def _rows(stmt: str) -> list[tuple[int, ...]]:
    return [tuple(int(v) for v in row.split(", ")) for row in re.findall(r"\(([\d, ]+)\)", stmt.split("VALUES", 1)[1])]


class TestSql(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.text = SQL.read_text(encoding="utf-8")
        cls.code = _code(cls.text)
        cls.stmts = _statements(cls.text)

    def _one(self, prefix: str, needle: str) -> str:
        found = [s for s in self.stmts if s.startswith(prefix) and needle in s]
        self.assertEqual(len(found), 1, f"{prefix} ... {needle}: {len(found)} statements")
        return found[0]

    def _slot_ids(self, stmt: str) -> dict[int, int]:
        head = stmt[:_where_at(stmt)] if stmt.startswith("UPDATE") else stmt
        return {int(slot): int(item) for slot, item in re.findall(r"`RewardChoiceItemID(\d)` = (\d+)", head)}

    def _guard_names(self, stmt: str) -> list[tuple[int, str]]:
        return [(int(i), n.replace("''", "'")) for i, n in NAME_GUARD.findall(stmt)]

    def _names_of(self, ids) -> list[tuple[int, str]]:
        names = [v[0] for v in NEW_ITEMS.values()]
        return [(i, names[i - FIRST_ID]) for i in ids]

    def test_bring_the_end_goes_neutral_with_its_sword_in_slot_1(self):
        stmt = self._one("UPDATE `quest_template` SET `AllowableRaces` = 0", f"WHERE `ID` = {END_QUEST} AND")
        head, guard = stmt[:_where_at(stmt)], stmt[_where_at(stmt):]
        for want in ("`MinLevel` = 32", "`RewardFactionID1` = 0, `RewardFactionValue1` = 0, "
                     "`RewardFactionOverride1` = 0", "`RewardItem1` = 0, `RewardAmount1` = 0",
                     "`RewardChoiceItemID1` = 10823, `RewardChoiceItemQuantity1` = 1"):
            self.assertIn(want, head)
        for want in ("`AllowableRaces` = 690", "`MinLevel` = 33", "`RewardFactionID1` = 68",
                     "`RewardFactionValue1` = 7", "`RewardItem1` = 10823", "`RewardChoiceItemID1` = 0",
                     "`RequiredItemId1` = 10420"):
            self.assertIn(want, guard)
        self.assertNotIn("EXISTS", stmt, "split guards: the stock half never waits on a new item")
        slots = self._one("UPDATE `quest_template`", f"`RewardChoiceItemID2` = {FIRST_ID},")
        self.assertEqual(self._slot_ids(slots), QUEST_SLOTS[END_QUEST])
        self.assertIn(f"`ID` = {END_QUEST} AND `RewardChoiceItemID1` = 10823", slots)
        self.assertEqual(self._guard_names(slots), self._names_of(QUEST_SLOTS[END_QUEST].values()))

    def test_the_mirrored_pair_shares_an_exclusive_group(self):
        self.assertIn(f"UPDATE `quest_template_addon` SET `ExclusiveGroup` = {END_QUEST} WHERE `ID` IN ({END_QUEST}, "
                      f"{LIGHT}) AND `ExclusiveGroup` = 0", self.stmts)
        self.assertNotRegex(self.code, rf"WHERE `ID` = {LIGHT}\b", "3636 stays stock otherwise")

    def test_the_idol_quest_and_the_left_out_talk_step(self):
        self.assertIn(f"UPDATE `quest_template_addon` SET `PrevQuestID` = 0 WHERE `ID` = {IDOL_QUEST} AND "
                      f"`PrevQuestID` = {SCOURGE}", self.stmts)
        self.assertNotRegex(self.code, r"SpecialFlags` = 0 WHERE `ID` = 3525", "3525 stays an event quest")
        self.assertIn(f"UPDATE `quest_template` SET `StartItem` = 0 WHERE `ID` = {SCOURGE} AND `StartItem` = 10682",
                      self.stmts)
        self.assertIn(f"UPDATE `quest_template_addon` SET `ProvidedItemCount` = 0 WHERE `ID` = {SCOURGE} AND "
                      "`ProvidedItemCount` = 1", self.stmts)

    def test_an_unholy_alliance_goes_neutral(self):
        stmt = self._one("UPDATE `quest_template` SET `AllowableRaces` = 0", f"WHERE `ID` = {ALLIANCE} AND")
        self.assertIn("`MinLevel` = 32", stmt[:_where_at(stmt)])
        for want in ("`AllowableRaces` = 690", "`MinLevel` = 28", "`RequiredItemId1` = 17009"):
            self.assertIn(want, stmt[_where_at(stmt):])
        self.assertIn(f"UPDATE `quest_template_addon` SET `PrevQuestID` = 0 WHERE `ID` = {ALLIANCE} AND "
                      "`PrevQuestID` = 6522", self.stmts)
        self.assertNotIn("RewardNextQuest", self.code, "6522 keeps its chain link (the accepted lockout)")

    def test_den_of_evil(self):
        den = self._one("INSERT INTO `quest_template`", f"({DEN}, ")
        self.assertIn("ON DUPLICATE KEY UPDATE", den)
        ids = ", ".join(f"{FIRST_ID + n}, 1" for n in range(4, 7))
        self.assertIn(f"({DEN}, 2, 37, 32, 722, 81, 6, 0, 8, {ids}, 0,", den)
        npcs = ", ".join(str(e) for e, _ in DEN_OBJECTIVES)
        counts = ", ".join(str(c) for _, c in DEN_OBJECTIVES)
        self.assertIn(f"{npcs}, {counts}, '', '', '', '', 0)", den)
        self.assertIn("'Den of Evil'", den)
        clear = self._one("UPDATE `quest_template`", f"WHERE `ID` = {DEN} AND NOT (")
        self.assertEqual(self._guard_names(clear), self._names_of(QUEST_SLOTS[DEN].values()))
        self.assertNotRegex(self.code, r"DELETE FROM `quest_template` ")
        for table in ("quest_template_addon", "quest_request_items", "quest_offer_reward"):
            self.assertIn(f"DELETE FROM `{table}` WHERE `ID` = {DEN}", self.stmts)

    def test_the_text_updates_are_guarded_on_the_stock_text(self):
        for quest in (END_QUEST, IDOL_QUEST, ALLIANCE):
            stmt = self._one("UPDATE `quest_template` SET `LogDescription`", f"WHERE `ID` = {quest} AND")
            head, guard = stmt[:_where_at(stmt)], stmt[_where_at(stmt):]
            self.assertRegex(guard, r"AND `LogDescription` (=|LIKE) '")
            self.assertIn("Rhenstrasz at the entrance of Razorfen Downs", head)
            self.assertIn(ENDER_TEXT, head)
            for city in ("Undercity", "Bragor", "Brownell", "Dark Lady", "Horde", "Stormwind"):
                self.assertNotIn(city, head, quest)
        for table in ("quest_request_items", "quest_offer_reward"):
            for stmt in (s for s in self.stmts if s.startswith(f"UPDATE `{table}`")):
                self.assertRegex(stmt[_where_at(stmt):], r"AND `(CompletionText|RewardText)` (=|LIKE) '")
                self.assertNotIn("Dark Lady", stmt[:_where_at(stmt)])
        self.assertNotIn("\u2014", self.text, "no em dash")
        self.assertNotIn("colour", self.text.lower())

    def test_the_gossip(self):
        self.assertIn("DELETE FROM `npc_text` WHERE `ID` IN (900127, 900128, 900129)", self.stmts)
        menus = self._one("INSERT INTO `gossip_menu`", "(5300066, 900127)")
        self.assertEqual(_rows(menus), [(5300066, 900127), (5300066, 900128), (5300067, 900129)])
        cond = self._one("INSERT INTO `conditions`", "(14, 5300066, 900128, ")
        # CONDITION_INSTANCE_INFO (13) on boss slot 4 (the Idol) == DONE (3), INSTANCE_INFO_BOSS_STATE (2)
        self.assertIn("(14, 5300066, 900128, 0, 0, 13, 0, 4, 3, 2, 0, 0, 0, '',", cond)
        idol = (MODULE_DIR / "IdolLogic.h").read_text(encoding="utf-8")
        self.assertIn("kGossipMenu = 5300066;", idol)
        self.assertRegex(HEADER.read_text(encoding="utf-8"), r"SLOT_IDOL\s*=\s*4,")

    def test_starters_and_enders(self):
        starters = _rows(self._one("INSERT INTO `creature_queststarter`", f"({ENTRANCE}, "))
        self.assertEqual(sorted(q for i, q in starters if i == ENTRANCE), sorted(DUNGEON_QUESTS))
        self.assertEqual([q for i, q in starters if i != ENTRANCE], [])
        enders = _rows(self._one("INSERT INTO `creature_questender`", f"({ENTRANCE}, "))
        self.assertEqual(sorted(q for i, q in enders if i == ENTRANCE), sorted(DUNGEON_QUESTS))
        self.assertEqual(sorted(q for i, q in enders if i == END), sorted(DUNGEON_QUESTS))
        self.assertNotIn(LIGHT, [q for _, q in starters + enders])
        for table in ("creature_queststarter", "creature_questender"):
            self.assertIn(f"DELETE FROM `{table}` WHERE `id` IN ({ENTRANCE}, {END})", self.stmts)
        self.assertIn(f"DELETE FROM `creature_queststarter` WHERE `id` = {BELNISTRASZ} AND `quest` IN ({SCOURGE}, "
                      f"{IDOL_QUEST})", self.stmts)
        self.assertIn(f"DELETE FROM `creature_questender` WHERE `id` = {BELNISTRASZ} AND `quest` = {SCOURGE}",
                      self.stmts)
        self.assertNotIn("gameobject_questender", self.code, "the brazier keeps its stock 3525 row")

    def test_the_spawn(self):
        stmt = self._one("INSERT INTO `creature`", str(SPAWN_GUID))
        self.assertIn(f"({SPAWN_GUID}, {ENTRANCE}, 129, 0, 0, 1, 1, 0, 2589.4736, 1091.4774, 52.699, 1.2568, 300,",
                      stmt)
        self.assertIn(f"DELETE FROM `creature` WHERE `guid` = {SPAWN_GUID} AND `id` = {ENTRANCE}", self.stmts)
        columns = stmt.split("(", 1)[1].split(")", 1)[0].split(",")
        self.assertEqual(len(columns), 25, "the live creature column count (RB-94)")
        from lib.test_razorfen_downs_npcs import _tuples  # noqa: PLC0415

        self.assertEqual([len(t) for t in _tuples(stmt.split("VALUES", 1)[1])], [25])
        self.assertNotRegex(self.code, rf"INSERT INTO `creature` [^;]*\({END * 10}, ", "the end NPC is a summon")
        header = HEADER.read_text(encoding="utf-8")
        self.assertRegex(header, r"NPC_ENTRANCE_NPC\s*=\s*301996,")
        self.assertRegex(header, r"NPC_END_NPC\s*=\s*301997,")
        self.assertIn("kEndNpcSpot{ 2383.3774f, 971.5071f, 55.7461f, 5.8921f }", header)

    def test_no_reward_is_looked_up_by_name(self):
        rest = NAME_GUARD.sub("", self.code)
        self.assertNotIn("SELECT", rest)
        guarded = {int(i) for i, _ in NAME_GUARD.findall(self.code)}
        self.assertEqual(guarded, set(range(FIRST_ID, LAST_ID + 1)))

    def test_every_statement_is_a_guarded_update_a_delete_or_an_insert(self):
        for s in self.stmts:
            self.assertRegex(s, r"^(UPDATE|DELETE FROM|INSERT INTO)\b", s[:60])
            if s.startswith("UPDATE"):
                self.assertIn("WHERE", s, s[:60])
                self.assertRegex(s[s.index("WHERE"):], r"`(ID|entry)` (=|IN)", s[:60])

    def test_inserts_follow_their_delete(self):
        lines = self.text.splitlines()
        for n, line in enumerate(lines):
            if line.startswith("INSERT INTO") and not line.startswith("INSERT INTO `quest_template` "):
                self.assertTrue(any(lines[k].startswith("DELETE FROM") for k in range(max(0, n - 3), n)), line)


class TestKillCredit(unittest.TestCase):
    def test_the_objectives_are_normal_entries_with_heroic_bodies(self):
        """Amnennar (the skull) and the Den of Evil trash are heroic bodies (difficulty_entry_1 copies keep the normal
        entry), never skipped; Malcin is normal only (his quest is)."""
        world = DUNGEON_FILE.read_text(encoding="utf-8")
        self.assertRegex(world, rf"\n\s+{AMNENNAR}: _boss\({AMNENNAR}, ")
        skipped = {int(x) for x in re.findall(r"\d+", "".join(re.findall(r"skip=\(([^)]*)\)", world)))}
        for entry, _count in DEN_OBJECTIVES:
            self.assertNotIn(entry, skipped)
        self.assertNotIn(AMNENNAR, skipped)
        self.assertIn(MALCIN, skipped)

    def test_mordreshs_flock_counts_as_splinterbone_skeletons(self):
        text = (TOOL_ROOT / "source" / "npcs" / "razorfen_downs" / "mordresh_fire_eye.py").read_text(encoding="utf-8")
        self.assertIn("'KillCredit1': SPLINTERBONE", text)
        self.assertRegex(text, r"SPLINTERBONE = 7343\b")

    def test_the_idol_credits_3525_for_every_holder(self):
        idol = (MODULE_DIR / "IdolLogic.h").read_text(encoding="utf-8")
        self.assertIn(f"kQuestIdol = {IDOL_QUEST};", idol)
        src = (MODULE_DIR / "boss_the_idol_rework.cpp").read_text(encoding="utf-8")
        self.assertIn("me->GetMap()->GetPlayers()", src)
        self.assertIn("AreaExploredOrEventHappens(kQuestIdol)", src)


class TestNpcs(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        from lib import test_razorfen_downs_npcs  # noqa: PLC0415

        reg = test_razorfen_downs_npcs._load()
        cls.rows = {int(r["entry"]): r for r in reg.creature_templates}
        cls.edits = {int(r["entry"]): r for r in reg.creature_template_edits}
        cls.models = {int(r["CreatureID"]): r for r in reg.creature_template_models}

    def test_the_quest_npcs(self):
        for entry, name, npcflag, menu in ((ENTRANCE, "Rhenstrasz", 3, 5300067), (END, "Selastrasz", 2, 0)):
            with self.subTest(entry=entry):
                row = self.rows[entry]
                self.assertEqual(row["name"], name)
                self.assertEqual(int(row["faction"]), 35)
                self.assertEqual(int(row["npcflag"]), npcflag)
                self.assertEqual(int(row["gossip_menu_id"]), menu)
                self.assertEqual((int(row["minlevel"]), int(row["maxlevel"])), (40, 40))
                self.assertEqual(int(row["flags_extra"]), 2)
                self.assertEqual((row["ScriptName"], row["AIName"]), ("", ""))
                self.assertEqual(int(row["lootid"]), 0)
                self.assertEqual(int(row.get("difficulty_entry_1") or 0), 0)
        self.assertEqual(int(self.models[ENTRANCE]["CreatureDisplayID"]), 15481)
        self.assertEqual(int(self.models[END]["CreatureDisplayID"]), 24976)
        self.assertAlmostEqual(float(self.models[END]["DisplayScale"]) * 1.9, 1.0, places=3)

    def test_malcin(self):
        row = self.edits[MALCIN]
        self.assertEqual((int(row["minlevel"]), int(row["maxlevel"]), int(row["rank"])), (37, 37, 1))
        # two elite trash (about 3,750 each): paladin row level 37, basehp0 1,093
        self.assertAlmostEqual(1093 * float(row["HealthModifier"]), 7500, delta=400)
        # the user (STAGE-Q Q10 B): the elite trash's damage, 1.7 (stock 1.0)
        self.assertEqual(float(row["DamageModifier"]), 1.7)
        for column in ("faction", "lootid", "AIName", "ScriptName"):
            self.assertNotIn(column, row, "stock")

    def test_belnistrasz_gives_no_quest(self):
        self.assertEqual(int(self.edits[BELNISTRASZ]["npcflag"]), 1)

    def test_normal_only(self):
        text = DUNGEON_FILE.read_text(encoding="utf-8")
        found = re.search(r"_NORMAL_ONLY_CREATURES = \(([^)]*)\)", text)
        self.assertTrue(found)
        pinned = {int(x) for x in re.findall(r"\d+", found.group(1))}
        self.assertTrue({ENTRANCE, MALCIN} <= pinned)
        self.assertNotIn(END, pinned, "the end NPC ends quests on both difficulties (section 7 #41 A)")


class TestItems(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.reg = _load_items_registry()
        cls.decls = {e["id"]: e["_decl"] for e in cls.reg.item_declarations if e["id"].startswith("rfdq_")}

    def test_the_declarations_in_mint_order(self):
        self.assertEqual(list(self.decls), list(NEW_ITEMS))

    def test_the_new_items(self):
        for key, (name, like, quality, ilvl, primary, secondary) in NEW_ITEMS.items():
            d = self.decls[key]
            self.assertEqual((d.name, d.like, d.quality, d.ilvl, d.primary, d.secondary),
                             (name, like, quality, ilvl, primary, secondary), key)
            self.assertEqual(d.required_level, 0, key)
            self.assertEqual(d.ladder.name, "quest_reward", key)
            self.assertIsNone(d.base, key)
            share = 0 if primary is None else (8000 if quality == 2 else 6000)
            self.assertEqual(d.primary_share, share, key)

    def test_ruling_24_and_cloth_healers(self):
        for key, (_name, like, _q, _i, primary, secondary) in NEW_ITEMS.items():
            kind, _slot = LIKE_SLOT[like]
            if primary is None or primary.startswith(("Spirit", "Intellect")) or kind == "ring":
                for word in TANK_WORDS:
                    self.assertNotIn(word, secondary, key)
            if any(word in secondary for word in TANK_WORDS):
                self.assertIn(primary, ("Strength (Solo)", "Agility (Solo)"), f"{key}: a tank shape needs Str or Agi")
            if primary and primary.startswith("Spirit"):
                self.assertEqual(kind, "cloth", f"{key}: a healer armor piece is cloth")

    def test_every_stat_rounds_to_a_point(self):
        stats = materialized_tier_stats(self.decls)
        for key, tiers in stats.items():
            for tier, got in tiers.items():
                for stat, value in got.items():
                    self.assertGreaterEqual(value, 1, f"{key} {tier}: stat {stat} rounds to 0 ({got})")
                want = 1 if NEW_ITEMS[key][4] is None else (2 if NEW_ITEMS[key][2] == 2 else 3)
                self.assertGreaterEqual(len(got), want, f"{key} {tier}: {got}")

    def test_names_are_unique_across_the_declarations(self):
        names = [e["_decl"].name for e in self.reg.item_declarations if e["_decl"].name]
        for key, (name, *_rest) in NEW_ITEMS.items():
            self.assertEqual(names.count(name), 1, f"{key}: the name {name!r} is declared once")

    def test_no_donor_is_another_files(self):
        """A look donor no other items file uses (feedback: look donors vs unbuilt designs)."""
        for path in ITEMS_DIR.glob("*.py"):
            if path.name == "razorfen_downs_x_quest_rewards.py":
                continue
            text = path.read_text(encoding="utf-8")
            for like in LIKE_SLOT:
                self.assertNotRegex(text, rf"(like|base)\s*=\s*{like}\b", f"{path.name} uses {like}")
                self.assertNotRegex(text, rf"\(\s*\"\w+\",\s*\"[^\"]*\",\s*{like},", f"{path.name} uses {like}")


class TestLive(unittest.TestCase):
    """LS B28: a neutral quest's items carry no faction flag (FlagsExtra 1 Horde only, 2 Alliance only) and no race
    mask, and the stock quests are as the SQL's guards expect. Read only; skipped with no live DB."""

    @classmethod
    def setUpClass(cls):
        from lib.drop_guard import mysql_command, run_sql  # noqa: PLC0415

        cmd = mysql_command()
        if not cmd:
            raise unittest.SkipTest("no live DB client")
        cls.query = staticmethod(lambda sql: [line.split("\t") for line in run_sql(cmd, sql).splitlines() if line])

    def test_quest_items_and_stock_rewards_carry_no_faction_flag(self):
        entries = (10420, 17009, 10823, 10710, 17039, 17042, 17043)
        rows = self.query(f"SELECT entry, FlagsExtra, AllowableRace FROM item_template WHERE entry IN "
                          f"({', '.join(map(str, entries))})")
        self.assertEqual(len(rows), len(entries))
        for entry, flags_extra, races in rows:
            self.assertEqual(int(flags_extra) & 3, 0, entry)
            self.assertEqual(int(races), -1, entry)

    def test_the_quest_drops_are_quest_only_on_the_normal_entries(self):
        rows = self.query("SELECT Entry, Item, Chance, QuestRequired FROM creature_loot_template "
                          "WHERE Item IN (10420, 17009) ORDER BY Item")
        self.assertIn(["7358", "10420", "100", "1"], rows)
        self.assertIn(["12865", "17009", "100", "1"], rows)
        conditions = self.query("SELECT COUNT(*) FROM conditions WHERE SourceTypeOrReferenceId = 1 "
                                "AND SourceEntry IN (10420, 17009)")
        self.assertEqual(conditions, [["0"]])

    def test_the_brazier_is_faction_0(self):
        self.assertEqual(self.query("SELECT faction FROM gameobject_template_addon WHERE entry = 152097"), [["0"]])
        self.assertEqual(self.query("SELECT id FROM gameobject_questender WHERE quest = 3525"), [["152097"]])


class TestLocks(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.lines = {}
        for line in LOCK.read_text(encoding="utf-8").splitlines():
            if line and not line.startswith("#"):
                fields = line.split("#")[0].split()
                cls.lines[int(fields[0])] = fields

    def test_the_stock_reward_lines(self):
        # the walkthrough's rewards: <entry> <quest level> <quality> <ilvl> <primary> <secondary> <share> <spells>
        want = {
            10823: "10823 37 3 44 22 29 6000 -",   # Vanquisher's Sword: Strength / Crit+Haste (44 kept)
            10710: "10710 37 3 42 0 29 0 -",       # Dragonclaw Ring: - / Crit+Haste (unchanged)
            17039: "17039 36 2 41 24 25 8000 -",   # Skullbreaker: Intellect / Crit (its Proc goes)
            17042: "17042 36 2 41 23 26 8000 -",   # Nail Spitter: Agility / Haste
            17043: "17043 36 2 41 71 26 8000 -",   # Zealot's Robe: Spirit / Haste (its spell power goes)
        }
        for entry, line in want.items():
            self.assertEqual(" ".join(self.lines[entry]), line, entry)

    def test_the_file_sorts_after_the_gears_last_file(self):
        names = sorted(p.name for p in ITEMS_DIR.glob("*.py") if not p.name.startswith("_"))
        i = names.index("razorfen_downs_x_quest_rewards.py")
        self.assertTrue(names[i - 1].startswith("razorfen_downs"), names[i - 1])
        self.assertFalse(names[i + 1].startswith("razorfen_downs"), names[i + 1])

    def test_the_first_id_follows_the_gear(self):
        """The highest minted id below the seven is the gear's last (76993), before and after the write run, so the
        seven take 76994 on. A later build minting above them does not change this (RB-109)."""
        ids = [int(m.group(1)) for m in re.finditer(r"^(\d+) (\w+) ", ID_LOCK.read_text(encoding="utf-8"), re.M)]
        top = max(i for i in ids if i < FIRST_ID)
        self.assertEqual(top, FIRST_ID - 1)

    def test_the_sql_ids_are_consecutive_in_declaration_order(self):
        text = _code(SQL.read_text(encoding="utf-8"))
        got = sorted({int(i) for i in re.findall(r"\b(7699[4-9]|7700\d)\b", text)})
        self.assertEqual(got, list(range(FIRST_ID, LAST_ID + 1)))

    def test_the_choices_are_the_minted_ids(self):
        minted = _minted()
        if not minted and os.environ.get("RFDQ_REQUIRE_MINTED"):
            self.fail("RFDQ_REQUIRE_MINTED is set and item_ids.lock has no rfdq_ line: run the write run first")
        if not minted:
            self.skipTest("item_ids.lock has no rfdq_ line yet: the write run has not minted the quest rewards")
        self.assertEqual(sorted(minted), sorted(NEW_ITEMS))
        self.assertEqual([minted[k] for k in NEW_ITEMS], list(range(FIRST_ID, LAST_ID + 1)),
                         "deploy step: set the ids of item_ids.lock into the SQL (and its name guards)")


if __name__ == "__main__":
    unittest.main()
