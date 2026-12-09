"""
Wailing Caverns build, the dungeon quests WP (HANDOFF 4.Q, section 7 #32 A; the dungeon doc's Dungeon quests
walkthrough, rulings 67 to 69): the two Disciples, the seven reward items, the stock reward lock lines and the hand SQL
rev_dungeon_quests_wailing_caverns.sql.

Checks:
  - the SQL: 914 takes XP difficulty 9 and slots 3-4 of its choice (guarded on the stock 6505 / 6504 and on the new
    items' names); the walkthrough's counts (5 hides, 4 + 4 north kills, 1 essence, 3 blooms); 1487 sheds the retired
    pattern and its Crafting C7 disable row; 962 goes neutral without reputation; 1491 loses its 865 prerequisite;
    90120 is the south twin (4 Shamblers, 4 Dreadfangs) by upsert; 1500 is revived on the stub's guards (kill Mutanus
    3654, no KillCredit row), its rewards in a second name-guarded UPDATE (R-Q m1); the starters and enders per the
    walkthrough (Tamra gives 1486, 1487, 1491, 1500; Halwen 1486, 90120, 1491, 959, 962, 1500; both end all seven;
    Naralex ends 1500); the spawns at the designer's spots with spawnMask 1 (the Disciples) and 3 (Mad Magglish,
    moved by guid AND id), his stealth gone; no reward is looked up by name, every new id carries its fail-closed
    name guard;
  - the Naralex hook: the quest giver flag only on normal and only with Mutanus's slot DONE, synced when he wakes;
  - the NPCs: two faction 35 civilian quest givers at level 20 in the quest slice, pinned normal only by the heroic;
  - the items: `wcq_` declarations in mint order with the walkthrough's names, slots, roles and shapes; the stock lock
    lines (Wingblade and Crescent Staff epic, Dagmire Gauntlets Agility, Apothecary Gloves Intellect / Crit); the seven
    ids are the next mint ids after the gear's, and once the write run has minted them the SQL's literals are exactly
    the lock's; user rulings Q2 B (Wingblade's DPS and Dreamer's Branch's spell power capped near a blue) and Q3 B
    (the blue shield Parry / Versatility).

Run directly:

    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_wailing_caverns_dungeon_quests.py

After the deploy's write run, with the minted-ids check made mandatory (without the variable it is skipped while
item_ids.lock has no wcq_ line):

    WCQ_REQUIRE_MINTED=1 apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_wailing_caverns_dungeon_quests.py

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

from lib import quest_rewards  # noqa: E402
from lib.test_hard_mode_item_effects import _load_items_registry, id_blocks, materialized_tier_stats  # noqa: E402

PENDING = REPO_ROOT / "data" / "sql" / "updates" / "pending_db_world"
SQL = PENDING / "rev_dungeon_quests_wailing_caverns.sql"
LOCK = TOOL_ROOT / "source" / "items" / "quest_rewards.lock"
ID_LOCK = TOOL_ROOT / "source" / "items" / "item_ids.lock"
ITEMS_DIR = TOOL_ROOT / "source" / "items"
NPC_FILE = TOOL_ROOT / "source" / "npcs" / "wailing_caverns" / "dungeon_quests.py"
DUNGEON_FILE = TOOL_ROOT / "source" / "world" / "dungeons" / "wailing_caverns.py"
NARALEX_CPP = (REPO_ROOT / "modules" / "mod-dungeon-bosses" / "src" / "WailingCaverns"
               / "npc_naralex_awakening_rework.cpp")

TAMRA, HALWEN, NARALEX, MUTANUS, MAGGLISH = 301760, 301761, 3679, 3654, 3655
BROOD, WAKING, FANG = 90120, 1500, 914
DUNGEON_QUESTS = (1486, 1487, 90120, 1491, 959, 962, 1500)

# key: (name, like, quality, item level, primary shape, secondary shape): declaration order is the mint order, and the
# order the SQL's slots take them (914 slots 3-4, 1500 slots 1-3, 90120 slots 1-2)
NEW_ITEMS = {
    "wcq_moonshield_of_the_fang": ("Moonshield of the Fang", 4822, 4, 27, "Strength (Solo)", "Block/Versatility"),
    "wcq_dreamers_branch": ("Dreamer's Branch", 5757, 4, 27, "Spirit (Solo)", "Haste/Versatility"),
    "wcq_bulwark_of_the_waking": ("Bulwark of the Waking", 6630, 3, 27, None, "Parry/Versatility (Any)"),  # Q3 B
    "wcq_dreamtenders_vestments": ("Dreamtender's Vestments", 9773, 3, 27, "Spirit (Solo)", "Haste/Mastery"),
    "wcq_band_of_the_waking_dream": ("Band of the Waking Dream", 6589, 3, 27, None, "Crit/Haste"),
    "wcq_mossback_legguards": ("Mossback Legguards", 14900, 2, 26, "Strength (Solo)", "Parry (Solo)"),
    "wcq_shambler_moss_wraps": ("Shambler-moss Wraps", 9771, 2, 26, "Spirit (Solo)", "Haste (Solo)"),
}
FANG_KEYS = ("wcq_moonshield_of_the_fang", "wcq_dreamers_branch")
WAKING_KEYS = ("wcq_bulwark_of_the_waking", "wcq_dreamtenders_vestments", "wcq_band_of_the_waking_dream")
BROOD_KEYS = ("wcq_mossback_legguards", "wcq_shambler_moss_wraps")
# the slot each `like` item has (live item_template, SELECT 2026-12-09): armor class or weapon, slot
LIKE_SLOT = {
    4822: ("shield", "shield"),       # Owl's Disk, class 4 subclass 6 inventory type 14
    5757: ("mace", "one-hand"),       # Hardwood Cudgel, class 2 subclass 4 inventory type 13
    6630: ("shield", "shield"),       # Seedcloud Buckler, class 4 subclass 6 inventory type 14
    9773: ("cloth", "chest"),         # Greenweave Robe, class 4 subclass 1 inventory type 20
    6589: ("ring", "finger"),         # Viridian Band, class 4 subclass 0 inventory type 11
    14900: ("plate", "legs"),         # Saltstone Legplates, class 4 subclass 4 inventory type 7
    9771: ("cloth", "hands"),         # Greenweave Gloves, class 4 subclass 1 inventory type 10
}
FIRST_ID = 76370   # the gear stage mints 76121-76369 (STAGE-WCG-INT-REPORT); these seven follow
PARRY, VERSATILITY = 14, 23  # item stat types
# A blue one-hand of item level 27 (item_weapon_dps_curve Quality 3, one slot) and its spell power (k 3.75 x DPS)
BLUE_ONE_HAND_DPS, BLUE_ONE_HAND_SPELL_POWER = 17.10, 64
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
        m = re.match(r"(\d+) (wcq_\w+) normal\b", line)
        if m:
            assert m.group(2) not in minted, m.group(2)
            minted[m.group(2)] = int(m.group(1))
    return minted


def resolved_weapons(decls: dict) -> dict[str, tuple[float, int]]:
    """{key: (DPS, weapon spell power)} of each weapon as generate.py resolves it (the same inputs as
    materialized_tier_stats: replayed tables, frozen role cells, physical cells)."""
    from lib import item_variants, weapon_spell_power  # noqa: PLC0415

    tables, catalog = item_variants.load_itemization_tables()
    live_rows = id_blocks.spell_tables.load_live_item_template_rows()
    cells = item_variants.FrozenRoleCells(
        item_variants.RoleCells(), item_variants.parse_cells_lock(item_variants.CELLS_LOCK_PATH.read_text()),
    )
    cells.physical = weapon_spell_power.PhysicalCells(dict(cells.frozen), cells.live)
    shape_index = item_variants._shape_index(catalog)
    columns = tuple(id_blocks.spell_tables.ITEM_TEMPLATE_COLUMNS)
    out = {}
    for key, decl in decls.items():
        errors, warnings = [], []
        result = item_variants._resolve_item(decl, live_rows, tables, catalog, shape_index, columns, errors, warnings,
                                             cells)
        assert result is not None and not errors, f"{key}: does not resolve: {errors}"
        plan = result[1][0]
        dps = plan["baselines"]["dps"] + plan["itemization"]["dps_delta"]
        out[key] = (dps, round(plan["itemization"]["spell_power_per_dps"] * dps))
    return out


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

    def test_914_takes_xp_difficulty_9(self):
        self.assertIn("UPDATE `quest_template` SET `RewardXPDifficulty` = 9 WHERE `ID` = 914 AND "
                      "`RewardXPDifficulty` = 7", self.stmts)

    def test_914_epic_choice_slots_3_and_4_guarded(self):
        stmt = self._one("UPDATE `quest_template`", "`RewardChoiceItemID3` = 76370")
        self.assertEqual(self._slot_ids(stmt), {3: FIRST_ID, 4: FIRST_ID + 1})
        guard = stmt[_where_at(stmt):]
        for want in ("`ID` = 914", "`RewardChoiceItemID1` = 6505", "`RewardChoiceItemID2` = 6504",
                     "`RewardChoiceItemID3` = 0", "`RewardChoiceItemID4` = 0", "`RewardChoiceItemID5` = 0",
                     "`RewardChoiceItemID6` = 0"):
            self.assertIn(want, guard)
        self.assertEqual(NAME_GUARD.findall(stmt), [(str(FIRST_ID), "Moonshield of the Fang"),
                                                    (str(FIRST_ID + 1), "Dreamer''s Branch")])
        self.assertNotRegex(self.code, r"`ID` = 914 AND `(AllowableRaces|RewardFaction)", "914 keeps faction and rep")

    def test_the_walkthrough_counts(self):
        self.assertIn("`RequiredItemCount1` = 5\n    WHERE `ID` = 1486 AND `RequiredItemId1` = 6443 AND "
                      "`RequiredItemCount1` = 20", self.text)
        self.assertIn("`RequiredItemCount1` = 1\n    WHERE `ID` = 1491 AND `RequiredItemId1` = 6464 AND "
                      "`RequiredItemCount1` = 6", self.text)
        self.assertIn("`RequiredItemCount1` = 3\n    WHERE `ID` = 962 AND `RequiredItemId1` = 5339 AND "
                      "`RequiredItemCount1` = 10", self.text)
        north = self._one("UPDATE `quest_template`", "`RequiredNpcOrGoCount1` = 4, `RequiredNpcOrGoCount2` = 4")
        self.assertIn("`RequiredNpcOrGo3` = 0", north)
        self.assertIn("`RequiredNpcOrGo4` = 0", north)
        for guard in ("`RequiredNpcOrGo1` = 3636", "`RequiredNpcOrGo2` = 5755", "`RequiredNpcOrGo3` = 5761",
                      "`RequiredNpcOrGo4` = 5056"):
            self.assertIn(guard, north[_where_at(north):])

    def test_minimum_level_15(self):
        self.assertIn("UPDATE `quest_template` SET `MinLevel` = 15 WHERE `ID` IN (1486, 1491) AND `MinLevel` = 13",
                      self.stmts)
        self.assertIn("UPDATE `quest_template` SET `MinLevel` = 15 WHERE `ID` IN (959, 962) AND `MinLevel` = 14",
                      self.stmts)

    def test_1487_drops_the_retired_pattern_and_its_disable(self):
        stmt = self._one("UPDATE `quest_template`", "`RewardChoiceItemID1` = 8071")
        self.assertEqual(self._slot_ids(stmt), {1: 8071, 2: 6481, 3: 0})
        self.assertIn("`RewardChoiceItemID1` = 6476", stmt[_where_at(stmt):])
        self.assertIn("DELETE FROM `disables` WHERE `sourceType` = 1 AND `entry` = 1487\n    AND `comment` = "
                      "'Crafting C7: rewarded a retired recipe (Deviate Eradication)'", self.stmts)
        # the file sorts after the C7 rev that inserted the row, so it runs after it on a fresh import
        self.assertLess("rev_crafting_c7_retire.sql", SQL.name)
        # user ruling Q1 A (R-Q m2): Crafting C7's data no longer disables 1487, so regenerating C7 cannot bring it back
        from lib import crafting_retire_data  # noqa: PLC0415
        self.assertNotIn(1487, crafting_retire_data.DISABLED_QUESTS)
        self.assertNotIn("(1, 1487, ", (PENDING / "rev_crafting_c7_retire.sql").read_text(encoding="utf-8"))

    def test_962_goes_neutral_without_reputation(self):
        stmt = self._one("UPDATE `quest_template`", "`AllowableRaces` = 0")
        self.assertIn("`ID` = 962 AND `AllowableRaces` = 690 AND `RewardFactionID1` = 68", stmt)
        for n in range(1, 6):
            self.assertIn(f"`RewardFactionID{n}` = 0, `RewardFactionValue{n}` = 0, `RewardFactionOverride{n}` = 0",
                          stmt)

    def test_1491_loses_its_prerequisite(self):
        self.assertIn("UPDATE `quest_template_addon` SET `PrevQuestID` = 0 WHERE `ID` = 1491 AND `PrevQuestID` = 865",
                      self.stmts)

    def test_90120_is_the_south_twin(self):
        stmt = self._one("INSERT INTO `quest_template`", "(90120, ")
        self.assertIn("ON DUPLICATE KEY UPDATE", stmt, "quest_template rows are upserted, never deleted")
        self.assertRegex(stmt, r"\(90120, 2, 21, 15, 718, 81, 7, 2500, 8, 76375, 1, 76376, 1, 0,")
        self.assertIn("5761, 5056, 4, 4,", stmt)
        self.assertIn("'The Chasm''s Brood'", stmt)
        clear = self._one("UPDATE `quest_template`", "WHERE `ID` = 90120 AND NOT (")
        self.assertEqual(NAME_GUARD.findall(clear), [("76375", "Mossback Legguards"),
                                                     ("76376", "Shambler-moss Wraps")])
        self.assertNotRegex(self.code, r"DELETE FROM `quest_template` ")

    def test_1500_is_revived_on_the_stub_guards(self):
        stmt = self._one("UPDATE `quest_template`", "`QuestType` = 2, `QuestLevel` = 22")
        head, guard = stmt[:_where_at(stmt)], stmt[_where_at(stmt):]
        for want in ("`QuestType` = 2", "`QuestLevel` = 22", "`MinLevel` = 15", "`QuestInfoID` = 81",
                     "`RewardXPDifficulty` = 7", "`RequiredNpcOrGo1` = 3654", "`RequiredNpcOrGoCount1` = 1"):
            self.assertIn(want, head)
        for want in ("`ID` = 1500", "`QuestType` = 0", "`RequiredNpcOrGo1` = 0", "`RewardChoiceItemID1` = 0",
                     "`LogDescription` = ''"):
            self.assertIn(want, guard)
        self.assertNotIn("RewardChoiceItemID1` = 7", stmt, "R-Q m1: the quest's own UPDATE sets no reward")
        self.assertNotIn("EXISTS", stmt, "R-Q m1: a missing reward item must not leave 1500 the autocomplete stub")
        self.assertNotIn("KillCredit", self.code, "the heroic body keeps entry 3654; the hard mode is the same entry")

    def test_1500_rewards_are_a_separate_name_guarded_update(self):
        """R-Q m1: the choice of three goes in its own UPDATE, after the quest's, guarded on the revived quest, the
        empty slots and the names; a failed name guard leaves the quest live without an item, never the stub."""
        stmt = self._one("UPDATE `quest_template`", f"`RewardChoiceItemID1` = {FIRST_ID + 2}")
        self.assertEqual(self._slot_ids(stmt), {1: FIRST_ID + 2, 2: FIRST_ID + 3, 3: FIRST_ID + 4})
        guard = stmt[_where_at(stmt):]
        for want in ("`ID` = 1500", "`QuestType` = 2", "`RequiredNpcOrGo1` = 3654", "`RewardChoiceItemID1` = 0",
                     "`RewardChoiceItemID2` = 0", "`RewardChoiceItemID3` = 0"):
            self.assertIn(want, guard)
        self.assertEqual([n for _, n in NAME_GUARD.findall(stmt)],
                         ["Bulwark of the Waking", "Dreamtender''s Vestments", "Band of the Waking Dream"])
        quest = self._one("UPDATE `quest_template`", "`QuestType` = 2, `QuestLevel` = 22")
        self.assertLess(self.stmts.index(quest), self.stmts.index(stmt))

    def test_the_new_quests_have_progress_and_turn_in_text(self):
        for table in ("quest_request_items", "quest_offer_reward"):
            self.assertIn(f"DELETE FROM `{table}` WHERE `ID` IN (1500, 90120)", self.stmts)
            insert = self._one(f"INSERT INTO `{table}`", "(1500, ")
            self.assertIn("(90120, ", insert)

    def test_starters_and_enders(self):
        starters = _rows(self._one("INSERT INTO `creature_queststarter`", f"({TAMRA}, "))
        self.assertEqual(sorted(q for i, q in starters if i == TAMRA), sorted((1486, 1487, 1491, 1500)))
        self.assertEqual(sorted(q for i, q in starters if i == HALWEN), sorted((1486, 90120, 1491, 959, 962, 1500)))
        enders = _rows(self._one("INSERT INTO `creature_questender`", f"({TAMRA}, "))
        for npc in (TAMRA, HALWEN):
            self.assertEqual(sorted(q for i, q in enders if i == npc), sorted(DUNGEON_QUESTS))
        self.assertNotIn(FANG, [q for _, q in starters + enders], "914 stays with Nara Wildmane")
        self.assertEqual(_rows(self._one("INSERT INTO `creature_questender`", f"({NARALEX}, ")), [(NARALEX, WAKING)])
        for table in ("creature_queststarter", "creature_questender"):
            delete = f"DELETE FROM `{table}` WHERE `id` IN ({TAMRA}, {HALWEN})"
            self.assertIn(delete, self.stmts)

    def test_the_spawns(self):
        stmt = self._one("INSERT INTO `creature`", "3017600")
        self.assertIn("(3017600, 301760, 43, 0, 0, 1, 1, 1, -135.8897, 121.39569, -77.37568, 2.7276762, 300,", stmt)
        self.assertIn("(3017610, 301761, 43, 0, 0, 1, 1, 1, -100.75859, -106.67863, -77.65221, 2.3114429, 300,", stmt)
        self.assertIn("DELETE FROM `creature` WHERE `id` IN (301760, 301761) AND `guid` IN (3017600, 3017610)",
                      self.stmts)
        magglish = self._one("INSERT INTO `creature`", "(14055, 3655, ")
        self.assertIn("(14055, 3655, 43, 0, 0, 3, 1, 1, -107.91991, -327.27588, -61.726917, 1.8205192, 86400,",
                      magglish)
        self.assertIn("DELETE FROM `creature` WHERE `guid` = 14055 AND `id` = 3655", self.stmts)

    def test_magglish_drops_his_stealth(self):
        self.assertIn("DELETE FROM `creature_addon` WHERE `guid` = 14055", self.stmts)
        self.assertIn("DELETE FROM `smart_scripts` WHERE `entryorguid` = 3655 AND `source_type` = 0 AND `id` = 0 "
                      "AND `action_param1` = 22766", self.stmts)
        self.assertNotRegex(self.code, r"`entryorguid` = 3655 AND `source_type` = 0 AND `id` = 1\b",
                            "Smoke Bomb stays")

    def test_no_reward_is_looked_up_by_name(self):
        """The only SELECTs are the fail-closed EXISTS guards: a check of a literal id, never a lookup of it."""
        rest = NAME_GUARD.sub("", self.code)
        self.assertNotIn("SELECT", rest)
        self.assertEqual(len(NAME_GUARD.findall(self.code)), 7)
        guarded = {int(i) for i, _ in NAME_GUARD.findall(self.code)}
        self.assertEqual(guarded, set(range(FIRST_ID, FIRST_ID + 7)))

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


class TestNaralexHook(unittest.TestCase):
    def test_the_quest_giver_flag_is_normal_only_and_after_mutanus(self):
        text = NARALEX_CPP.read_text(encoding="utf-8")
        self.assertIn("bool const ender = !DungeonKit::IsHeroicMap(me) && SlotState(WailingInstance(me), "
                      "BOSS_MUTANUS) == DONE;", text)
        self.assertIn("me->SetNpcFlag(UNIT_NPC_FLAG_QUESTGIVER);", text)
        self.assertIn("me->RemoveNpcFlag(UNIT_NPC_FLAG_QUESTGIVER);", text)
        self.assertRegex(text, r"void UpdateAI\(uint32 diff\) override\s*\{\s*scheduler\.Update\(diff\);")
        self.assertRegex(text, r"scheduler\.CancelAll\(\);\s*SyncQuestEnder\(\);\s*scheduler\.Schedule")
        # R-Q n1: the flag goes up in the tick of the kill (Mutanus's slot is DONE before he sends the action)
        self.assertRegex(text, r"if \(action != ACTION_NARALEX_WAKES\)\s*return;\s*(//[^\n]*\n\s*)*SyncQuestEnder\(\);"
                         r"\s*if \(_scene\)\s*return;")


class TestNpcs(unittest.TestCase):
    def test_the_two_disciples(self):
        text = NPC_FILE.read_text(encoding="utf-8")
        self.assertIn("TAMRA = 301760", text)
        self.assertIn("HALWEN = 301761", text)
        self.assertIn("DISPLAY_TAMRA = 4290", text)
        self.assertIn("DISPLAY_HALWEN = 4289", text)
        for want in ("faction=FACTION_FRIENDLY", "npcflag=2", "minlevel=20, maxlevel=20",
                     "flags_extra=FLAGS_EXTRA_CIVILIAN", "AIName=''", "ScriptName=''", "lootid=0"):
            self.assertIn(want, text)
        self.assertIn("creature_template(TAMRA, 'Disciple Tamra'", text)
        self.assertIn("creature_template(HALWEN, 'Disciple Halwen'", text)

    def test_they_stay_normal_only(self):
        text = DUNGEON_FILE.read_text(encoding="utf-8")
        self.assertIn("_NORMAL_ONLY_CREATURES = (301760, 301761)", text)
        self.assertIn("normal_only_creatures=_NORMAL_ONLY_CREATURES", text)


class TestItems(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.reg = _load_items_registry()
        cls.decls = {e["id"]: e["_decl"] for e in cls.reg.item_declarations if e["id"].startswith("wcq_")}

    def test_the_seven_declarations_in_mint_order(self):
        self.assertEqual(list(self.decls), list(NEW_ITEMS))
        self.assertEqual(FANG_KEYS + WAKING_KEYS + BROOD_KEYS, tuple(NEW_ITEMS))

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
            if (primary is None and kind != "shield") or (primary and primary.startswith("Spirit")):
                for word in ("Dodge", "Parry", "Block"):
                    self.assertNotIn(word, secondary, key)
            if primary and primary.startswith("Spirit") and kind not in ("mace",):
                self.assertEqual(kind, "cloth", f"{key}: a healer armor piece is cloth")

    def test_one_choice_per_role(self):
        for keys in (WAKING_KEYS, BROOD_KEYS, FANG_KEYS):
            roles = [(NEW_ITEMS[k][4], LIKE_SLOT[NEW_ITEMS[k][1]][0] == "shield") for k in keys]
            self.assertEqual(len(set(roles)), len(roles), keys)

    def test_the_two_shields_differ(self):
        """User ruling Q3 B: the blue Bulwark is Parry / Versatility with no primary, the epic Moonshield Strength,
        Block / Versatility."""
        bulwark, moonshield = NEW_ITEMS["wcq_bulwark_of_the_waking"], NEW_ITEMS["wcq_moonshield_of_the_fang"]
        self.assertEqual(bulwark[4:], (None, "Parry/Versatility (Any)"))
        self.assertEqual(moonshield[4:], ("Strength (Solo)", "Block/Versatility"))
        stats = materialized_tier_stats({"wcq_bulwark_of_the_waking": self.decls["wcq_bulwark_of_the_waking"]})
        self.assertEqual(set(stats["wcq_bulwark_of_the_waking"]["normal"]), {PARRY, VERSATILITY})

    def test_the_914_one_hands_are_capped(self):
        """User ruling Q2 B: Wingblade's DPS and Dreamer's Branch's spell power near a blue of item level 27, a clear
        step above it; the epic Crescent Staff keeps more spell power than the Branch."""
        self.assertEqual(self.decls["wcq_dreamers_branch"].weapon_spell_power_mult, 0.55)
        self.assertEqual(quest_rewards.WEAPON_EXTRA_DPS, {6504: -0.45})
        self.assertEqual(quest_rewards.weapon_extras({"entry": 6504, "class": 2, "subclass": 7}), {"extra_dps": -0.45})
        decls = {e["id"]: e["_decl"] for e in self.reg.item_declarations
                 if e["id"] in ("wcq_dreamers_branch", "qr_6504", "qr_6505")}
        if len(decls) < 3:
            self.skipTest("source/items/quest_rewards.py declared nothing (no live item rows)")
        got = resolved_weapons(decls)
        self.assertAlmostEqual(got["qr_6504"][0], 22.49, delta=0.01)
        self.assertGreater(got["qr_6504"][0], BLUE_ONE_HAND_DPS * 1.2)
        self.assertLess(got["qr_6504"][0], BLUE_ONE_HAND_DPS * 1.5)
        self.assertEqual(got["wcq_dreamers_branch"][1], 84)
        self.assertGreater(got["wcq_dreamers_branch"][1], BLUE_ONE_HAND_SPELL_POWER * 1.2)
        self.assertLess(got["wcq_dreamers_branch"][1], BLUE_ONE_HAND_SPELL_POWER * 1.5)
        self.assertEqual(got["qr_6505"][1], 109)
        self.assertGreater(got["qr_6505"][1], got["wcq_dreamers_branch"][1])

    def test_every_stat_rounds_to_a_point(self):
        stats = materialized_tier_stats(self.decls)
        for key, tiers in stats.items():
            for tier, got in tiers.items():
                for stat, value in got.items():
                    self.assertGreaterEqual(value, 1, f"{key} {tier}: stat {stat} rounds to 0 ({got})")
                want = 2 if NEW_ITEMS[key][2] == 2 or NEW_ITEMS[key][4] is None else 3
                self.assertGreaterEqual(len(got), want, f"{key} {tier}: {got}")

    def test_names_are_unique_across_the_declarations(self):
        names = [e["_decl"].name for e in self.reg.item_declarations if e["_decl"].name]
        for key, (name, *_rest) in NEW_ITEMS.items():
            self.assertEqual(names.count(name), 1, f"{key}: the name {name!r} is declared once")


class TestLocks(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.lines = {}
        for line in LOCK.read_text(encoding="utf-8").splitlines():
            if line and not line.startswith("#"):
                fields = line.split("#")[0].split()
                cls.lines[int(fields[0])] = fields

    def test_the_stock_reward_lines(self):
        self.assertEqual(self.lines[6504], ["6504", "22", "4", "27", "23", "29", "6000", "-"], "Wingblade epic Agi C/H")
        self.assertEqual(self.lines[6505], ["6505", "22", "4", "27", "24", "30", "6000", "-"], "Crescent Staff epic")
        self.assertEqual(self.lines[6481], ["6481", "21", "2", "26", "23", "26", "8000", "-"], "Dagmire: Agility")
        self.assertEqual(self.lines[10919], ["10919", "18", "2", "23", "24", "25", "8000", "-"], "Apothecary Gloves")
        self.assertEqual(self.lines[6480], ["6480", "17", "2", "22", "23", "25", "8000", "-"], "stock as is")
        self.assertEqual(self.lines[8071], ["8071", "21", "2", "26", "24", "26", "8000", "-"], "stock as is")

    def test_the_file_sorts_after_the_gears_last_file(self):
        names = sorted(p.name for p in ITEMS_DIR.glob("*.py") if not p.name.startswith("_"))
        i = names.index("wailing_caverns_x_quest_rewards.py")
        self.assertEqual(names[i - 1], "wailing_caverns_sets.py")
        self.assertFalse(names[i + 1].startswith("wailing_caverns"))

    def test_the_sql_ids_are_consecutive_in_declaration_order(self):
        text = _code(SQL.read_text(encoding="utf-8"))
        got = sorted({int(i) for i in re.findall(r"`RewardChoiceItemID\d` = (7\d{4})", text)}
                     | {int(i) for i in re.findall(r"\b(763[67]\d)\b", text)})
        self.assertEqual(got, list(range(FIRST_ID, FIRST_ID + 7)))

    def test_the_choices_are_the_minted_ids(self):
        minted = _minted()
        if not minted and os.environ.get("WCQ_REQUIRE_MINTED"):
            self.fail("WCQ_REQUIRE_MINTED is set and item_ids.lock has no wcq_ line: run the write run first")
        if not minted:
            self.skipTest("item_ids.lock has no wcq_ line yet: the write run has not minted the quest rewards")
        self.assertEqual(sorted(minted), sorted(NEW_ITEMS))
        self.assertEqual([minted[k] for k in NEW_ITEMS], list(range(FIRST_ID, FIRST_ID + 7)),
                         "deploy step: set the ids of item_ids.lock into the SQL (and its name guards)")


if __name__ == "__main__":
    unittest.main()
