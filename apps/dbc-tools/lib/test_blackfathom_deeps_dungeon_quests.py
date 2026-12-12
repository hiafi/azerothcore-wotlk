"""
Blackfathom Deeps build, the dungeon quests WP (HANDOFF 4.Q, section 7 #30 to #33 A; the dungeon doc's Dungeon quests
walkthrough, rulings 59 to 63): the entrance shaman, Morridune's column edits, the eleven reward items, the seven
stock reward lock lines and the hand SQL rev_dungeon_quests_blackfathom_deeps.sql.

Checks:
  - the SQL: 1200 / 6561 take XP difficulty 9 and slots 3-4 of their choice (guarded on the stock 7001 / 7002 and on
    the new items' names); 971, 1199, 1275, 6565, 6921 and 6922 go neutral without reputation, at minimum level 19
    (section 7 #30 A); 1199 needs 5 pendants and its two stock items become choice slots 1-2 (slot 3 the new green, a
    separate name-guarded UPDATE: split guards); 1275 needs 5 stems; 1275's and 6565's prerequisites go; 6921 a green
    choice of three; the globe's Horde-only loot condition, required level and Horde-only item flag go; the
    manuscript needs no item change (mod-quest-loot-party already gives each holder a copy); 90123 (kill Aku'mai) by
    upsert with its fail-closed clear; Morridune's teleport is Alliance only (section 7 #32 A);
    the text UPDATEs are guarded on the stock text; the starters and enders per the walkthrough; the entrance spawn at
    the designer's spot with spawnMask 1; no reward is looked up by name;
  - kill credit: 90123 and 6565 name the normal entries of Aku'mai and Lorgus Jett, which get heroic bodies as
    difficulty_entry_1 copies (the heroic declaration's overrides), so a heroic kill credits them; no KillCredit row;
  - the NPCs: a faction 35 civilian quest giver at level 25 in Q's slot with no AI, no gossip, no loot and the
    Earthen Ring look; Morridune faction 35 and npcflag 3; both normal only;
  - the items: `bfdq_` declarations in mint order with the walkthrough's names, slots, roles and shapes; ruling 24; the
    stock lock lines (the walkthrough's shapes; the capstone blues epic at 32 kept); the eleven ids are the next mint
    ids after the gear's, and once the write run has minted them the SQL's literals are exactly the lock's.

Run directly:

    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_blackfathom_deeps_dungeon_quests.py

After the deploy's write run, with the minted-ids check made mandatory (without the variable it is skipped while
item_ids.lock has no bfdq_ line):

    BFDQ_REQUIRE_MINTED=1 apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_blackfathom_deeps_dungeon_quests.py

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
SQL = PENDING / "rev_dungeon_quests_blackfathom_deeps.sql"
LOCK = TOOL_ROOT / "source" / "items" / "quest_rewards.lock"
ID_LOCK = TOOL_ROOT / "source" / "items" / "item_ids.lock"
ITEMS_DIR = TOOL_ROOT / "source" / "items"
DUNGEON_FILE = TOOL_ROOT / "source" / "world" / "dungeons" / "blackfathom_deeps.py"
HEADER = REPO_ROOT / "modules" / "mod-dungeon-bosses" / "src" / "BlackfathomDeeps" / "BlackfathomDeepsRework.h"

SHAMAN, MORRIDUNE, THAELRID = 301957, 6729, 4787
PET = 90123
AKUMAI, LORGUS = 4829, 12902
DUNGEON_QUESTS = (971, 1199, 1275, 6565, 6921, 6922)
SPAWN_GUID = 3019570

# key: (name, like, quality, item level, primary shape, secondary shape): declaration order is the mint order, and the
# order the SQL's slots take them (1199 slot 3, 6921 slots 1-3, 90123 slots 1-5, 1200/6561 slots 3-4)
NEW_ITEMS = {
    "bfdq_cultbreaker_gauntlets": ("Cultbreaker Gauntlets", 8158, 2, 30, "Strength (Solo)", "Haste (Solo)"),
    "bfdq_deepdivers_hood": ("Deepdiver's Hood", 6204, 2, 32, "Agility (Solo)", "Versatility (Solo)"),
    "bfdq_ruinwalkers_legplates": ("Ruinwalker's Legplates", 14829, 2, 32, "Strength (Solo)", "Dodge (Solo)"),
    "bfdq_fathomstone_loop": ("Fathomstone Loop", 11994, 2, 32, None, "Haste (Solo)"),
    "bfdq_girdle_of_the_drowned_temple": ("Girdle of the Drowned Temple", 14838, 3, 32, "Strength (Solo)",
                                          "Parry/Versatility (Any)"),
    "bfdq_tidebreaker": ("Tidebreaker", 1990, 3, 32, "Strength (Solo)", "Crit/Haste"),
    "bfdq_deepfathom_harpoon_gun": ("Deepfathom Harpoon Gun", 7729, 3, 32, "Agility (Solo)", "Crit/Mastery"),
    "bfdq_orb_of_the_sunken_moon": ("Orb of the Sunken Moon", 15929, 3, 32, "Intellect (Solo)", "Haste/Mastery"),
    "bfdq_vestments_of_elunes_tears": ("Vestments of Elune's Tears", 4038, 3, 32, "Spirit (Solo)", "Crit/CDH"),
    "bfdq_argent_guards_blade": ("Argent Guard's Blade", 15214, 4, 32, "Strength (Solo)", "Crit/Versatility"),
    "bfdq_dawnwatchers_cloak": ("Dawnwatcher's Cloak", 4793, 4, 32, "Agility (Solo)", "Crit/Mastery"),
}
# the slot each `like` item has (live item_template, SELECT 2026-12-11): armor kind, slot
LIKE_SLOT = {
    8158: ("plate", "hands"), 6204: ("leather", "head"), 14829: ("plate", "legs"), 11994: ("ring", "finger"),
    14838: ("plate", "waist"), 1990: ("weapon", "two-hand mace"), 7729: ("weapon", "gun"),
    15929: ("held", "off-hand"), 4038: ("cloth", "chest"), 15214: ("weapon", "one-hand sword"),
    4793: ("cloth", "back"),
}
FIRST_ID = 76834   # the gear mints up to 76833 (bfd_puffer_bladder empowered_3); these eleven follow
LAST_ID = FIRST_ID + len(NEW_ITEMS) - 1
QUEST_SLOTS = {   # quest: {slot: item id}
    1199: {3: FIRST_ID},
    6921: {1: FIRST_ID + 1, 2: FIRST_ID + 2, 3: FIRST_ID + 3},
    PET: {1: FIRST_ID + 4, 2: FIRST_ID + 5, 3: FIRST_ID + 6, 4: FIRST_ID + 7, 5: FIRST_ID + 8},
    1200: {3: FIRST_ID + 9, 4: FIRST_ID + 10},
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
        m = re.match(r"(\d+) (bfdq_\w+) normal\b", line)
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

    def test_the_capstones(self):
        self.assertIn("UPDATE `quest_template` SET `RewardXPDifficulty` = 9 WHERE `ID` IN (1200, 6561) AND "
                      "`RewardXPDifficulty` = 7", self.stmts)
        stmt = self._one("UPDATE `quest_template`", f"`RewardChoiceItemID3` = {FIRST_ID + 9}")
        self.assertEqual(self._slot_ids(stmt), QUEST_SLOTS[1200])
        guard = stmt[_where_at(stmt):]
        for want in ("`ID` IN (1200, 6561)", "`RewardChoiceItemID1` = 7001", "`RewardChoiceItemID2` = 7002",
                     "`RewardChoiceItemID3` = 0", "`RewardChoiceItemID4` = 0", "`RewardChoiceItemID6` = 0"):
            self.assertIn(want, guard)
        self.assertEqual(self._guard_names(stmt), self._names_of(QUEST_SLOTS[1200].values()))
        self.assertNotRegex(self.code, r"`ID` (=|IN \() ?(1200|6561)\b[^;]*`(AllowableRaces|RewardFaction)",
                            "the capstones keep their faction and reputation")

    def test_the_dungeon_quests_go_neutral_at_19(self):
        stock = {971: (1101, 47), 1199: (1101, 529), 1275: (1101, 69), 6565: (690, 530), 6921: (690, 530),
                 6922: (690, 530)}
        for quest, (races, faction) in stock.items():
            with self.subTest(quest=quest):
                stmt = self._one("UPDATE `quest_template` SET `AllowableRaces` = 0", f"WHERE `ID` = {quest} AND")
                head, guard = stmt[:_where_at(stmt)], stmt[_where_at(stmt):]
                self.assertIn("`RewardFactionID1` = 0, `RewardFactionValue1` = 0, `RewardFactionOverride1` = 0", head)
                self.assertIn(f"`AllowableRaces` = {races}", guard)
                self.assertIn(f"`RewardFactionID1` = {faction}", guard)
                if quest == 971:
                    self.assertIn("`MinLevel` = 19", guard)  # stock 19 already
                else:
                    self.assertIn("`MinLevel` = 19", head)
        neutral = self._one("UPDATE `quest_template` SET `AllowableRaces` = 0", "WHERE `ID` = 1199 AND")
        self.assertIn("`RewardFactionID2` = 0, `RewardFactionValue2` = 0, `RewardFactionOverride2` = 0", neutral)

    def test_1199_counts_and_choice(self):
        stmt = self._one("UPDATE `quest_template` SET `AllowableRaces` = 0", "WHERE `ID` = 1199 AND")
        head, guard = stmt[:_where_at(stmt)], stmt[_where_at(stmt):]
        self.assertIn("`RequiredItemCount1` = 5", head)
        self.assertIn("`RewardItem1` = 0, `RewardAmount1` = 0, `RewardItem2` = 0, `RewardAmount2` = 0", head)
        self.assertEqual(self._slot_ids(stmt), {1: 6998, 2: 7000})
        for want in ("`RequiredItemCount1` = 10", "`RewardItem1` = 6998", "`RewardItem2` = 7000"):
            self.assertIn(want, guard)
        self.assertNotIn("EXISTS", stmt, "split guards: the stock half never waits on a new item")
        slot3 = self._one("UPDATE `quest_template`", f"`RewardChoiceItemID3` = {FIRST_ID},")
        self.assertEqual(self._slot_ids(slot3), QUEST_SLOTS[1199])
        self.assertEqual(self._guard_names(slot3), self._names_of(QUEST_SLOTS[1199].values()))

    def test_1275_and_6565_lose_their_prerequisites(self):
        stems = self._one("UPDATE `quest_template` SET `AllowableRaces` = 0", "WHERE `ID` = 1275 AND")
        self.assertIn("`RequiredItemCount1` = 5", stems[:_where_at(stems)])
        self.assertIn("`RequiredItemCount1` = 8", stems[_where_at(stems):])
        self.assertIn("UPDATE `quest_template_addon` SET `PrevQuestID` = 0 WHERE `ID` = 1275 AND `PrevQuestID` = 3765",
                      self.stmts)
        self.assertIn("UPDATE `quest_template_addon` SET `PrevQuestID` = 0 WHERE `ID` = 6565 AND `PrevQuestID` = 6564",
                      self.stmts)
        self.assertNotIn("RewardNextQuest", self.code, "3765 and 6564 stay breadcrumbs")

    def test_6921_choice(self):
        stmt = self._one("UPDATE `quest_template`", f"`RewardChoiceItemID1` = {FIRST_ID + 1}")
        self.assertEqual(self._slot_ids(stmt), QUEST_SLOTS[6921])
        self.assertIn("`ID` = 6921 AND `RewardChoiceItemID1` = 0", stmt)
        self.assertEqual(self._guard_names(stmt), self._names_of(QUEST_SLOTS[6921].values()))

    def test_the_globe_and_the_manuscript(self):
        cond = self._one("DELETE FROM `conditions`", "`SourceEntry` = 16782")
        for want in ("`SourceTypeOrReferenceId` = 1", "`SourceGroup` = 12876", "`ConditionTypeOrReference` = 6",
                     "`ConditionValue1` = 67"):
            self.assertIn(want, cond)
        self.assertIn("UPDATE `item_template` SET `RequiredLevel` = 0 WHERE `entry` = 16782 AND `RequiredLevel` = 21",
                      self.stmts)
        # M1: the globe is flagged Horde only (ITEM_FLAG2_FACTION_HORDE) and the loot code hides it from the Alliance
        self.assertIn("UPDATE `item_template` SET `FlagsExtra` = 0 WHERE `entry` = 16782 AND `FlagsExtra` = 1",
                      self.stmts)
        # the manuscript's party loot flag was a no-op (mod-quest-loot-party), so no 5359 change
        self.assertNotIn("5359", self.code)

    def test_the_new_quest(self):
        pet = self._one("INSERT INTO `quest_template`", f"({PET}, ")
        self.assertIn("ON DUPLICATE KEY UPDATE", pet)
        ids = ", ".join(f"{FIRST_ID + n}, 1" for n in range(4, 9))
        self.assertIn(f"({PET}, 2, 27, 19, 719, 81, 7, 0, 8, {ids}, 0,", pet)
        self.assertIn(f"{AKUMAI}, 1, '', '', '', '', 0)", pet)
        self.assertIn("'The Old God''s Pet'", pet)
        clear = self._one("UPDATE `quest_template`", f"WHERE `ID` = {PET} AND NOT (")
        self.assertEqual(self._guard_names(clear), self._names_of(QUEST_SLOTS[PET].values()))
        self.assertNotRegex(self.code, r"DELETE FROM `quest_template` ")
        self.assertNotIn("KillCredit", self.code, "the heroic bodies keep the normal entries")
        for table in ("quest_template_addon", "quest_request_items", "quest_offer_reward"):
            self.assertIn(f"DELETE FROM `{table}` WHERE `ID` = {PET}", self.stmts)

    def test_morridunes_teleport_is_alliance_only(self):
        self.assertIn("DELETE FROM `conditions` WHERE `SourceTypeOrReferenceId` = 15 AND `SourceGroup` = 321 AND "
                      "`SourceEntry` = 0", self.stmts)
        stmt = self._one("INSERT INTO `conditions`", "(15, 321, 0, ")
        self.assertIn("(15, 321, 0, 0, 0, 6, 0, 469, 0, 0, 0, 0, 0, '',", stmt)

    def test_the_text_updates_are_guarded_on_the_stock_text(self):
        for quest in DUNGEON_QUESTS:
            stmt = self._one("UPDATE `quest_template` SET `LogDescription`", f"WHERE `ID` = {quest} AND")
            self.assertIn("AND `LogDescription` = '", stmt[_where_at(stmt):])
            self.assertIn("Tarug Deepcaller", stmt[:_where_at(stmt)])
            self.assertIn("Morridune", stmt[:_where_at(stmt)])
            for city in ("Darnassus", "Ironforge'", "Zoram''gar", "Thunder Bluff", "Auberdine", "Horde"):
                self.assertNotIn(city, stmt[:_where_at(stmt)].replace("Gerrig Bonegrip of Ironforge", ""), quest)
        for table in ("quest_request_items", "quest_offer_reward"):
            for stmt in (s for s in self.stmts if s.startswith(f"UPDATE `{table}`")):
                self.assertRegex(stmt[_where_at(stmt):], r"AND `(CompletionText|RewardText)` (=|LIKE) '")
        self.assertNotIn("\u2014", self.text, "no em dash")
        self.assertNotIn("colour", self.text.lower())

    def test_starters_and_enders(self):
        starters = _rows(self._one("INSERT INTO `creature_queststarter`", f"({SHAMAN}, "))
        self.assertEqual(sorted(q for i, q in starters if i == SHAMAN), sorted((971, 1199, 1275, 6565, 6921, PET)))
        self.assertEqual([q for i, q in starters if i == MORRIDUNE], [])
        enders = _rows(self._one("INSERT INTO `creature_questender`", f"({SHAMAN}, "))
        every = sorted((*DUNGEON_QUESTS, PET))
        self.assertEqual(sorted(q for i, q in enders if i == SHAMAN), every)
        self.assertEqual(sorted(q for i, q in enders if i == MORRIDUNE), every)
        self.assertNotIn(1200, [q for _, q in starters + enders])
        self.assertNotIn(6561, [q for _, q in starters + enders])
        for table in ("creature_queststarter", "creature_questender"):
            self.assertIn(f"DELETE FROM `{table}` WHERE `id` IN ({SHAMAN}, {MORRIDUNE})", self.stmts)

    def test_the_spawn(self):
        stmt = self._one("INSERT INTO `creature`", str(SPAWN_GUID))
        self.assertIn(f"({SPAWN_GUID}, {SHAMAN}, 48, 0, 0, 1, 1, 0, -161.936, 94.394, -43.664, 0.678, 300,", stmt)
        self.assertIn(f"DELETE FROM `creature` WHERE `guid` = {SPAWN_GUID} AND `id` = {SHAMAN}", self.stmts)
        columns = stmt.split("(", 1)[1].split(")", 1)[0].split(",")
        self.assertEqual(len(columns), 25, "the live creature column count (RB-94)")
        from lib.test_blackfathom_deeps_npcs import _tuples  # noqa: PLC0415

        tuples = _tuples(stmt.split("VALUES", 1)[1])
        self.assertEqual([len(t) for t in tuples], [25])
        header = HEADER.read_text(encoding="utf-8")
        self.assertIn("kEntranceShamanSpot{ -161.936f, 94.394f, -43.664f, 0.678f }", header)
        self.assertRegex(header, r"NPC_ENTRANCE_SHAMAN\s*=\s*301957,")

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
                self.assertTrue(any(lines[k].startswith("DELETE FROM") for k in range(max(0, n - 2), n)), line)


class TestKillCredit(unittest.TestCase):
    def test_the_kill_objectives_get_heroic_bodies_not_new_entries(self):
        """Aku'mai and Lorgus Jett are heroic `overrides` of the heroic declaration: their heroic bodies are
        difficulty_entry_1 copies, which keep the normal entry, so the normal objectives credit on heroic (and on the
        hard mode, which is the same entry under a script)."""
        world = DUNGEON_FILE.read_text(encoding="utf-8")
        for boss in (AKUMAI, LORGUS):
            self.assertRegex(world, rf"\n\s+{boss}: _boss\({boss}, ", boss)
        self.assertNotIn(str(AKUMAI), re.sub(r"\s", "", "".join(re.findall(r"skip=\(([^)]*)\)", world))))


class TestNpcs(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        from lib import test_blackfathom_deeps_npcs  # noqa: PLC0415

        reg = test_blackfathom_deeps_npcs._load()
        cls.rows = {int(r["entry"]): r for r in reg.creature_templates}
        cls.edits = {int(r["entry"]): r for r in reg.creature_template_edits}
        cls.models = {int(r["CreatureID"]): r for r in reg.creature_template_models}

    def test_the_entrance_shaman(self):
        row = self.rows[SHAMAN]
        self.assertEqual(row["name"], "Tarug Deepcaller")
        self.assertEqual(row["subname"], "The Earthen Ring")
        self.assertEqual(int(row["faction"]), 35)
        self.assertEqual(int(row["npcflag"]), 2)
        self.assertEqual(int(row["gossip_menu_id"]), 0)
        self.assertEqual((int(row["minlevel"]), int(row["maxlevel"])), (25, 25))
        self.assertEqual(int(row["flags_extra"]), 2)
        self.assertEqual(row["ScriptName"], "")
        self.assertEqual(row["AIName"], "")
        self.assertEqual(int(row["lootid"]), 0)
        self.assertEqual(int(row.get("difficulty_entry_1") or 0), 0)
        self.assertEqual(int(self.models[SHAMAN]["CreatureDisplayID"]), 20004)

    def test_morridune(self):
        self.assertEqual(int(self.edits[MORRIDUNE]["faction"]), 35)
        self.assertEqual(int(self.edits[MORRIDUNE]["npcflag"]), 3)
        self.assertNotIn("ScriptName", self.edits[MORRIDUNE], "his stock SmartAI stays")

    def test_they_stay_normal_only(self):
        text = DUNGEON_FILE.read_text(encoding="utf-8")
        found = re.search(r"_NORMAL_ONLY_CREATURES = \(([^)]*)\)", text)
        self.assertTrue(found)
        self.assertTrue({THAELRID, MORRIDUNE, SHAMAN} <= {int(x) for x in re.findall(r"\d+", found.group(1))})


class TestItems(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.reg = _load_items_registry()
        cls.decls = {e["id"]: e["_decl"] for e in cls.reg.item_declarations if e["id"].startswith("bfdq_")}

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

    def test_the_gun_needs_no_ammo(self):
        self.assertEqual(dict(self.decls["bfdq_deepfathom_harpoon_gun"].columns).get("ammo_type"), 0)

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

    def test_argent_guards_blade_dps_is_near_plus_50_percent_over_a_blue(self):
        """User ruling Q9 B (2026-12-11): the epic one-hand curve is flat below item level 51 (40.89 at 32 against a
        blue one-hand's 20.59), so the blade takes a per-item DPS cut to about 31 DPS (+49%), not +99%. The wand
        (Gravestone Scepter) is kept as it is."""
        from lib import item_variants, weapon_spell_power  # noqa: PLC0415
        from lib.test_id_blocks import spell_tables  # noqa: PLC0415

        decl = self.decls["bfdq_argent_guards_blade"]
        self.assertEqual(decl.extra_dps, -0.25)
        tables, catalog = item_variants.load_itemization_tables()
        cells = item_variants.FrozenRoleCells(
            item_variants.RoleCells(), item_variants.parse_cells_lock(item_variants.CELLS_LOCK_PATH.read_text()),
        )
        cells.physical = weapon_spell_power.PhysicalCells(dict(cells.frozen), cells.live)
        errors, warnings = [], []
        result = item_variants._resolve_item(
            decl, spell_tables.load_live_item_template_rows(), tables, catalog, item_variants._shape_index(catalog),
            tuple(spell_tables.ITEM_TEMPLATE_COLUMNS), errors, warnings, cells)
        self.assertTrue(result is not None and not errors, errors)
        plan = result[1][0]
        dps = plan["baselines"]["dps"] + plan["itemization"]["dps_delta"]
        blue = tables["item_weapon_dps_curve"][(32, 3, 0)]["dps"]
        self.assertGreater(dps, blue * 1.4)
        self.assertLess(dps, blue * 1.6)

    def test_names_are_unique_across_the_declarations(self):
        names = [e["_decl"].name for e in self.reg.item_declarations if e["_decl"].name]
        for key, (name, *_rest) in NEW_ITEMS.items():
            self.assertEqual(names.count(name), 1, f"{key}: the name {name!r} is declared once")

    def test_no_donor_is_another_files(self):
        """A look donor no other items file uses (feedback: look donors vs unbuilt designs)."""
        for path in ITEMS_DIR.glob("*.py"):
            if path.name == "blackfathom_deeps_x_quest_rewards.py":
                continue
            text = path.read_text(encoding="utf-8")
            for like in LIKE_SLOT:
                self.assertNotRegex(text, rf"(like|base)\s*=\s*{like}\b", f"{path.name} uses {like}")
                self.assertNotRegex(text, rf"\(\s*\"\w+\",\s*\"[^\"]*\",\s*{like},", f"{path.name} uses {like}")


class TestLocks(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.lines = {}
        for line in LOCK.read_text(encoding="utf-8").splitlines():
            if line and not line.startswith("#"):
                fields = line.split("#")[0].split()
                cls.lines[int(fields[0])] = fields

    def test_the_stock_reward_lines(self):
        # the walkthrough's step 4: <entry> <quest level> <quality> <ilvl> <primary> <secondary> <share> <spells>
        want = {
            6998: "6998 25 2 30 71 27 8000 -",     # Nimbus Boots: Spirit / Mastery (its Spell Power goes)
            7000: "7000 25 2 30 23 25 8000 -",     # Heartwood Girdle: Agility / Crit
            7004: "7004 24 2 29 24 27 8000 -",     # Prelacy Cape: Intellect / Mastery (gains a primary)
            7001: "7001 27 4 32 71 75 6000 -",     # Gravestone Scepter: epic, 32 kept, Spirit / Mastery+Proc
            7002: "7002 27 4 32 24 29 6000 -",     # Arctic Buckler: epic, 32 kept, Intellect / Crit+Haste
            16886: "16886 30 3 35 23 29 6000 -",   # Outlaw Sabre: Agility / Crit+Haste
            16887: "16887 30 3 35 24 30 6000 -",   # Witch's Finger: Intellect / Crit+Mastery
        }
        for entry, line in want.items():
            self.assertEqual(" ".join(self.lines[entry]), line, entry)

    def test_the_kept_stock_lines_stay(self):
        for entry, line in ((6743, "6743 23 2 28 0 73 0 -"), (7003, "7003 24 2 29 23 26 8000 -"),
                            (17694, "17694 26 2 31 0 25 0 -"), (17695, "17695 26 2 31 24 26 8000 -")):
            self.assertEqual(" ".join(self.lines[entry]), line, entry)

    def test_the_file_sorts_after_the_gears_last_file(self):
        names = sorted(p.name for p in ITEMS_DIR.glob("*.py") if not p.name.startswith("_"))
        i = names.index("blackfathom_deeps_x_quest_rewards.py")
        self.assertTrue(names[i - 1].startswith("blackfathom_deeps"), names[i - 1])
        self.assertFalse(names[i + 1].startswith("blackfathom_deeps"), names[i + 1])

    def test_the_first_id_follows_the_gear(self):
        """The highest minted id below the eleven is the gear's last (76833), before and after the write run, so the
        eleven take 76834 on. A later build minting above them does not change this (R-Q m1)."""
        ids = [int(m.group(1)) for m in re.finditer(r"^(\d+) (\w+) ", ID_LOCK.read_text(encoding="utf-8"), re.M)]
        top = max(i for i in ids if i < FIRST_ID)
        self.assertEqual(top, FIRST_ID - 1)

    def test_the_sql_ids_are_consecutive_in_declaration_order(self):
        text = _code(SQL.read_text(encoding="utf-8"))
        got = sorted({int(i) for i in re.findall(r"\b(768[3-4]\d)\b", text)})
        self.assertEqual(got, list(range(FIRST_ID, LAST_ID + 1)))

    def test_the_choices_are_the_minted_ids(self):
        minted = _minted()
        if not minted and os.environ.get("BFDQ_REQUIRE_MINTED"):
            self.fail("BFDQ_REQUIRE_MINTED is set and item_ids.lock has no bfdq_ line: run the write run first")
        if not minted:
            self.skipTest("item_ids.lock has no bfdq_ line yet: the write run has not minted the quest rewards")
        self.assertEqual(sorted(minted), sorted(NEW_ITEMS))
        self.assertEqual([minted[k] for k in NEW_ITEMS], list(range(FIRST_ID, LAST_ID + 1)),
                         "deploy step: set the ids of item_ids.lock into the SQL (and its name guards)")


if __name__ == "__main__":
    unittest.main()
