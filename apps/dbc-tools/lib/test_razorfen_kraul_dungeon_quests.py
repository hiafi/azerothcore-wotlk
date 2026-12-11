"""
Razorfen Kraul build, the dungeon quests WP (HANDOFF 4.Q, section 7 #37 to #40 A; the dungeon doc's Dungeon quests
walkthrough, rulings 37 to 40): the two quest goblins, Willix's and Heralath's column edits, the fourteen reward items,
the three capstone lock lines and the hand SQL rev_dungeon_quests_razorfen_kraul.sql, against the C++ of
modules/mod-dungeon-bosses src/RazorfenKraul/WillixDefenseLogic.h.

Checks:
  - the SQL: 1101 / 1102 take XP difficulty 9 and slots 4-5 of their choice (guarded on the stock 4197 / 6742 / 6725
    and on the new items' names); 1142 and 1109 go neutral without reputation (1142 minimum level 22, slot 3 the
    Fallowbrook Sash; 1109 a green choice of three); 1221 needs 2 tubers; 90121 (the four war band bosses) and 90122
    (The Tainted Blood) by upsert with their fail-closed clears; 1144 keeps SpecialFlags 2; Willix's SmartAI, its
    condition and path 4508 go; the text UPDATEs are guarded on the stock text; the gossip rows match the C++; the
    starters and enders per the walkthrough (Treshala's 1142 ender row goes); the entrance spawn at the designer's spot
    with spawnMask 1; no reward is looked up by name;
  - the NPCs: two faction 35 civilian quest givers at level 27 in Q's slice with the shared AI, the entrance one with
    gossip menu 5300064; Willix bound to npc_willix_defense_rework with SmartAI off; Heralath faction 35; both goblins
    in the dungeon's `extra=` and normal only;
  - the items: `rfkq_` declarations in mint order with the walkthrough's names, slots, roles and shapes; ruling 24; the
    capstone lock lines (epic, item level 36 kept, the walkthrough's shapes); the fourteen ids are the next mint ids
    after the gear's, and once the write run has minted them the SQL's literals are exactly the lock's.

Run directly:

    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_razorfen_kraul_dungeon_quests.py

After the deploy's write run, with the minted-ids check made mandatory (without the variable it is skipped while
item_ids.lock has no rfkq_ line):

    RFKQ_REQUIRE_MINTED=1 apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_razorfen_kraul_dungeon_quests.py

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
SQL = PENDING / "rev_dungeon_quests_razorfen_kraul.sql"
LOCK = TOOL_ROOT / "source" / "items" / "quest_rewards.lock"
ID_LOCK = TOOL_ROOT / "source" / "items" / "item_ids.lock"
ITEMS_DIR = TOOL_ROOT / "source" / "items"
DUNGEON_FILE = TOOL_ROOT / "source" / "world" / "dungeons" / "razorfen_kraul.py"
MODULE_DIR = REPO_ROOT / "modules" / "mod-dungeon-bosses" / "src" / "RazorfenKraul"
LOGIC_H = MODULE_DIR / "WillixDefenseLogic.h"
WILLIX_CPP = MODULE_DIR / "npc_willix_defense_rework.cpp"

ENTRANCE, END, WILLIX, HERALATH, TRESHALA = 301875, 301876, 4508, 4510, 4521
WAR_BAND, BLOOD = 90121, 90122
WAR_BAND_BOSSES = (6168, 4428, 4424, 4420)   # Roogug, Jargba, Aggem, Ramtusk
TAINTED_BLOOD = 301898
GOSSIP_GOBLIN, GOSSIP_WILLIX, TEXT_GOBLIN, TEXT_WILLIX = 5300064, 5300065, 900123, 900124

# key: (name, like, quality, item level, primary shape, secondary shape): declaration order is the mint order, and the
# order the SQL's slots take them (1101/1102 slots 4-5, 1142 slot 3, 1109 slots 1-3, 90121 slots 1-3, 90122 slots 1-5)
NEW_ITEMS = {
    "rfkq_crones_end_handwraps": ("Crone's End Handwraps", 7366, 4, 36, "Spirit (Solo)", "Crit/Haste"),
    "rfkq_vengeful_vambraces": ("Vengeful Vambraces", 9285, 4, 36, "Strength (Solo)", "Haste/Mastery"),
    "rfkq_fallowbrook_sash": ("Fallowbrook Sash", 6611, 2, 35, "Spirit (Solo)", "Crit (Solo)"),
    "rfkq_guano_stained_grips": ("Guano-stained Grips", 9832, 2, 31, "Agility (Solo)", "Crit (Solo)"),
    "rfkq_batwing_cuffs": ("Batwing Cuffs", 14187, 2, 31, "Intellect (Solo)", "Haste (Solo)"),
    "rfkq_cave_crawler_sabatons": ("Cave Crawler Sabatons", 9973, 2, 31, "Strength (Solo)", "Mastery (Solo)"),
    "rfkq_war_band_pauldrons": ("War Band Pauldrons", 8163, 2, 32, "Strength (Solo)", "Dodge (Solo)"),
    "rfkq_kraulwatchers_slippers": ("Kraulwatcher's Slippers", 6612, 2, 32, "Spirit (Solo)", "Haste (Solo)"),
    "rfkq_band_of_the_broken_kraul": ("Band of the Broken Kraul", 11984, 2, 32, None, "Versatility (Solo)"),
    "rfkq_bloodcleansed_breastplate": ("Bloodcleansed Breastplate", 8157, 3, 32, "Strength (Solo)", "Crit/Haste"),
    "rfkq_clotguard_shoulderpads": ("Clotguard Shoulderpads", 15345, 3, 32, "Agility (Solo)", "Haste/Versatility"),
    "rfkq_hood_of_the_clean_well": ("Hood of the Clean Well", 4323, 3, 32, "Intellect (Solo)", "Crit/Mastery"),
    "rfkq_purified_treads": ("Purified Treads", 14196, 3, 32, "Spirit (Solo)", "Haste/Mastery"),
    "rfkq_cloak_of_the_boar_gods_mercy": ("Cloak of the Boar God's Mercy", 15340, 3, 32, "Strength (Solo)",
                                          "Dodge/Versatility"),
}
# the slot each `like` item has (live item_template, SELECT 2026-12-11): armor kind, slot
LIKE_SLOT = {
    7366: ("cloth", "hands"), 9285: ("plate", "wrist"), 6611: ("cloth", "waist"), 9832: ("leather", "hands"),
    14187: ("cloth", "wrist"), 9973: ("plate", "feet"), 8163: ("plate", "shoulder"), 6612: ("cloth", "feet"),
    11984: ("ring", "finger"), 8157: ("plate", "chest"), 15345: ("leather", "shoulder"), 4323: ("cloth", "head"),
    14196: ("cloth", "feet"), 15340: ("cloth", "back"),
}
FIRST_ID = 76593   # the gear mints up to 76592 (rfk_bloodletters_throwing_knives empowered_3); these fourteen follow
LAST_ID = FIRST_ID + len(NEW_ITEMS) - 1
QUEST_SLOTS = {   # quest: {slot: item id}
    1101: {4: FIRST_ID, 5: FIRST_ID + 1},
    1142: {3: FIRST_ID + 2},
    1109: {1: FIRST_ID + 3, 2: FIRST_ID + 4, 3: FIRST_ID + 5},
    WAR_BAND: {1: FIRST_ID + 6, 2: FIRST_ID + 7, 3: FIRST_ID + 8},
    BLOOD: {1: FIRST_ID + 9, 2: FIRST_ID + 10, 3: FIRST_ID + 11, 4: FIRST_ID + 12, 5: FIRST_ID + 13},
}
TANK_WORDS = ("Dodge", "Parry", "Block")
NAME_GUARD = re.compile(r"EXISTS \(SELECT 1 FROM `item_template` WHERE `entry` = (\d+) AND `name` = '((?:[^']|'')*)'\)")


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
        m = re.match(r"(\d+) (rfkq_\w+) normal\b", line)
        if m:
            assert m.group(2) not in minted, m.group(2)
            minted[m.group(2)] = int(m.group(1))
    return minted


def _rows(stmt: str) -> list[tuple[int, ...]]:
    return [tuple(int(v) for v in row.split(", ")) for row in re.findall(r"\(([\d, ]+)\)", stmt.split("VALUES", 1)[1])]


def _header_number(text: str, name: str) -> int:
    found = re.findall(rf"\b{name}\s*=\s*(\d+)\s*;", text)
    assert len(found) == 1, name
    return int(found[0])


def _header_string(text: str, name: str) -> str:
    m = re.search(rf"\b{name}\[\]\s*=\s*((?:\s*\"(?:[^\"\\]|\\.)*\")+)\s*;", text)
    assert m, name
    return "".join(re.findall(r"\"((?:[^\"\\]|\\.)*)\"", m.group(1)))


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

    def test_the_capstones(self):
        self.assertIn("UPDATE `quest_template` SET `RewardXPDifficulty` = 9 WHERE `ID` IN (1101, 1102) AND "
                      "`RewardXPDifficulty` = 7", self.stmts)
        stmt = self._one("UPDATE `quest_template`", f"`RewardChoiceItemID4` = {FIRST_ID}")
        self.assertEqual(self._slot_ids(stmt), QUEST_SLOTS[1101])
        guard = stmt[_where_at(stmt):]
        for want in ("`ID` IN (1101, 1102)", "`RewardChoiceItemID1` = 4197", "`RewardChoiceItemID2` = 6742",
                     "`RewardChoiceItemID3` = 6725", "`RewardChoiceItemID4` = 0", "`RewardChoiceItemID5` = 0",
                     "`RewardChoiceItemID6` = 0"):
            self.assertIn(want, guard)
        self.assertEqual(self._guard_names(stmt), self._names_of(QUEST_SLOTS[1101].values()))
        self.assertNotRegex(self.code, r"`ID` (=|IN \() ?110[12]\b[^;]*`(AllowableRaces|RewardFaction)",
                            "the capstones keep their faction and rep")

    def test_1142_goes_neutral_inside(self):
        stmt = self._one("UPDATE `quest_template`", "`MinLevel` = 22")
        self.assertIn("`AllowableRaces` = 0", stmt)
        self.assertIn("`RewardFactionID1` = 0, `RewardFactionValue1` = 0, `RewardFactionOverride1` = 0", stmt)
        for want in ("`ID` = 1142", "`AllowableRaces` = 1101", "`MinLevel` = 25", "`RewardFactionID1` = 69",
                     "`RewardFactionID2` = 0"):
            self.assertIn(want, stmt[_where_at(stmt):])
        sash = self._one("UPDATE `quest_template`", f"`RewardChoiceItemID3` = {FIRST_ID + 2}")
        self.assertEqual(self._slot_ids(sash), QUEST_SLOTS[1142])
        self.assertIn("`RewardChoiceItemID1` = 6751 AND `RewardChoiceItemID2` = 6752 AND `RewardChoiceItemID3` = 0",
                      sash)
        self.assertEqual(self._guard_names(sash), self._names_of(QUEST_SLOTS[1142].values()))
        self.assertIn(f"DELETE FROM `creature_questender` WHERE `id` = {TRESHALA} AND `quest` = 1142", self.stmts)

    def test_1109_goes_neutral_with_a_choice(self):
        stmt = self._one("UPDATE `quest_template`", "`AllowableRaces` = 690")
        self.assertIn("`ID` = 1109", stmt)
        self.assertIn("`RewardFactionID1` = 68", stmt[_where_at(stmt):])
        choice = self._one("UPDATE `quest_template`", f"`RewardChoiceItemID1` = {FIRST_ID + 3}")
        self.assertEqual(self._slot_ids(choice), QUEST_SLOTS[1109])
        self.assertIn("`ID` = 1109 AND `RewardChoiceItemID1` = 0", choice)
        self.assertEqual(self._guard_names(choice), self._names_of(QUEST_SLOTS[1109].values()))
        self.assertNotIn("RewardNextQuest", self.code, "1109 keeps its 1113 follow-up")

    def test_1221_two_tubers(self):
        self.assertIn("UPDATE `quest_template` SET `RequiredItemCount1` = 2\n    WHERE `ID` = 1221 AND "
                      "`RequiredItemId1` = 5876 AND `RequiredItemCount1` = 6", "\n".join(self.stmts))

    def test_1144_keeps_its_special_flags(self):
        self.assertNotRegex(self.code, r"`quest_template_addon`[^;]*\b1144\b", "SpecialFlags 2 stays (Q report Q1)")
        self.assertNotRegex(self.code, r"WHERE `ID` = 1144 AND `RewardChoiceItemID")

    def test_the_new_quests(self):
        war = self._one("INSERT INTO `quest_template`", f"({WAR_BAND}, ")
        self.assertIn("ON DUPLICATE KEY UPDATE", war)
        self.assertIn(f"({WAR_BAND}, 2, 27, 22, 1717, 81, 7, 0, 8, {FIRST_ID + 6}, 1, {FIRST_ID + 7}, 1, "
                      f"{FIRST_ID + 8}, 1, 0,", war)
        self.assertIn(", ".join(str(b) for b in WAR_BAND_BOSSES) + ", 1, 1, 1, 1,", war)
        self.assertIn("'The Kraul''s War Band'", war)
        blood = self._one("INSERT INTO `quest_template`", f"({BLOOD}, ")
        self.assertIn("ON DUPLICATE KEY UPDATE", blood)
        ids = ", ".join(f"{FIRST_ID + n}, 1" for n in range(9, 14))
        self.assertIn(f"({BLOOD}, 2, 27, 22, 1717, 81, 7, 0, 8, {ids}, 0,", blood)
        self.assertIn(f"{TAINTED_BLOOD}, 1, '', '', '', '', 0)", blood)
        self.assertIn("'Blood Gone Bad'", blood)
        for quest in (WAR_BAND, BLOOD):
            clear = self._one("UPDATE `quest_template`", f"WHERE `ID` = {quest} AND NOT (")
            self.assertEqual(self._guard_names(clear), self._names_of(QUEST_SLOTS[quest].values()))
        self.assertNotRegex(self.code, r"DELETE FROM `quest_template` ")
        self.assertNotIn("KillCredit", self.code, "the heroic bodies keep the normal entries")
        for table in ("quest_template_addon", "quest_request_items", "quest_offer_reward"):
            self.assertIn(f"DELETE FROM `{table}` WHERE `ID` IN ({WAR_BAND}, {BLOOD})", self.stmts)

    def test_willix_loses_the_stock_escort(self):
        self.assertIn(f"DELETE FROM `smart_scripts` WHERE `entryorguid` = {WILLIX} AND `source_type` = 0", self.stmts)
        self.assertIn(f"DELETE FROM `waypoints` WHERE `entry` = {WILLIX}", self.stmts)
        cond = self._one("DELETE FROM `conditions`", f"`SourceEntry` = {WILLIX}")
        self.assertIn("`SourceTypeOrReferenceId` = 22", cond)
        texts = [st for st in self.stmts if "`creature_text`" in st]
        self.assertEqual(len(texts), 1, "his lines stay but the start line (user text approval 2026-12-11)")
        self.assertIn("WHERE `CreatureID` = 4508 AND `GroupID` = 0 AND `ID` = 0", texts[0])
        self.assertIn("`BroadcastTextId` = 0", texts[0])

    def test_the_text_updates_are_guarded_on_the_stock_text(self):
        for quest in (1142, 1109, 1221, 1144):
            stmt = self._one("UPDATE `quest_template` SET `LogDescription`", f"WHERE `ID` = {quest} AND")
            self.assertIn("AND `LogDescription` = '", stmt[_where_at(stmt):])
        for table in ("quest_request_items", "quest_offer_reward"):
            stmt = self._one(f"UPDATE `{table}`", "`ID` = 1142")
            self.assertRegex(stmt[_where_at(stmt):], r"AND `(CompletionText|RewardText)` = '")
        self.assertNotIn("—", self.text, "no em dash")

    def test_the_gossip_rows_match_the_cpp(self):
        logic = LOGIC_H.read_text(encoding="utf-8")
        self.assertEqual(_header_number(logic, "kGossipMenuGoblin"), GOSSIP_GOBLIN)
        self.assertEqual(_header_number(logic, "kGossipMenuWillix"), GOSSIP_WILLIX)
        self.assertEqual(_header_number(logic, "kNpcTextGoblin"), TEXT_GOBLIN)
        self.assertEqual(_header_number(logic, "kNpcTextWillixReady"), TEXT_WILLIX)
        self.assertEqual(_header_number(logic, "kQuestWillix"), 1144)
        self.assertEqual(_header_number(logic, "kQuestTubers"), 1221)
        gossip = self._one("INSERT INTO `gossip_menu`", f"({GOSSIP_GOBLIN}, ")
        self.assertEqual(_rows(gossip), [(GOSSIP_GOBLIN, TEXT_GOBLIN), (GOSSIP_WILLIX, TEXT_WILLIX)])
        self.assertIn(f"DELETE FROM `npc_text` WHERE `ID` IN ({TEXT_GOBLIN}, {TEXT_WILLIX})", self.stmts)
        for name in ("kStartOptionText", "kStartBoxText", "kKitOptionText"):
            text = _header_string(logic, name)
            self.assertTrue(text and "—" not in text, name)

    def test_starters_and_enders(self):
        starters = _rows(self._one("INSERT INTO `creature_queststarter`", f"({ENTRANCE}, "))
        self.assertEqual(sorted(q for i, q in starters if i == ENTRANCE), sorted((1142, 1109, 1221, WAR_BAND, BLOOD)))
        self.assertEqual([q for i, q in starters if i == END], [])
        enders = _rows(self._one("INSERT INTO `creature_questender`", f"({ENTRANCE}, "))
        self.assertEqual(sorted(q for i, q in enders if i == ENTRANCE), sorted((1142, 1109, 1221, WAR_BAND, BLOOD)))
        self.assertEqual(sorted(q for i, q in enders if i == END), sorted((1142, 1109, WAR_BAND, BLOOD)))
        self.assertNotIn(1144, [q for _, q in starters + enders], "Willix keeps his own quest")
        for table in ("creature_queststarter", "creature_questender"):
            self.assertIn(f"DELETE FROM `{table}` WHERE `id` IN ({ENTRANCE}, {END})", self.stmts)

    def test_the_spawn(self):
        stmt = self._one("INSERT INTO `creature`", "3018750")
        self.assertIn(f"(3018750, {ENTRANCE}, 47, 0, 0, 1, 1, 0, 1941.6351, 1561.2949, 82.0443, 4.8986, 300,", stmt)
        self.assertIn(f"DELETE FROM `creature` WHERE `id` = {ENTRANCE} AND `guid` = 3018750", self.stmts)
        self.assertEqual(len([s for s in self.stmts if s.startswith("INSERT INTO `creature` ")]), 1,
                         "the end goblin is the instance's summon")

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
                self.assertRegex(s[s.index("WHERE"):], r"`ID` (=|IN)", s[:60])

    def test_inserts_follow_their_delete(self):
        lines = self.text.splitlines()
        for n, line in enumerate(lines):
            if line.startswith("INSERT INTO") and not line.startswith("INSERT INTO `quest_template` "):
                self.assertTrue(lines[n - 1].startswith("DELETE FROM") or "DELETE" in lines[n - 1], line)


class TestNpcs(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        from lib import test_razorfen_kraul_npcs  # noqa: PLC0415

        reg = test_razorfen_kraul_npcs._load()
        cls.rows = {int(r["entry"]): r for r in reg.creature_templates}
        cls.edits = {int(r["entry"]): r for r in reg.creature_template_edits}
        cls.models = {int(r["CreatureID"]): r for r in reg.creature_template_models}

    def test_the_two_goblins(self):
        for entry, name, npcflag, menu, display in ((ENTRANCE, "Kizzik Bramblegrind", 3, GOSSIP_GOBLIN, 7099),
                                                    (END, "Zazzi Bramblegrind", 2, 0, 7909)):
            row = self.rows[entry]
            self.assertEqual(row["name"], name)
            self.assertEqual(int(row["faction"]), 35)
            self.assertEqual(int(row["npcflag"]), npcflag)
            self.assertEqual(int(row["gossip_menu_id"]), menu)
            self.assertEqual((int(row["minlevel"]), int(row["maxlevel"])), (27, 27))
            self.assertEqual(int(row["flags_extra"]), 2)
            self.assertEqual(row["ScriptName"], "npc_rfk_quest_goblin_rework")
            self.assertEqual(row["AIName"], "")
            self.assertEqual(int(row["lootid"]), 0)
            self.assertEqual(int(self.models[entry]["CreatureDisplayID"]), display)

    def test_willix_and_heralath(self):
        self.assertEqual(self.edits[WILLIX]["ScriptName"], "npc_willix_defense_rework")
        self.assertEqual(self.edits[WILLIX]["AIName"], "")
        self.assertEqual(int(self.edits[HERALATH]["faction"]), 35)
        cpp = WILLIX_CPP.read_text(encoding="utf-8")
        for script in ("npc_willix_defense_rework", "npc_rfk_quest_goblin_rework"):
            self.assertIn(f"RegisterDungeonReworkCreatureAI({script},", cpp)

    def test_they_stay_normal_only_and_are_declared(self):
        text = DUNGEON_FILE.read_text(encoding="utf-8")
        self.assertIn(f"_NORMAL_ONLY_CREATURES = ({WILLIX}, {HERALATH}, {ENTRANCE}, {END})", text)
        self.assertRegex(text, rf"creature\({ENTRANCE}, \"Kizzik Bramblegrind\", \"npc\", spawns=1\)")
        self.assertRegex(text, rf"creature\({END}, \"Zazzi Bramblegrind\", \"npc\", summoned_by=")


class TestItems(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.reg = _load_items_registry()
        cls.decls = {e["id"]: e["_decl"] for e in cls.reg.item_declarations if e["id"].startswith("rfkq_")}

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
            if path.name == "razorfen_kraul_x_quest_rewards.py":
                continue
            text = path.read_text(encoding="utf-8")
            for like in LIKE_SLOT:
                self.assertNotRegex(text, rf"like\s*=\s*{like}\b", f"{path.name} uses {like}")
                self.assertNotRegex(text, rf"\(\s*\"\w+\",\s*[^)]*?\b{like}\b,\s*ILEVEL", f"{path.name} uses {like}")


class TestLocks(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.lines = {}
        for line in LOCK.read_text(encoding="utf-8").splitlines():
            if line and not line.startswith("#"):
                fields = line.split("#")[0].split()
                cls.lines[int(fields[0])] = fields

    def test_the_capstone_lines(self):
        # epic, item level 36 kept; Int / Haste+Mastery, Agi / Crit+Haste, Str / Block+Versatility (the walkthrough)
        self.assertEqual(self.lines[4197], ["4197", "27", "4", "36", "24", "33", "6000", "-"], "Berylline Pads")
        self.assertEqual(self.lines[6742], ["6742", "27", "4", "36", "23", "29", "6000", "-"], "Stonefist Girdle")
        self.assertEqual(self.lines[6725], ["6725", "27", "4", "36", "22", "91", "6000", "-"], "Marbled Buckler")

    def test_the_other_stock_lines_stay(self):
        for entry in (6748, 6749, 6750, 6751, 6752):
            self.assertIn(entry, self.lines)
            self.assertNotEqual(self.lines[entry][2], "4", entry)

    def test_the_file_sorts_after_the_gears_last_file(self):
        names = sorted(p.name for p in ITEMS_DIR.glob("*.py") if not p.name.startswith("_"))
        i = names.index("razorfen_kraul_x_quest_rewards.py")
        self.assertTrue(names[i - 1].startswith("razorfen_kraul"), names[i - 1])
        self.assertFalse(names[i + 1].startswith("razorfen_kraul"), names[i + 1])

    def test_the_first_id_follows_the_gear(self):
        """The highest minted id below the fourteen is the gear's last (76592), before and after the write run, so the
        fourteen take 76593 on. A later build minting above them does not change this (R-Q m1)."""
        ids = [int(m.group(1)) for m in re.finditer(r"^(\d+) (\w+) ", ID_LOCK.read_text(encoding="utf-8"), re.M)]
        top = max(i for i in ids if i < FIRST_ID)
        self.assertEqual(top, FIRST_ID - 1)

    def test_the_sql_ids_are_consecutive_in_declaration_order(self):
        text = _code(SQL.read_text(encoding="utf-8"))
        got = sorted({int(i) for i in re.findall(r"`RewardChoiceItemID\d` = (7\d{4})", text)}
                     | {int(i) for i in re.findall(r"\b(7659[3-9]|7660\d)\b", text)})
        self.assertEqual(got, list(range(FIRST_ID, LAST_ID + 1)))

    def test_the_choices_are_the_minted_ids(self):
        minted = _minted()
        if not minted and os.environ.get("RFKQ_REQUIRE_MINTED"):
            self.fail("RFKQ_REQUIRE_MINTED is set and item_ids.lock has no rfkq_ line: run the write run first")
        if not minted:
            self.skipTest("item_ids.lock has no rfkq_ line yet: the write run has not minted the quest rewards")
        self.assertEqual(sorted(minted), sorted(NEW_ITEMS))
        self.assertEqual([minted[k] for k in NEW_ITEMS], list(range(FIRST_ID, LAST_ID + 1)),
                         "deploy step: set the ids of item_ids.lock into the SQL (and its name guards)")


if __name__ == "__main__":
    unittest.main()
